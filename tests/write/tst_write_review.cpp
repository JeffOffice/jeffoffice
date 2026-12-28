// Tests of JeffWrite's review features (apps/write/core/reviewops.*, commentops.*): tracked changes (finding, accepting, rejecting, making), the way they are shown, and comments.
// Each document is built here from a few lines of XML.

#include <QScopeGuard>
#include <QSpinBox>
#include "../isolatesettings.h"
#include "../testrunner.h"
#include "../withdialog.h"
#include "../pub/threadscript.h"
#include "core/blockmove.h"
#include "core/contentcontrolops.h"
#include "core/proofops.h"
#include "core/sectionmove.h"
#include "core/textboxops.h"
#include "core/threads.h"
#include "app/writeinfo.h"
#include "app/homedialogs.h"
#include "app/pageoutput.h"
#include "app/pageview.h"
#include "core/printing.h"
#include "app/settings.h"
#include "app/theme.h"
#include "app/reviewpane.h"
#include "app/writefindpane.h"
#include "app/writewindow.h"
#include "app/writeoutlineview.h"
#include "wml/xmltree.h"
#include "core/appinfo.h"
#include "core/commentops.h"
#include "core/compareops.h"
#include "app/shapetextedit.h"
#include "core/editops.h"
#include "core/listpresets.h"
#include "core/homeops.h"
#include "core/fonts.h"
#include "core/reviewnolook.h"
#include "core/reviewops.h"
#include "core/layoutops.h"
#include "core/pagesetup.h"
#include "core/spellcheck.h"
#include "core/tableops.h"
#include "core/tablecolumnsettle.h"
#include "core/trackedmove.h"
#include "core/trackpolicy.h"
#include "core/sectionmove.h"
#include "core/writedoc.h"
#include "core/writeprops.h"
#include "io/zip.h"
#include "office/package.h"
#include "text/textengine.h"
#include "text/textprops.h"
#include "wml/wml.h"

#include <QCheckBox>
#include <QClipboard>
#include <QComboBox>
#include <QFile>
#include <QImage>
#include <QPainter>
#include <QInputDialog>
#include <QStatusBar>
#include <QLabel>
#include <QTimeZone>
#include <QLineEdit>
#include <QPushButton>
#include <QToolButton>
#include <QTemporaryDir>
#include <QTreeWidget>
#include <QDockWidget>
#include <QRegularExpression>
#include <QTest>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextList>
#include <QElapsedTimer>
#include <QXmlStreamReader>

#include <cstdio>

using namespace jp;
using namespace jp::write;
namespace wml = jp::office::wml;

namespace {

const char kNs[] = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"";

QByteArray xml(const QByteArray &body) { return QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n") + body; }

// A package of a document whose body is `body`.
QByteArray makeDocx(const QByteArray &body, const QByteArray &settings = QByteArray())
{
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    w.addPart(QStringLiteral("/word/document.xml"), xml(QByteArray("<w:document ") + kNs + "><w:body>" + body + "</w:body></w:document>"),
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    if (!settings.isEmpty()) {
        w.addPart(QStringLiteral("/word/settings.xml"), xml(QByteArray("<w:settings ") + kNs + ">" + settings + "</w:settings>"),
                  QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.settings+xml"));
        w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("settings"), QStringLiteral("/word/settings.xml"));
    }
    return w.finish();
}

QByteArray documentXml(const QByteArray &zip)
{
    office::Package p;
    p.read(zip);
    return p.part(QStringLiteral("/word/document.xml"));
}

QByteArray settingsXml(const QByteArray &zip)
{
    office::Package p;
    p.read(zip);
    return p.part(QStringLiteral("/word/settings.xml"));
}

std::unique_ptr<WriteDoc> open(const QByteArray &zip)
{
    QString err;
    auto doc = WriteDoc::fromDocx(zip, &err);
    if (!doc) qWarning("open: %s", qPrintable(err));
    return doc;
}

QByteArray rev(int id, const char *author = "Ann", const char *date = "2020-01-01T00:00:00Z")
{
    return " w:id=\"" + QByteArray::number(id) + "\" w:author=\"" + author + "\" w:date=\"" + date + "\"";
}

QByteArray run(const char *text) { return QByteArray("<w:r><w:t xml:space=\"preserve\">") + text + "</w:t></w:r>"; }
QByteArray para(const QByteArray &content, const QByteArray &props = QByteArray()) { return "<w:p>" + (props.isEmpty() ? QByteArray() : "<w:pPr>" + props + "</w:pPr>") + content + "</w:p>"; }
QByteArray inserted(int id, const char *text, const char *author = "Ann") { return "<w:ins" + rev(id, author) + ">" + run(text) + "</w:ins>"; }
QByteArray deleted(int id, const char *text, const char *author = "Ann")
{
    return "<w:del" + rev(id, author) + "><w:r><w:delText xml:space=\"preserve\">" + QByteArray(text) + "</w:delText></w:r></w:del>";
}

// A text box of the person's own (a drawing in the text) that holds the paragraphs `inner`; `group` wraps the shape in a group, a form the box editor does not take.
QByteArray boxOf(const QByteArray &inner, bool group = false)
{
    return "<w:r><w:drawing xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
           "xmlns:wps=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\" xmlns:wpg=\"http://schemas.microsoft.com/office/word/2010/wordprocessingGroup\">"
           "<wp:anchor distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\" simplePos=\"0\" relativeHeight=\"1\" behindDoc=\"0\" locked=\"0\" layoutInCell=\"1\" allowOverlap=\"1\">"
           "<wp:simplePos x=\"0\" y=\"0\"/><wp:positionH relativeFrom=\"page\"><wp:posOffset>914400</wp:posOffset></wp:positionH><wp:positionV relativeFrom=\"page\"><wp:posOffset>228600</wp:posOffset></wp:positionV>"
           "<wp:extent cx=\"2270000\" cy=\"854000\"/><wp:effectExtent l=\"0\" t=\"0\" r=\"0\" b=\"0\"/><wp:wrapNone/><wp:docPr id=\"7\" name=\"Box\"/><wp:cNvGraphicFramePr/>"
           "<a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\">" + QByteArray(group ? "<wpg:wgp>" : "") +
           "<wps:wsp><wps:cNvSpPr txBox=\"1\"/><wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/><a:ext cx=\"2270000\" cy=\"854000\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></wps:spPr>"
           "<wps:txbx><w:txbxContent>" + inner + "</w:txbxContent></wps:txbx><wps:bodyPr/></wps:wsp>" + QByteArray(group ? "</wpg:wgp>" : "") + "</a:graphicData></a:graphic></wp:anchor></w:drawing></w:r>";
}

// A text box as a newer program writes it with a copy for older ones: the drawing is the choice that names the shape format, and a drawing in the older form, with its own copy of the words, is the
// fallback.
QByteArray boxWithFallback(const QByteArray &inner, const QByteArray &fallbackInner, bool group = false)
{
    const QByteArray drawing = boxOf(inner, group);
    const QByteArray d = drawing.mid(5, drawing.size() - 5 - 6);   // (without the run around it)
    return "<w:r><mc:AlternateContent xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\"><mc:Choice xmlns:wps=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\" "
           "xmlns:wpg=\"http://schemas.microsoft.com/office/word/2010/wordprocessingGroup\" Requires=\"" + QByteArray(group ? "wpg" : "wps") + "\">" + d + "</mc:Choice><mc:Fallback>"
           "<w:pict xmlns:v=\"urn:schemas-microsoft-com:vml\"><v:shape id=\"b1\" style=\"width:179pt;height:67pt\"><v:textbox><w:txbxContent>" + fallbackInner + "</w:txbxContent></v:textbox></v:shape></w:pict>"
           "</mc:Fallback></mc:AlternateContent></w:r>";
}

// What a selection holds, without the one-character pieces that mark where a change begins and ends.
QString plainSelection(const QTextCursor &c) { return c.selectedText().remove(QChar::ObjectReplacementCharacter); }

// The text of the box (the first drawing) in the saved file.
QByteArray savedBox(WriteDoc &doc)
{
    const QByteArray x = documentXml(doc.toDocx());
    const qsizetype a = x.indexOf("<w:txbxContent"), b = x.indexOf("</w:txbxContent>");
    return a < 0 || b < 0 ? QByteArray() : x.mid(a, b - a);
}

// A package of a document whose body is `body`, with two numberings: 1 is a numbered list (three levels) and 2 is a bulleted one.
QByteArray makeDocxNumbered(const QByteArray &body, const QByteArray &styles = QByteArray())
{
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    w.addPart(QStringLiteral("/word/document.xml"), xml(QByteArray("<w:document ") + kNs + "><w:body>" + body + "</w:body></w:document>"),
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    QByteArray levels, bullets;
    for (int i = 0; i < 3; ++i) {
        levels += "<w:lvl w:ilvl=\"" + QByteArray::number(i) + "\"><w:start w:val=\"1\"/><w:numFmt w:val=\"decimal\"/><w:lvlText w:val=\"%" + QByteArray::number(i + 1) + ".\"/><w:lvlJc w:val=\"left\"/>"
                  "<w:pPr><w:ind w:left=\"" + QByteArray::number(720 * (i + 1)) + "\" w:hanging=\"360\"/></w:pPr></w:lvl>";
        bullets += "<w:lvl w:ilvl=\"" + QByteArray::number(i) + "\"><w:start w:val=\"1\"/><w:numFmt w:val=\"bullet\"/><w:lvlText w:val=\"o\"/><w:lvlJc w:val=\"left\"/>"
                   "<w:pPr><w:ind w:left=\"" + QByteArray::number(720 * (i + 1)) + "\" w:hanging=\"360\"/></w:pPr></w:lvl>";
    }
    w.addPart(QStringLiteral("/word/numbering.xml"),
              xml(QByteArray("<w:numbering ") + kNs + "><w:abstractNum w:abstractNumId=\"0\"><w:multiLevelType w:val=\"multilevel\"/>" + levels + "</w:abstractNum><w:abstractNum w:abstractNumId=\"1\">"
                  "<w:multiLevelType w:val=\"multilevel\"/>" + bullets + "</w:abstractNum><w:num w:numId=\"1\"><w:abstractNumId w:val=\"0\"/></w:num><w:num w:numId=\"2\"><w:abstractNumId w:val=\"1\"/></w:num></w:numbering>"),
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.numbering+xml"));
    w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("numbering"), QStringLiteral("/word/numbering.xml"));
    if (!styles.isEmpty()) {
        w.addPart(QStringLiteral("/word/styles.xml"), xml(QByteArray("<w:styles ") + kNs + ">" + styles + "</w:styles>"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"));
        w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("styles"), QStringLiteral("/word/styles.xml"));
    }
    return w.finish();
}

QByteArray numPr(int numId, int level, const QByteArray &mark = QByteArray())
{
    return "<w:numPr><w:ilvl w:val=\"" + QByteArray::number(level) + "\"/><w:numId w:val=\"" + QByteArray::number(numId) + "\"/>" + mark + "</w:numPr>";
}

// The paragraphs of the saved document's text, each as its XML.
QStringList savedParagraphs(WriteDoc &doc)
{
    const QString x = QString::fromUtf8(documentXml(doc.toDocx()));
    QStringList out;
    for (qsizetype at = x.indexOf(QStringLiteral("<w:p>")); at >= 0;) {
        const qsizetype next = x.indexOf(QStringLiteral("<w:p>"), at + 1), end = x.indexOf(QStringLiteral("</w:p>"), at);
        out << x.mid(at, (end < 0 ? x.size() : end) - at);
        at = next;
    }
    return out;
}

// The list a saved paragraph is in, as "numId/level", or "-" for none.
QString listOf(const QString &paragraph)
{
    static const QRegularExpression re(QStringLiteral("<w:numPr><w:ilvl w:val=\"(\\d+)\"/><w:numId w:val=\"(\\d+)\"/>"));
    const QRegularExpressionMatch m = re.match(paragraph);
    return m.hasMatch() ? m.captured(2) + QLatin1Char('/') + m.captured(1) : QStringLiteral("-");
}

// What one paragraph command made of a document in a window: the document's file before and after, what the window saved, the status bar's words, and whether one Undo took it all back.
struct ParagraphRun {
    QByteArray before, after, saved;
    QString notice;
    int marks = 0;
    bool oneUndo = false;
};

// What the window's own save writes (a copy of the document), as the package's bytes.
QByteArray savedByWindow(WriteWindow &w)
{
    QTemporaryDir dir;
    const QString path = dir.filePath(QStringLiteral("saved.docx"));
    if (!w.saveTo(path, true)) return QByteArray();
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return QByteArray();
    return f.readAll();
}

// The page sizes of the sections in a saved document, in order, as "width x height" in twentieths of a point.
QStringList pageSizes(const QByteArray &x)
{
    static const QRegularExpression tag(QStringLiteral("<w:pgSz ([^>]*)/>")), wide(QStringLiteral("\\bw:w=\"(\\d+)\"")), high(QStringLiteral("\\bw:h=\"(\\d+)\""));
    QStringList out;
    const QString text = QString::fromUtf8(x);
    for (QRegularExpressionMatchIterator it = tag.globalMatch(text); it.hasNext();) {
        const QString attrs = it.next().captured(1);
        out << wide.match(attrs).captured(1) + QLatin1Char('x') + high.match(attrs).captured(1);
    }
    return out;
}

// A section's properties of a page `w` by `h` (twentieths of a point), with `change` (a record of a change) last.
QByteArray sectionProps(int w, int h, const QByteArray &change = QByteArray())
{
    return "<w:sectPr><w:pgSz w:w=\"" + QByteArray::number(w) + "\" w:h=\"" + QByteArray::number(h) + "\"/><w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" w:left=\"1440\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/>" + change + "</w:sectPr>";
}

// The record of a change of a section's properties that keeps a page `w` by `h`.
QByteArray sectionChange(int id, int w, int h)
{
    return "<w:sectPrChange" + rev(id) + ">" + sectionProps(w, h) + "</w:sectPrChange>";
}

// A package like makeDocx's whose elements use the prefix x for the word-processing namespace (the body is given with w and is rewritten).
QByteArray makeDocxPrefixed(QByteArray body)
{
    body.replace("w:", "x:");
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    w.addPart(QStringLiteral("/word/document.xml"),
              xml("<x:document xmlns:x=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"><x:body>" + body + "</x:body></x:document>"),
              QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    return w.finish();
}

// The look of a tracked change's run when changes are marked: its fragment's format as the text engine resolves it.
QTextCharFormat shownFormat(WriteDoc &doc, const QString &text)
{
    for (QTextBlock b = doc.story()->begin(); b.isValid(); b = b.next())
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it)
            if (!it.fragment().charFormat().hasProperty(prop::Atom) && it.fragment().text() == text) return resolveCharFormat(it.fragment().charFormat(), doc.flow().env);
    return QTextCharFormat();
}

// Puts the person's choices for drawing changes back as they were when the test ends.
struct MarkupGuard {
    tp::RevisionMarkup saved = tp::revisionMarkup();
    ~MarkupGuard()
    {
        tp::revisionMarkup() = saved;
        ++tp::revisionMarkup().generation;
    }
};

QByteArray moveFromOf(const char *name, int id, const char *text) { return "<w:moveFromRangeStart w:id=\"" + QByteArray::number(id) + "\" w:name=\"" + name + "\"/><w:moveFrom" + rev(id + 1) + "><w:r><w:delText>" + text + "</w:delText></w:r></w:moveFrom><w:moveFromRangeEnd w:id=\"" + QByteArray::number(id) + "\"/>"; }
QByteArray moveToOf(const char *name, int id, const char *text) { return "<w:moveToRangeStart w:id=\"" + QByteArray::number(id) + "\" w:name=\"" + name + "\"/><w:moveTo" + rev(id + 1) + "><w:r><w:t>" + text + "</w:t></w:r></w:moveTo><w:moveToRangeEnd w:id=\"" + QByteArray::number(id) + "\"/>"; }

// The number of rows of an image that have a pixel of the strong blue the tests give the change bars, and where they are across (the mean column).
struct BarRows {
    int rows = 0;
    double meanX = 0;
};
BarRows blueBars(const QImage &img)
{
    BarRows out;
    qint64 sum = 0, n = 0;
    for (int y = 0; y < img.height(); ++y) {
        bool any = false;
        for (int x = 0; x < img.width(); ++x) {
            const QColor c = img.pixelColor(x, y);
            if (c.blue() > 200 && c.red() < 70 && c.green() < 70) {
                any = true;
                sum += x;
                ++n;
            }
        }
        if (any) ++out.rows;
    }
    out.meanX = n ? double(sum) / double(n) : 0;
    return out;
}

// What the paragraphs say when the changes are shown as the document stands: the text that is not hidden, a paragraph to a line.
QString finalText(const WriteDoc &doc)
{
    QStringList lines;
    for (QTextBlock b = doc.story()->begin(); b.isValid(); b = b.next()) {
        QString line;
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextCharFormat cf = it.fragment().charFormat();
            if (cf.hasProperty(prop::TrackedDeleted)) continue;
            QString t = it.fragment().text();
            t.remove(QChar::ObjectReplacementCharacter);
            line += t;
        }
        lines << line;
    }
    return lines.join(QLatin1Char('\n'));
}

// The same with the changes' deletions in their places.
// What the lines of the text say, each line's words, as the engine lays the story out with the way changes are shown now.
QStringList lineTexts(WriteDoc &doc)
{
    FrameSpec fs;
    fs.size = QSizeF(468, 600);
    fs.insets = QMarginsF(0, 0, 0, 0);
    fs.hyphenate = false;
    StoryLayout layout;
    layout.build(doc.story(), {fs}, doc.flow().env);
    QStringList lines;
    for (const auto &l : layout.lineInfo(0)) lines << QString(l.text).remove(QChar(0x2060)).trimmed();
    return lines;
}

QStringList flaggedWords(SpellCheck &sc, WriteDoc &doc)
{
    const QString text = doc.story()->toPlainText();
    QStringList out;
    for (const auto &r : sc.misspelledIn(0, doc.story()->characterCount())) out << text.mid(r.first, r.second - r.first);
    return out;
}

QString comments_text(WriteDoc &doc) { return comments(doc).value(0).text; }
bool comments_done(WriteDoc &doc, int id) { return commentById(doc, id) && commentById(doc, id)->done; }

QString textWithDeletions(const WriteDoc &doc)
{
    QStringList lines;
    for (QTextBlock b = doc.story()->begin(); b.isValid(); b = b.next()) {
        QString t = b.text();
        t.remove(QChar::ObjectReplacementCharacter);
        lines << t;
    }
    return lines.join(QLatin1Char('\n'));
}

// A package with comments: the document, and the comments part with its extensions. `parts` are (name, relationship type's end, content XML without the root).
QByteArray makeDocxWithComments(const QByteArray &body, const QByteArray &comments, const QByteArray &extended = QByteArray(), const QByteArray &ids = QByteArray(), const QByteArray &people = QByteArray())
{
    office::PackageWriter w;
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    const QByteArray ns = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:w14=\"http://schemas.microsoft.com/office/word/2010/wordml\" xmlns:w15=\"http://schemas.microsoft.com/office/word/2012/wordml\" xmlns:w16cid=\"http://schemas.microsoft.com/office/word/2016/wordml/cid\"";
    w.addPart(QStringLiteral("/word/document.xml"), xml("<w:document " + ns + "><w:body>" + body + "</w:body></w:document>"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    w.addPart(QStringLiteral("/word/comments.xml"), xml("<w:comments " + ns + ">" + comments + "</w:comments>"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.comments+xml"));
    w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("comments"), QStringLiteral("/word/comments.xml"));
    if (!extended.isEmpty()) {
        w.addPart(QStringLiteral("/word/commentsExtended.xml"), xml("<w15:commentsEx " + ns + ">" + extended + "</w15:commentsEx>"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.commentsExtended+xml"));
        w.addRelationship(QStringLiteral("/word/document.xml"), QStringLiteral("http://schemas.microsoft.com/office/2011/relationships/commentsExtended"), QStringLiteral("/word/commentsExtended.xml"));
    }
    if (!ids.isEmpty()) {
        w.addPart(QStringLiteral("/word/commentsIds.xml"), xml("<w16cid:commentsIds " + ns + ">" + ids + "</w16cid:commentsIds>"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.commentsIds+xml"));
        w.addRelationship(QStringLiteral("/word/document.xml"), QStringLiteral("http://schemas.microsoft.com/office/2016/09/relationships/commentsIds"), QStringLiteral("/word/commentsIds.xml"));
    }
    if (!people.isEmpty()) {
        w.addPart(QStringLiteral("/word/people.xml"), xml("<w15:people " + ns + ">" + people + "</w15:people>"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.people+xml"));
        w.addRelationship(QStringLiteral("/word/document.xml"), QStringLiteral("http://schemas.microsoft.com/office/2011/relationships/people"), QStringLiteral("/word/people.xml"));
    }
    return w.finish();
}

QByteArray partOf(const QByteArray &zip, const char *name)
{
    office::Package p;
    p.read(zip);
    return p.part(QString::fromLatin1(name));
}

QByteArray commentElement(int id, const char *author, const char *text, const char *paraId, const char *date = "2020-02-02T10:00:00Z")
{
    return "<w:comment w:id=\"" + QByteArray::number(id) + "\" w:author=\"" + author + "\" w:date=\"" + date + "\" w:initials=\"AB\"><w:p w14:paraId=\"" + paraId +
           "\" w14:textId=\"77777777\"><w:r><w:annotationRef/></w:r><w:r><w:t>" + text + "</w:t></w:r></w:p></w:comment>";
}

// A paragraph with a comment on the words in it.
QByteArray commented(int id, const char *words) { return "<w:commentRangeStart w:id=\"" + QByteArray::number(id) + "\"/>" + run(words) + "<w:commentRangeEnd w:id=\"" + QByteArray::number(id) + "\"/><w:r><w:commentReference w:id=\"" + QByteArray::number(id) + "\"/></w:r>"; }

// The comments of a document as the shared thread script (tests/pub/threadscript.h) sees them: the n-th thread is the n-th comment that is not a reply, in the order of the text.
struct WriteThreads {
    std::unique_ptr<WriteDoc> doc;
    WriteThreads()
    {
        doc = open(makeDocx(para(run(QByteArray(400, 'a').constData()))));
        doc->setReviewer(QStringLiteral("Zed Ypsilon"), QStringLiteral("ZY"));
    }
    QVector<Comment> roots()
    {
        QVector<Comment> out;
        for (const Comment &c : comments(*doc))
            if (c.parent < 0) out.push_back(c);
        std::stable_sort(out.begin(), out.end(), [](const Comment &a, const Comment &b) { return a.from < b.from; });
        return out;
    }
    // The comments of thread t, the first one and then the replies in the order they were made.
    QVector<Comment> entriesOf(int t)
    {
        const QVector<Comment> r = roots();
        QVector<Comment> out;
        if (t < 0 || t >= r.size()) return out;
        out.push_back(r[t]);
        QVector<Comment> replies = repliesTo(*doc, r[t].id);
        std::stable_sort(replies.begin(), replies.end(), [](const Comment &a, const Comment &b) { return a.id < b.id; });
        out += replies;
        return out;
    }
    int idOf(int t, int e) { return entriesOf(t).value(e, Comment()).id; }
    bool start(const QString &text)
    {
        QTextCursor c(doc->story());
        c.setPosition(doc->story()->characterCount() - 2);
        return addComment(*doc, c, text) > 0;
    }
    bool reply(int t, int e, const QString &text)
    {
        const int id = idOf(t, e);
        return id >= 0 && replyToComment(*doc, id, text) > 0;
    }
    bool edit(int t, int e, const QString &text) { return setCommentText(*doc, idOf(t, e), text); }
    bool resolve(int t, bool done) { return setCommentDone(*doc, idOf(t, 0), done); }
    bool remove(int t, int e) { return deleteComment(*doc, idOf(t, e)) > 0; }
    void removeAll() { deleteAllComments(*doc); }
    QStringList state()
    {
        QStringList out;
        for (int t = 0; t < roots().size(); ++t) {
            QStringList words;
            for (const Comment &c : entriesOf(t)) words << c.text;
            out << words.join(QLatin1String(" | ")) + (roots()[t].done ? QStringLiteral(" [resolved]") : QString());
        }
        return out;
    }
    QString author(int t, int e) { return entriesOf(t).value(e).author; }
    int step(int t, bool forward)
    {
        const QVector<Comment> r = roots();
        const int from = r[t].from;
        const std::optional<Comment> to = forward ? nextComment(*doc, from) : previousComment(*doc, from);
        if (!to) return -1;
        for (int i = 0; i < r.size(); ++i)
            if (r[i].id == to->id) return i;
        return -1;
    }
    int entries(int t) { return int(entriesOf(t).size()); }
    int threadCount() { return int(roots().size()); }
};

} // namespace

// ---- Compare: moved text and changed formatting

const char kMoveText[] = "alpha bravo charlie delta echo foxtrot golf hotel india juliet kilo lima";   // (twelve words)

QStringList bodyTexts(const WriteDoc &doc)
{
    QStringList out;
    for (QTextBlock b = doc.story()->begin(); b.isValid(); b = b.next()) {
        QString t = b.text();
        t.remove(QChar::ObjectReplacementCharacter);
        out << t;
    }
    return out;
}

int countOf(const QByteArray &haystack, const char *needle) { return int(haystack.count(needle)); }

QByteArray boldRun(const char *text) { return QByteArray("<w:r><w:rPr><w:b/></w:rPr><w:t xml:space=\"preserve\">") + text + "</w:t></w:r>"; }

// The limits the compare tests change, and the work the last compare through `compared` did (each compare has its own context; these are what a test hands it).
CompareContext &testContext()
{
    static CompareContext context;
    return context;
}

std::unique_ptr<WriteDoc> compared(const QByteArray &one, const QByteArray &two, CompareOptions o = CompareOptions(), QString *note = nullptr, int *changes = nullptr)
{
    auto original = open(makeDocx(one)), revised = open(makeDocx(two));
    o.author = QStringLiteral("Reviewer");
    return compareDocumentsWith(testContext(), *original, *revised, o, changes, nullptr, {}, note);
}

// The result accepted is the revised text, and rejected is the original's.
void verifyAcceptsAndRejects(const QByteArray &one, const QByteArray &two, const CompareOptions &o = CompareOptions())
{
    auto original = open(makeDocx(one)), revised = open(makeDocx(two));
    CompareOptions options = o;
    options.author = QStringLiteral("Reviewer");
    CompareContext context;
    context.limits = testContext().limits;
    auto result = compareDocumentsWith(context, *original, *revised, options);
    QVERIFY(result);
    auto rejected = open(result->toDocx());
    rejectAll(*rejected);
    QCOMPARE(bodyTexts(*rejected), bodyTexts(*original));
    auto accepted = open(result->toDocx());
    acceptAll(*accepted);
    QCOMPARE(bodyTexts(*accepted), bodyTexts(*revised));
}

// Puts the limits the compare tests change back as they were.
struct CompareLimitsGuard {
    CompareLimits saved = testContext().limits;
    ~CompareLimitsGuard() { testContext().limits = saved; }
};

QString words(const char *prefix, int n)
{
    QStringList w;
    for (int i = 0; i < n; ++i) w << QStringLiteral("%1%2").arg(QLatin1String(prefix)).arg(i);
    return w.join(QLatin1Char(' '));
}

// A package with a header, a footer, a footnote, and an endnote, each given as the XML of its paragraphs (a story left empty has no part); the text has a reference to each note.
struct StoryParts {
    QByteArray body = para(run("body ") + inserted(30, "new "));
    QByteArray header, footer, footnote, endnote;
    const char *headerType = "default";
};
QByteArray makeDocxWithStories(const StoryParts &parts)
{
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    const QString type = QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.");
    const QByteArray ns = QByteArray(kNs) + " xmlns:v=\"urn:schemas-microsoft-com:vml\"";
    office::PackageWriter w;
    QByteArray refs, sect;
    if (!parts.footnote.isEmpty()) refs += "<w:r><w:footnoteReference w:id=\"2\"/></w:r>";
    if (!parts.endnote.isEmpty()) refs += "<w:r><w:endnoteReference w:id=\"2\"/></w:r>";
    if (!parts.header.isEmpty()) sect += "<w:headerReference w:type=\"" + QByteArray(parts.headerType) + "\" r:id=\"rIdH\"/>";
    if (!parts.footer.isEmpty()) sect += "<w:footerReference w:type=\"default\" r:id=\"rIdF\"/>";
    QByteArray body = parts.body;
    if (!refs.isEmpty()) body += para(refs);
    body += "<w:sectPr>" + sect + "</w:sectPr>";
    w.addPart(QStringLiteral("/word/document.xml"), xml("<w:document " + ns + "><w:body>" + body + "</w:body></w:document>"), type + QStringLiteral("document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    if (!parts.header.isEmpty()) {
        w.addPart(QStringLiteral("/word/header1.xml"), xml("<w:hdr " + ns + ">" + parts.header + "</w:hdr>"), type + QStringLiteral("header+xml"));
        w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdH"), rel + QStringLiteral("header"), QStringLiteral("/word/header1.xml"));
    }
    if (!parts.footer.isEmpty()) {
        w.addPart(QStringLiteral("/word/footer1.xml"), xml("<w:ftr " + ns + ">" + parts.footer + "</w:ftr>"), type + QStringLiteral("footer+xml"));
        w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdF"), rel + QStringLiteral("footer"), QStringLiteral("/word/footer1.xml"));
    }
    if (!parts.footnote.isEmpty()) {
        w.addPart(QStringLiteral("/word/footnotes.xml"), xml("<w:footnotes " + ns + "><w:footnote w:id=\"2\">" + parts.footnote + "</w:footnote></w:footnotes>"), type + QStringLiteral("footnotes+xml"));
        w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("footnotes"), QStringLiteral("/word/footnotes.xml"));
    }
    if (!parts.endnote.isEmpty()) {
        w.addPart(QStringLiteral("/word/endnotes.xml"), xml("<w:endnotes " + ns + "><w:endnote w:id=\"2\">" + parts.endnote + "</w:endnote></w:endnotes>"), type + QStringLiteral("endnotes+xml"));
        w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("endnotes"), QStringLiteral("/word/endnotes.xml"));
    }
    return w.finish();
}

// The same changes in every story: an insertion and then a deletion.
StoryParts everyStory()
{
    StoryParts p;
    p.header = para(inserted(33, "headin ") + deleted(34, "headout"));
    p.footer = para(inserted(37, "footin ") + deleted(38, "footout"));
    p.footnote = para(inserted(35, "noteIn ") + deleted(36, "noteOut"));
    p.endnote = para(inserted(39, "endIn ") + deleted(40, "endOut"));
    return p;
}

QStringList idsOf(const QVector<StoryRevision> &list)
{
    QStringList out;
    for (const StoryRevision &r : list) out << r.revision.id;
    return out;
}

// The look of a change's run in a story of the document, as the text engine resolves it for the way changes are shown now.
QTextCharFormat shownFormatIn(WriteDoc &doc, QTextDocument *story, const QString &text)
{
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next())
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it)
            if (!it.fragment().charFormat().hasProperty(prop::Atom) && it.fragment().text() == text) return resolveCharFormat(it.fragment().charFormat(), doc.flow().env);
    return QTextCharFormat();
}
QTextCharFormat storedFormatIn(QTextDocument *story, const QString &text)
{
    for (QTextBlock b = story->begin(); b.isValid(); b = b.next())
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it)
            if (!it.fragment().charFormat().hasProperty(prop::Atom) && it.fragment().text() == text) return it.fragment().charFormat();
    return QTextCharFormat();
}
int acceptAllOrReject(WriteDoc &doc, bool accept) { return accept ? acceptAll(doc) : rejectAll(doc); }
int acceptAllOrRejectKept(WriteDoc &doc, bool accept, int *kept) { return accept ? acceptAll(doc, kept) : rejectAll(doc, kept); }

// A table of `rows` (each a list of cell XML, with the row's properties), from the grid of `columns` columns of 2000 twentieths of a point; a paragraph follows it, as a table must be followed.
struct TableRow {
    QByteArray props;                 // the row's trPr children
    QVector<QByteArray> cells;        // each cell's tcPr children and then its paragraph's XML, joined as "<tcPr>|<p>"
};
QByteArray tableOf(const QVector<TableRow> &rows, int columns, const QByteArray &tblPr = "<w:tblW w:w=\"0\" w:type=\"auto\"/>")
{
    QByteArray out = "<w:tbl><w:tblPr>" + tblPr + "</w:tblPr><w:tblGrid>";
    for (int i = 0; i < columns; ++i) out += "<w:gridCol w:w=\"2000\"/>";
    out += "</w:tblGrid>";
    for (const TableRow &r : rows) {
        out += "<w:tr>" + (r.props.isEmpty() ? QByteArray() : "<w:trPr>" + r.props + "</w:trPr>");
        for (const QByteArray &c : r.cells) {
            const qsizetype bar = c.indexOf('|');
            out += "<w:tc><w:tcPr><w:tcW w:w=\"2000\" w:type=\"dxa\"/>" + c.left(bar) + "</w:tcPr>" + c.mid(bar + 1) + "</w:tc>";
        }
        out += "</w:tr>";
    }
    return out + "</w:tbl>" + para(run("after"));
}
QByteArray cellOf(const QByteArray &props, const QByteArray &content) { return props + "|" + content; }
QByteArray revTag(const char *name, int id, const char *author = "Ann") { return "<w:" + QByteArray(name) + rev(id, author) + "/>"; }

// (what the tests of a change of a table's look build)
struct LookCell {
    QByteArray now, was;   // the cell's properties after its width, and the old ones its record has (empty: no record)
};

// A cell of a table whose columns have their own widths (the tests of a column put in)
struct ColCell {
    int width;
    QByteArray extra;
    const char *text;
};

struct LookRow {
    QByteArray props;      // the row's properties
    bool record = true;    // the record of the row's old exceptions
    QByteArray rowWas;     // the old properties of the row, when it records them
    QVector<LookCell> cells;
    bool noneWas = false;  // the row records that it had no properties
};

struct LookCase {
    const char *name;
    std::function<void(WriteWindow &)> run;
    QByteArray recorded, accepted, rejected;   // the table once the change is made, and once it is accepted and rejected
};

// A table the way the reference program saves a change of how a table looks: the new properties of the table, of its rows, and of its cells, each with a record of the old ones, and ids that run on
// through the file in the order of the records (the table's, its grid's, then each row's and each cell's). A cell with no old properties has no record.
struct RefPropCell {
    QByteArray now, was, text;    // the cell's new properties after its width, the old ones as the record has them (empty: no record), and its words
};
struct RefPropRow {
    QByteArray props;
    QVector<RefPropCell> cells;
    bool record = true;           // the row's record of its old extra properties
};
QByteArray refPropTable(const QByteArray &tblNow, const QByteArray &tblWas, int columns, const QVector<RefPropRow> &rows, int wasColumns = -1)
{
    int id = 0;
    auto grid = [](int n) {
        QByteArray g;
        for (int i = 0; i < n; ++i) g += "<w:gridCol w:w=\"4680\"/>";
        return g;
    };
    QByteArray out = "<w:tbl><w:tblPr>" + tblNow + "<w:tblPrChange" + rev(id++) + "><w:tblPr>" + tblWas + "</w:tblPr></w:tblPrChange></w:tblPr><w:tblGrid>" + grid(columns) + "<w:tblGridChange" + rev(id++) +
                     "><w:tblGrid>" + grid(wasColumns < 0 ? columns : wasColumns) + "</w:tblGrid></w:tblGridChange></w:tblGrid>";
    for (const RefPropRow &r : rows) {
        out += "<w:tr>";
        if (r.record) out += "<w:tblPrEx><w:tblPrExChange" + rev(id++) + "><w:tblPrEx/></w:tblPrExChange></w:tblPrEx>";
        if (!r.props.isEmpty()) out += "<w:trPr>" + r.props + "</w:trPr>";
        for (const RefPropCell &c : r.cells) {
            out += "<w:tc><w:tcPr><w:tcW w:w=\"4680\" w:type=\"dxa\"/>" + c.now;
            if (!c.was.isEmpty()) out += "<w:tcPrChange" + rev(id++) + "><w:tcPr>" + c.was + "</w:tcPr></w:tcPrChange>";
            out += "</w:tcPr>" + para(run(c.text.constData())) + "</w:tc>";
        }
        out += "</w:tr>";
    }
    return out + "</w:tbl>" + para(run("after"));
}

int count(const QByteArray &haystack, const char *needle) { return int(haystack.count(needle)); }

// What a saved table says: the columns of its grid, and for each row the text of each cell and the columns the row takes (its cells' spans, and what the row leaves before and after).
struct SavedTable {
    int columns = 0;
    QVector<QStringList> rows;
    QVector<int> widths;
    bool valid() const
    {
        for (int w : widths)
            if (w != columns) return false;
        return true;
    }
};
QVector<SavedTable> savedTables(const QByteArray &xmlText)
{
    const QString w = QStringLiteral("http://schemas.openxmlformats.org/wordprocessingml/2006/main");
    QVector<SavedTable> out;
    QXmlStreamReader r(xmlText);
    int depth = 0, change = 0, span = 1;
    bool inRow = false, inCell = false;
    QString text;
    SavedTable cur;
    while (!r.atEnd()) {
        r.readNext();
        const QString n = r.name().toString();
        if (r.isStartElement()) {
            if (n == QLatin1String("tbl")) {
                if (++depth == 1) cur = SavedTable();
            } else if (n.endsWith(QLatin1String("Change"))) {
                ++change;
            } else if (depth == 1 && n == QLatin1String("gridCol") && !change) {
                ++cur.columns;
            } else if (depth == 1 && n == QLatin1String("tr")) {
                inRow = true;
                cur.rows.push_back({});
                cur.widths.push_back(0);
            } else if (depth == 1 && inRow && !inCell && !change && (n == QLatin1String("gridBefore") || n == QLatin1String("gridAfter"))) {
                cur.widths.last() += r.attributes().value(w, QStringLiteral("val")).toInt();
            } else if (depth == 1 && n == QLatin1String("tc")) {
                inCell = true;
                span = 1;
                text.clear();
            } else if (depth == 1 && inCell && !change && n == QLatin1String("gridSpan")) {
                span = r.attributes().value(w, QStringLiteral("val")).toInt();
            } else if (inCell && (n == QLatin1String("t") || n == QLatin1String("delText"))) {
                text += r.readElementText();
            }
        } else if (r.isEndElement()) {
            if (n == QLatin1String("tbl")) {
                if (depth == 1) out.push_back(cur);
                --depth;
            } else if (n.endsWith(QLatin1String("Change"))) {
                --change;
            } else if (depth == 1 && n == QLatin1String("tc")) {
                inCell = false;
                cur.rows.last() << text;
                cur.widths.last() += span;
            } else if (depth == 1 && n == QLatin1String("tr")) {
                inRow = false;
            }
        }
    }
    return out;
}

QByteArray partXml(const QByteArray &zip, const char *name)
{
    office::Package p;
    p.read(zip);
    return p.part(QString::fromLatin1(name));
}

// One command run with Track Changes on or off (see runCommand).
struct Ran {
        QByteArray before, after;
        bool said = false, enabled = false;
        int undos = 0;
    };

// ---- Compare: notes lined up by their words, tables paired by their place, and a paragraph after a table (helpers of the tests that follow ReviewTests::compare...)
struct NoteDoc {
    QByteArray body;
    QVector<const char *> notes;   // the words of the notes, for the Ids 2, 3, ...
    QByteArray endnote, header, footer;
};
static QByteArray fnRef(int id) { return "<w:r><w:footnoteReference w:id=\"" + QByteArray::number(id) + "\"/></w:r>"; }
static QByteArray enRef(int id) { return "<w:r><w:endnoteReference w:id=\"" + QByteArray::number(id) + "\"/></w:r>"; }
static QByteArray noteDocx(const NoteDoc &d)
{
    const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
    const QString type = QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.");
    const QByteArray ns = QByteArray(kNs) + " xmlns:v=\"urn:schemas-microsoft-com:vml\"";
    office::PackageWriter w;
    QByteArray sect;
    if (!d.header.isEmpty()) sect += "<w:headerReference w:type=\"default\" r:id=\"rIdH\"/>";
    if (!d.footer.isEmpty()) sect += "<w:footerReference w:type=\"default\" r:id=\"rIdF\"/>";
    w.addPart(QStringLiteral("/word/document.xml"), xml("<w:document " + ns + "><w:body>" + d.body + "<w:sectPr>" + sect + "</w:sectPr></w:body></w:document>"), type + QStringLiteral("document.main+xml"));
    w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
    if (!d.header.isEmpty()) {
        w.addPart(QStringLiteral("/word/header1.xml"), xml("<w:hdr " + ns + ">" + d.header + "</w:hdr>"), type + QStringLiteral("header+xml"));
        w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdH"), rel + QStringLiteral("header"), QStringLiteral("/word/header1.xml"));
    }
    if (!d.footer.isEmpty()) {
        w.addPart(QStringLiteral("/word/footer1.xml"), xml("<w:ftr " + ns + ">" + d.footer + "</w:ftr>"), type + QStringLiteral("footer+xml"));
        w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdF"), rel + QStringLiteral("footer"), QStringLiteral("/word/footer1.xml"));
    }
    if (!d.notes.isEmpty()) {
        QByteArray x = "<w:footnotes " + ns + ">";
        for (int k = 0; k < d.notes.size(); ++k) x += "<w:footnote w:id=\"" + QByteArray::number(k + 2) + "\">" + para(run(d.notes.at(k))) + "</w:footnote>";
        w.addPart(QStringLiteral("/word/footnotes.xml"), xml(x + "</w:footnotes>"), type + QStringLiteral("footnotes+xml"));
        w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("footnotes"), QStringLiteral("/word/footnotes.xml"));
    }
    if (!d.endnote.isEmpty()) {
        w.addPart(QStringLiteral("/word/endnotes.xml"), xml("<w:endnotes " + ns + "><w:endnote w:id=\"2\">" + d.endnote + "</w:endnote></w:endnotes>"), type + QStringLiteral("endnotes+xml"));
        w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("endnotes"), QStringLiteral("/word/endnotes.xml"));
    }
    return w.finish();
}
// A paragraph of the words "one", "two", ..., each followed by the mark of the note with the Id the list names (0: no mark; a negative Id: one more mark after the same word).
static QByteArray markedWords(std::initializer_list<int> ids)
{
    static const char *const names[] = {"one ", "two ", "three ", "four ", "five ", "six ", "seven "};
    QByteArray out;
    int n = 0;
    for (const int id : ids) {
        if (id < 0) {   // (a second mark after the same word)
            out += fnRef(-id);
            continue;
        }
        out += run(names[n++]);
        if (id) out += fnRef(id);
    }
    return para(out);
}
static QByteArray twoByTwo(const char *a, const char *b, const char *c = nullptr, const char *d = nullptr)
{
    QVector<TableRow> rows;
    rows.push_back({{}, {cellOf({}, para(run(a))), cellOf({}, para(run(b)))}});
    if (c) rows.push_back({{}, {cellOf({}, para(run(c))), cellOf({}, para(run(d)))}});
    return tableOf(rows, 2);
}
// The text of every story that Compare tells apart, one line each: the text, then the footnotes in the order of their marks.
static QStringList storyTexts(WriteDoc &doc)
{
    QStringList out;
    out << bodyTexts(doc).join(QLatin1Char('|'));
    QVector<std::pair<int, int>> order;
    for (const int id : doc.citedFootnotes()) {
        const QVector<int> refs = doc.footnoteReferences(id);
        order.push_back({refs.isEmpty() ? INT_MAX : refs.first(), id});
    }
    std::sort(order.begin(), order.end());
    for (const auto &o : std::as_const(order)) {
        const QTextDocument *s = doc.editableFootnote(o.second);
        QString t = s ? s->toPlainText() : QString();
        t.remove(QChar::ObjectReplacementCharacter);
        out << QStringLiteral("fn: ") + t.simplified();
    }
    return out;
}
struct Resolved {
    QStringList texts;
    bool tracked = false;   // a tracked change is left in the text, the notes, the header, or the footer
    QVector<SavedTable> tables;
};
static Resolved resolved(const QByteArray &saved, bool accept)
{
    Resolved r;
    auto d = open(saved);
    if (!d) return r;
    if (accept) acceptAll(*d); else rejectAll(*d);
    const QByteArray z = d->toDocx();
    for (const char *part : {"/word/document.xml", "/word/footnotes.xml", "/word/header1.xml", "/word/footer1.xml"})
        if (xmlHasChanges(partOf(z, part))) r.tracked = true;
    r.tables = savedTables(documentXml(z));
    auto again = open(z);
    if (again) r.texts = storyTexts(*again);
    return r;
}
struct AppCompared {
    QByteArray saved;
    QString status;
    int changes = -2;
    bool canUndo = false;   // (the result window has history to undo)
};
// Compare run as the person runs it: in the window of the first document, against the file of the second; the result window is saved to a file (and left closed).
static AppCompared compareInApp(const QByteArray &one, const QByteArray &two)
{
    AppCompared r;
    QTemporaryDir dir;
    if (!dir.isValid()) return r;
    QFile f(dir.filePath(QStringLiteral("revised.docx")));
    if (!f.open(QIODevice::WriteOnly)) return r;
    f.write(two);
    f.close();
    WriteWindow w;
    w.setNotifier([](const QString &, const QString &) {});
    w.show();
    w.setDocument(open(one), QString());
    CompareOptions o;
    o.author = QStringLiteral("Me");
    r.changes = w.compareWith(dir.filePath(QStringLiteral("revised.docx")), o);
    WriteWindow *made = nullptr;
    for (QWidget *top : QApplication::topLevelWidgets())
        if (auto *ww = qobject_cast<WriteWindow *>(top); ww && ww != &w && ww->isVisible()) made = ww;   // (the windows this closed are hidden; an address is not told from an earlier window's)
    if (!made) return r;
    r.status = made->statusBar()->currentMessage();
    r.canUndo = made->document()->canUndo();
    const QString path = dir.filePath(QStringLiteral("compared.docx"));
    if (made->saveTo(path)) {
        QFile s(path);
        if (s.open(QIODevice::ReadOnly)) r.saved = s.readAll();
    }
    made->document()->setModified(false);
    made->close();
    return r;
}

static QByteArray nestedTables(int depth, const char *leaf)
{
    QByteArray in = para(run(leaf));
    for (int d = 0; d < depth; ++d)
        in = "<w:tbl><w:tblPr/><w:tblGrid><w:gridCol w:w=\"4000\"/></w:tblGrid><w:tr><w:tc><w:tcPr><w:tcW w:w=\"4000\" w:type=\"dxa\"/></w:tcPr>" + para(run("lvl")) + in + "</w:tc></w:tr></w:tbl><w:p/>";
    return in;
}
static QByteArray textBoxRun(const char *words)
{
    return QByteArray("<w:r><w:drawing><wp:anchor xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
                      "xmlns:wps=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\" distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\" simplePos=\"0\" relativeHeight=\"1\" behindDoc=\"0\" locked=\"0\" layoutInCell=\"1\" allowOverlap=\"1\">"
                      "<wp:simplePos x=\"0\" y=\"0\"/><wp:positionH relativeFrom=\"page\"><wp:posOffset>100000</wp:posOffset></wp:positionH><wp:positionV relativeFrom=\"page\"><wp:posOffset>100000</wp:posOffset></wp:positionV>"
                      "<wp:extent cx=\"1270000\" cy=\"635000\"/><wp:wrapNone/><wp:docPr id=\"1\" name=\"Object\"/><wp:cNvGraphicFramePr/>"
                      "<a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\"><wps:wsp><wps:cNvSpPr txBox=\"1\"/><wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/>"
                      "<a:ext cx=\"1270000\" cy=\"635000\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></wps:spPr><wps:txbx><w:txbxContent><w:p><w:r><w:t>") + words +
           "</w:t></w:r></w:p></w:txbxContent></wps:txbx><wps:bodyPr/></wps:wsp></a:graphicData></a:graphic></wp:anchor></w:drawing></w:r>";
}
static NoteDoc everyKindOfStory()
{
    NoteDoc d;
    d.notes = {"first note", "second note", "third note", "fourth note"};
    d.body = markedWords({2, 3, 4, 5}) + para(run("end ") + enRef(2)) + para(textBoxRun("box words")) + twoByTwo("a1", "a2", "b1", "b2") + nestedTables(2, "inner") + nestedTables(30, "deep");
    d.endnote = para(run("end note words"));
    d.header = para(run("header words"));
    d.footer = para(run("footer words"));
    return d;
}


// A window on the document, the first paragraphs (all the references) selected.
struct ManyNotesWindow {
    WriteWindow w;
    WriteDoc *doc = nullptr;
    int n = 0;
    ManyNotesWindow(const QByteArray &zip, int notes, bool tracking) : n(notes)
    {
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(zip), QString());
        doc = w.document();
        doc->setReviewer(QStringLiteral("Zed"), QString());
        doc->setTrackChanges(tracking);
    }
    int paragraphsOfReferences() const { return (n + 9) / 10; }
    void selectReferences()
    {
        QTextDocument *st = doc->story();
        const QTextBlock last = st->findBlockByNumber(paragraphsOfReferences() - 1);
        QTextCursor c(st);
        c.setPosition(0);
        c.setPosition(last.position() + last.length() - 1, QTextCursor::KeepAnchor);
        w.view()->setCursor(c);
    }
    // Each of the references from `first` to `last` deleted on its own (the words between them stay), as a tracked change.
    void deleteReference(int first, int last)
    {
        for (int id = first; id <= last; ++id) {
            const QVector<int> at = doc->endnoteReferences(id);
            QVERIFY(!at.isEmpty());
            QTextCursor c(doc->story());
            c.setPosition(at.first());
            c.setPosition(at.first() + 1, QTextCursor::KeepAnchor);
            w.view()->setCursor(c);
            QTest::keyClick(w.view(), Qt::Key_Delete);
        }
    }
    void cutAndPasteAfter()
    {
        selectReferences();
        QTRY_VERIFY(w.act("edit.cut")->isEnabled());
        w.act("edit.cut")->trigger();
        QTextCursor c(doc->story());
        c.setPosition(doc->story()->findBlockByNumber(paragraphsOfReferences()).position());
        w.view()->setCursor(c);
        QTRY_VERIFY(w.act("edit.paste")->isEnabled());
        w.act("edit.paste")->trigger();
    }
};

// A window over paragraphs "P0 words", "P1 words", ... with Track Changes on, for the cut, paste, and drag of whole paragraphs. The clipboard is the program's own one in the test run
// (the tests of cut and paste here use it too); it is cleared when the window goes, so nothing of it is left to a test after this one.
struct MoveWindow {
    WriteWindow w;
    WriteDoc *doc = nullptr;
    explicit MoveWindow(int paragraphs = 5, bool tracking = true) : MoveWindow(makeDocx(bodyOf(paragraphs)), tracking) {}
    static QByteArray bodyOf(int paragraphs)
    {
        QByteArray body;
        for (int i = 0; i < paragraphs; ++i) body += para(run(("P" + QByteArray::number(i) + " words").constData()));
        return body;
    }
    explicit MoveWindow(const QByteArray &docx, bool tracking = true)
    {
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(docx), QString());
        doc = w.document();
        doc->setReviewer(QStringLiteral("Zed"), QString());
        doc->setTrackChanges(tracking);
        QApplication::clipboard()->clear();
    }
    ~MoveWindow() { QApplication::clipboard()->clear(); }
    int start(int block) const { return doc->story()->findBlockByNumber(block).position(); }
    // Paragraphs [first, last) selected whole: from the start of the first to the start of the one after the last.
    void select(int first, int last)
    {
        QTextCursor c(doc->story());
        c.setPosition(start(first));
        c.setPosition(start(last), QTextCursor::KeepAnchor);
        w.view()->setCursor(c);
    }
    void caretAtStartOf(int block)
    {
        QTextCursor c(doc->story());
        c.setPosition(start(block));
        w.view()->setCursor(c);
    }
    // From the start of paragraph `first` to the end of the last paragraph's words (the end of the text).
    void selectToEnd(int first)
    {
        QTextCursor c(doc->story());
        c.setPosition(start(first));
        c.setPosition(doc->story()->characterCount() - 1, QTextCursor::KeepAnchor);
        w.view()->setCursor(c);
    }
    void cutToEndAndPasteBefore(int first, int block)
    {
        selectToEnd(first);
        QTRY_VERIFY(w.act("edit.cut")->isEnabled());
        w.act("edit.cut")->trigger();
        caretAtStartOf(block);
        QTRY_VERIFY(w.act("edit.paste")->isEnabled());
        w.act("edit.paste")->trigger();
    }
    void cutAndPasteBefore(int first, int last, int block)
    {
        select(first, last);
        QTRY_VERIFY(w.act("edit.cut")->isEnabled());
        w.act("edit.cut")->trigger();
        caretAtStartOf(block);
        QTRY_VERIFY(w.act("edit.paste")->isEnabled());
        w.act("edit.paste")->trigger();
    }
    QVector<Revision::Kind> kinds() const
    {
        QVector<Revision::Kind> out;
        for (const Revision &r : revisionsIn(doc->story())) out.push_back(r.kind);
        return out;
    }
    int count(Revision::Kind kind) const { return int(kinds().count(kind)); }
};

// Three sections of a heading and a paragraph each: H0 B0, H1 B1, H2 B2. The headings have an outline level (and the second one a look of its own, which goes with it).
QByteArray sectionsBody(int bodiesInTheMiddle = 1)
{
    QByteArray body = para(run("H0"), "<w:outlineLvl w:val=\"0\"/>") + para(run("B0"));
    body += para(run("H1"), "<w:jc w:val=\"center\"/><w:outlineLvl w:val=\"0\"/>");
    for (int i = 0; i < bodiesInTheMiddle; ++i) body += para(run(("B1." + QByteArray::number(i)).constData()));
    body += para(run("H2"), "<w:outlineLvl w:val=\"0\"/>") + para(run("B2"));
    return body;
}
int headingPosition(const WriteDoc &doc, const QString &text)
{
    for (QTextBlock b = doc.story()->begin(); b.isValid(); b = b.next())
        if (b.text().remove(QChar::ObjectReplacementCharacter) == text) return b.position();
    return -1;
}
struct SectionWindow {
    MoveWindow m;
    int signals = 0;
    QMetaObject::Connection connection;
    explicit SectionWindow(const QByteArray &body = sectionsBody()) : m(makeDocx(body)) { connection = QObject::connect(m.doc, &WriteDoc::untrackedChange, [this] { ++signals; }); }
    struct Package {};   // (the document is the whole package, not the XML of its body)
    SectionWindow(const QByteArray &package, Package) : m(package) { connection = QObject::connect(m.doc, &WriteDoc::untrackedChange, [this] { ++signals; }); }
    ~SectionWindow() { QObject::disconnect(connection); }
    // The command, with the caret in the heading.
    void command(const char *heading, bool up)
    {
        QTextCursor c(m.doc->story());
        c.setPosition(headingPosition(*m.doc, QString::fromLatin1(heading)));
        m.w.view()->setCursor(c);
        m.w.refreshNow();
        QTRY_VERIFY(m.w.act(up ? "view.moveSectionUp" : "view.moveSectionDown")->isEnabled());
        m.w.act(up ? "view.moveSectionUp" : "view.moveSectionDown")->trigger();
    }
    // The command again, with the caret where the last one left it.
    void again(bool up)
    {
        m.w.refreshNow();
        QTRY_VERIFY(m.w.act(up ? "view.moveSectionUp" : "view.moveSectionDown")->isEnabled());
        m.w.act(up ? "view.moveSectionUp" : "view.moveSectionDown")->trigger();
    }
};

// Four sections of a heading and a paragraph each.
QByteArray fourSectionsBody()
{
    QByteArray body;
    for (int i = 0; i < 4; ++i) body += para(run(("H" + QByteArray::number(i)).constData()), "<w:outlineLvl w:val=\"0\"/>") + para(run(("B" + QByteArray::number(i)).constData()));
    return body;
}

// What a section can hold in the middle that has to be kept whole where it goes.
enum class Held { Bookmark, Comment, Field, Control, Note };

class ReviewTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    // The run's settings are its own, and none reached the person's (checked at the end).
    void cleanupTestCase() { QVERIFY(jptest::settingsStayInTheRunsFolder()); }

    void initTestCase()
    {
        Q_INIT_RESOURCE(resources);
        Q_INIT_RESOURCE(write);
        setAppInfo(writeAppInfo());
        initCore();
    }

    // ---------------------------------------------------------------- finding changes
    void aDocumentsChangesAreListedWithTheirAuthorsDatesAndWords()
    {
        auto doc = open(makeDocx(para(run("one ") + inserted(1, "two ") + deleted(2, "three ", "Bob") + run("four"))));
        QVERIFY(doc);
        const QVector<Revision> all = revisionsIn(doc->story());
        QCOMPARE(all.size(), 2);
        QCOMPARE(all[0].kind, Revision::Insertion);
        QCOMPARE(all[0].author, QStringLiteral("Ann"));
        QCOMPARE(all[0].date, QDateTime(QDate(2020, 1, 1), QTime(0, 0), QTimeZone::UTC));
        QCOMPARE(revisionText(doc->story(), all[0]), QStringLiteral("two "));
        QCOMPARE(all[1].kind, Revision::Deletion);
        QCOMPARE(all[1].author, QStringLiteral("Bob"));
        QCOMPARE(revisionText(doc->story(), all[1]), QStringLiteral("three "));
        QCOMPARE(revisionCount(doc->story()), 2);
        QCOMPARE(revisionAuthors(doc->story()), QStringList({QStringLiteral("Ann"), QStringLiteral("Bob")}));
        // The deleted words are the paragraph's text, hidden from the lines.
        QCOMPARE(textWithDeletions(*doc), QStringLiteral("one two three four"));
        QCOMPARE(finalText(*doc), QStringLiteral("one two four"));
    }

    void aTrackedNumberingMarkIsWrittenBack()
    {
        // The mark of a numbering that was added while changes were tracked (w:ins in w:numPr) is part of the paragraph's numbering, and stays with it.
        const QByteArray mark = "<w:numPr><w:ilvl w:val=\"0\"/><w:numId w:val=\"1\"/><w:ins" + rev(5) + "/></w:numPr>";
        auto doc = open(makeDocx(para(run("item"), mark) + para(run("bare"), "<w:numPr><w:ins" + rev(6) + "/></w:numPr>") + para(run("plain"))));
        QVERIFY(doc);
        const QByteArray x = documentXml(doc->toDocx());
        QCOMPARE(x.count("<w:numPr>"), 2);
        QVERIFY2(x.contains("<w:ins w:id=\"5\"") && x.contains("<w:ins w:id=\"6\""), x.constData());
        QVERIFY2(QRegularExpression("<w:numPr><w:ins w:id=\"5\"[^>]*/></w:numPr>").match(QString::fromUtf8(x)).hasMatch(), x.constData());
    }

    void anRtfsTrackedChangesAreTrackedChanges()
    {
        const QByteArray rtf = "{\\rtf1\\ansi\\deff0{\\fonttbl{\\f0 Arial;}}{\\*\\revtbl{Unknown;}{Ann;}}\\pard Keep {\\revised\\revauth1 added}{\\deleted\\revauthdel1 gone} end\\par}";
        QString err;
        auto doc = WriteDoc::fromFile(rtf, &err);
        QVERIFY2(doc, qPrintable(err));
        QCOMPARE(revisionCount(doc->story()), 2);
        QCOMPARE(finalText(*doc), QStringLiteral("Keep added end"));
        QCOMPARE(revisionAuthors(doc->story()), QStringList{QStringLiteral("Ann")});
        QCOMPARE(acceptAll(*doc), 2);
        QCOMPARE(textWithDeletions(*doc), QStringLiteral("Keep added end"));
    }

    // ---------------------------------------------------------------- Accept and Reject
    void acceptAllKeepsInsertionsAndTakesDeletionsOut()
    {
        auto doc = open(makeDocx(para(run("one ") + inserted(1, "two ") + deleted(2, "three ") + run("four"))));
        QVERIFY(doc);
        QCOMPARE(acceptAll(*doc), 2);
        QCOMPARE(textWithDeletions(*doc), QStringLiteral("one two four"));
        QCOMPARE(revisionCount(doc->story()), 0);
        const QByteArray x = documentXml(doc->toDocx());
        QVERIFY2(!x.contains("<w:ins") && !x.contains("<w:del") && x.contains("two "), x.constData());
    }

    void rejectAllTakesInsertionsOutAndKeepsDeletions()
    {
        auto doc = open(makeDocx(para(run("one ") + inserted(1, "two ") + deleted(2, "three ") + run("four"))));
        QVERIFY(doc);
        QCOMPARE(rejectAll(*doc), 2);
        QCOMPARE(textWithDeletions(*doc), QStringLiteral("one three four"));
        QCOMPARE(finalText(*doc), QStringLiteral("one three four"));
        const QByteArray x = documentXml(doc->toDocx());
        QVERIFY2(!x.contains("<w:ins") && !x.contains("<w:del") && x.contains("three "), x.constData());
        // (The words are no longer hidden: they are text of the paragraph.)
        QVERIFY(!x.contains("vanish"));
    }

    void anInsertionThatWasDeletedIsGoneWhicheverWayItGoes()
    {
        const QByteArray both = "<w:ins" + rev(1) + "><w:del" + rev(2, "Bob") + "><w:r><w:delText>both</w:delText></w:r></w:del></w:ins>";
        for (const bool accept : {true, false}) {
            auto doc = open(makeDocx(para(run("a ") + both + run(" b"))));
            QVERIFY(doc);
            QCOMPARE(accept ? acceptAll(*doc) : rejectAll(*doc), 2);
            QCOMPARE(textWithDeletions(*doc), QStringLiteral("a  b"));
            QCOMPARE(revisionCount(doc->story()), 0);
        }
        // A deletion of someone's insertion, rejected, leaves the insertion.
        auto doc = open(makeDocx(para(run("a ") + both + run(" b"))));
        const QVector<Revision> all = revisionsIn(doc->story());
        QCOMPARE(all.size(), 2);
        QVector<Revision> deletions;
        for (const Revision &r : all)
            if (r.kind == Revision::Deletion) deletions << r;
        QCOMPARE(resolveRevisions(*doc, doc->story(), deletions, false), 1);
        QCOMPARE(textWithDeletions(*doc), QStringLiteral("a both b"));
        QCOMPARE(finalText(*doc), QStringLiteral("a both b"));
        QCOMPARE(revisionCount(doc->story()), 1);
    }

    void aDeletedParagraphMarkJoinsTheParagraphToTheNextWhenAccepted()
    {
        const QByteArray body = para(run("one ") + deleted(1, "gone"), "<w:rPr><w:del" + rev(2) + "/></w:rPr>") + para(run("two"));
        {
            auto doc = open(makeDocx(body));
            QVERIFY(doc);
            QCOMPARE(acceptAll(*doc), 2);
            QCOMPARE(textWithDeletions(*doc), QStringLiteral("one two"));
            QCOMPARE(doc->story()->blockCount(), 1);
        }
        {
            auto doc = open(makeDocx(body));
            QVERIFY(doc);
            QCOMPARE(rejectAll(*doc), 2);
            QCOMPARE(textWithDeletions(*doc), QStringLiteral("one gone\ntwo"));
            QCOMPARE(doc->story()->blockCount(), 2);
            const QByteArray x = documentXml(doc->toDocx());
            QVERIFY2(!x.contains("<w:del"), x.constData());
        }
    }

    void anInsertedParagraphMarkIsTakenAwayWhenRejected()
    {
        // "AAA" and "BBB" were one paragraph; Enter between them made the mark after "AAA" a new one.
        const QByteArray body = para(inserted(1, "AAA"), "<w:rPr><w:ins" + rev(2) + "/></w:rPr>") + para(run("BBB"));
        {
            auto doc = open(makeDocx(body));
            QVERIFY(doc);
            QCOMPARE(rejectAll(*doc), 2);
            QCOMPARE(textWithDeletions(*doc), QStringLiteral("BBB"));
            QCOMPARE(doc->story()->blockCount(), 1);
        }
        {
            auto doc = open(makeDocx(body));
            QVERIFY(doc);
            QCOMPARE(acceptAll(*doc), 2);
            QCOMPARE(textWithDeletions(*doc), QStringLiteral("AAA\nBBB"));
            const QByteArray x = documentXml(doc->toDocx());
            QVERIFY2(!x.contains("<w:ins"), x.constData());
        }
    }

    void aParagraphWhollyDeletedLeavesTheNextOneItsOwnLook()
    {
        const QByteArray body = para(run("keep")) + para(deleted(1, "all of it"), "<w:jc w:val=\"center\"/><w:rPr><w:del" + rev(2) + "/></w:rPr>") + para(run("tail"), "<w:jc w:val=\"right\"/>");
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        QCOMPARE(acceptAll(*doc), 2);
        QCOMPARE(textWithDeletions(*doc), QStringLiteral("keep\ntail"));
        QCOMPARE(doc->story()->findBlockByNumber(1).blockFormat().alignment(), Qt::AlignRight);
    }

    void aChangeOfRunPropertiesIsAcceptedByForgettingItAndRejectedByGivingTheOldOnesBack()
    {
        const QByteArray bold = "<w:r><w:rPr><w:b/><w:rPrChange" + rev(1) + "><w:rPr><w:i/></w:rPr></w:rPrChange></w:rPr><w:t>word</w:t></w:r>";
        auto doc = open(makeDocx(para(run("a ") + bold)));
        QVERIFY(doc);
        QVector<Revision> all = revisionsIn(doc->story());
        QCOMPARE(all.size(), 1);
        QCOMPARE(all[0].kind, Revision::Format);
        QCOMPARE(all[0].author, QStringLiteral("Ann"));
        auto weightAt = [&](int pos) {
            QTextCursor c(doc->story());
            c.setPosition(pos + 1);
            return c.charFormat();
        };
        QVERIFY(weightAt(2).fontWeight() >= QFont::DemiBold);
        QVERIFY(!weightAt(2).fontItalic());
        {
            auto accepted = open(makeDocx(para(run("a ") + bold)));
            QCOMPARE(acceptAll(*accepted), 1);
            QCOMPARE(revisionCount(accepted->story()), 0);
            const QByteArray x = documentXml(accepted->toDocx());
            QVERIFY2(!x.contains("rPrChange") && x.contains("<w:b/>") && !x.contains("<w:i/>"), x.constData());
        }
        QCOMPARE(rejectAll(*doc), 1);
        QCOMPARE(revisionCount(doc->story()), 0);
        QVERIFY(weightAt(2).fontWeight() < QFont::DemiBold);
        QVERIFY(weightAt(2).fontItalic());
        const QByteArray x = documentXml(doc->toDocx());
        QVERIFY2(!x.contains("rPrChange") && x.contains("<w:i/>") && !x.contains("<w:b/>"), x.constData());
    }

    void aChangeOfParagraphPropertiesIsRejectedByGivingTheOldOnesBack()
    {
        const QByteArray p = "<w:p><w:pPr><w:jc w:val=\"center\"/><w:pPrChange" + rev(1) + "><w:pPr><w:jc w:val=\"right\"/></w:pPr></w:pPrChange></w:pPr>" + run("x") + "</w:p>";
        {
            auto doc = open(makeDocx(p));
            QVERIFY(doc);
            QCOMPARE(revisionsIn(doc->story()).value(0).kind, Revision::ParagraphFormat);
            QCOMPARE(acceptAll(*doc), 1);
            QCOMPARE(doc->story()->begin().blockFormat().alignment(), Qt::AlignHCenter);
            QVERIFY(!documentXml(doc->toDocx()).contains("pPrChange"));
        }
        auto doc = open(makeDocx(p));
        QCOMPARE(rejectAll(*doc), 1);
        QCOMPARE(doc->story()->begin().blockFormat().alignment(), Qt::AlignRight);
        const QByteArray x = documentXml(doc->toDocx());
        QVERIFY2(!x.contains("pPrChange") && x.contains("w:val=\"right\"") && !x.contains("w:val=\"center\""), x.constData());
    }

    void acceptAndRejectAreOneStepEachAndUndoBringsBackTheExactDocument()
    {
        const QByteArray body = para(run("one ") + inserted(1, "two ") + deleted(2, "three ") + run("four"), "<w:rPr><w:ins" + rev(5) + "/></w:rPr>") +
                                para(deleted(3, "x"), "<w:rPr><w:del" + rev(6) + "/></w:rPr>") + para(run("tail"));
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        const QByteArray before = documentXml(doc->toDocx());
        const QString textBefore = textWithDeletions(*doc);
        QVERIFY(!doc->canUndo());
        QVERIFY(acceptAll(*doc) > 0);
        QVERIFY(doc->canUndo());
        QCOMPARE(revisionCount(doc->story()), 0);
        QVERIFY(doc->undo());
        QVERIFY2(!doc->canUndo(), "Accept All was more than one step");
        QCOMPARE(textWithDeletions(*doc), textBefore);
        QCOMPARE(documentXml(doc->toDocx()), before);
        QVERIFY(doc->redo());
        QCOMPARE(revisionCount(doc->story()), 0);
        QVERIFY(doc->undo());
        QVERIFY(rejectAll(*doc) > 0);
        QVERIFY(doc->undo());
        QVERIFY(!doc->canUndo());
        QCOMPARE(documentXml(doc->toDocx()), before);
    }

    void thisChangeNextAndPreviousStepThroughTheChanges()
    {
        auto doc = open(makeDocx(para(run("a ") + inserted(1, "b ") + run("c ") + deleted(2, "d ") + run("e ") + inserted(3, "f"))));
        QVERIFY(doc);
        QTextDocument *s = doc->story();
        const QVector<Revision> all = revisionsIn(s);
        QCOMPARE(all.size(), 3);
        QVERIFY(!previousRevision(s, all[0].from));
        QCOMPARE(nextRevision(s, all[0].from)->id, QStringLiteral("2"));
        QCOMPARE(nextRevision(s, all[1].from)->id, QStringLiteral("3"));
        QVERIFY(!nextRevision(s, all[2].from));
        QCOMPARE(previousRevision(s, all[2].from)->id, QStringLiteral("2"));
        QCOMPARE(revisionAt(s, all[0].from + 2)->id, QStringLiteral("1"));
        QVERIFY(!revisionAt(s, all[0].to + 1));
        // Accepting at the caret does that one change and goes on to the next.
        QTextCursor c(s);
        c.setPosition(all[0].from + 2);
        QCOMPARE(resolveAtCursor(*doc, c, true), 1);
        QCOMPARE(revisionCount(s), 2);
        QCOMPARE(c.position(), nextRevision(s, 0)->from);
        QCOMPARE(revisionAt(s, c.position())->kind, Revision::Deletion);
        QCOMPARE(resolveAtCursor(*doc, c, false), 1);   // (the deletion rejected: the words stay)
        QCOMPARE(textWithDeletions(*doc), QStringLiteral("a b c d e f"));
        QCOMPARE(finalText(*doc), QStringLiteral("a b c d e f"));
        QCOMPARE(revisionCount(s), 1);
        // A selection takes every change it touches.
        QTextCursor all2(s);
        all2.select(QTextCursor::Document);
        QCOMPARE(resolveAtCursor(*doc, all2, false), 1);
        QCOMPARE(textWithDeletions(*doc), QStringLiteral("a b c d e "));
        QCOMPARE(revisionCount(s), 0);
    }

    // ---------------------------------------------------------------- Track Changes: making changes
    void typingWithTrackingWritesAnInsertionByTheReviewerWithTheTimeNow()
    {
        auto doc = open(makeDocx(para(run("hello"))));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed \"Z\" <&>"), QStringLiteral("Z"));
        doc->setTrackChanges(true);
        // (The time the mark says is the time of the change: set here, so that no turn of a second can matter; the real clock is read once below, for a mark made with none set.)
        constexpr qint64 kNow = 1767225600;   // 2026-01-01T00:00:00Z
        setRevisionTimeForTest(kNow);
        const auto clockBack = qScopeGuard([] { setRevisionTimeForTest(-1); });
        QTextCursor c(doc->story());
        c.setPosition(5);
        for (const QChar ch : QStringLiteral("abc")) insertText(*doc, c, QString(ch));
        QCOMPARE(finalText(*doc), QStringLiteral("helloabc"));
        const QByteArray x = documentXml(doc->toDocx());
        QCOMPARE(x.count("<w:ins "), 1);
        QCOMPARE(x.count("</w:ins>"), 1);
        const QRegularExpression tag(QStringLiteral("<w:ins w:id=\"(\\d+)\" w:author=\"([^\"]*)\" w:date=\"(\\d{4}-\\d\\d-\\d\\dT\\d\\d:\\d\\d:\\d\\dZ)\">"));
        const QRegularExpressionMatch m = tag.match(QString::fromUtf8(x));
        QVERIFY2(m.hasMatch(), x.constData());
        QCOMPARE(m.captured(2), QStringLiteral("Zed &quot;Z&quot; &lt;&amp;&gt;"));
        QCOMPARE(m.captured(3), QStringLiteral("2026-01-01T00:00:00Z"));
        // Without a time set, the mark has the time of the day it was made (a day's margin on either side: the second it falls in is not what is asked).
        setRevisionTimeForTest(-1);
        const qint64 before = QDateTime::currentSecsSinceEpoch();
        const QByteArray tagNow = revisionStartTag(*doc, QStringLiteral("ins"));
        const qint64 after = QDateTime::currentSecsSinceEpoch();
        QVERIFY2(tagNow.contains("w:date=\""), tagNow.constData());
        QDateTime stamp = QDateTime::fromString(QString::fromUtf8(tagNow.mid(tagNow.indexOf("w:date=\"") + 8, 20)), Qt::ISODate);
        QVERIFY2(stamp.isValid() && stamp.toSecsSinceEpoch() >= before - 86400 && stamp.toSecsSinceEpoch() <= after + 86400, tagNow.constData());
        QVERIFY2(x.contains("</w:ins>") && x.indexOf("abc") > x.indexOf("<w:ins ") && x.indexOf("abc") < x.indexOf("</w:ins>"), x.constData());
        // The document says it tracks, and the one who opens it again finds the change with its author.
        QVERIFY2(settingsXml(doc->toDocx()).contains("<w:trackRevisions/>"), settingsXml(doc->toDocx()).constData());
        auto again = open(doc->toDocx());
        QVERIFY(again);
        QVERIFY(again->trackChanges());
        QCOMPARE(revisionsIn(again->story()).value(0).author, QStringLiteral("Zed \"Z\" <&>"));
        QCOMPARE(revisionsIn(again->story()).value(0).kind, Revision::Insertion);
    }

    void eachTrackedEditIsOneStepOfTheHistoryAndUndoIsNeverCut()
    {
        auto doc = open(makeDocx(para(run("hello world"))));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed"), QString());
        doc->setTrackChanges(true);
        const QByteArray original = documentXml(doc->toDocx());
        QTextCursor c(doc->story());
        c.setPosition(5);
        insertText(*doc, c, QStringLiteral("X"));
        const QByteArray typed = documentXml(doc->toDocx());
        c.setPosition(7);
        c.setPosition(10, QTextCursor::KeepAnchor);
        removeSelection(*doc, c);
        const QByteArray deleted = documentXml(doc->toDocx());
        QVERIFY(deleted != typed);
        QVERIFY(doc->canUndo());
        // The selection's deletion is one step.
        QVERIFY(doc->undo());
        QCOMPARE(documentXml(doc->toDocx()), typed);
        QVERIFY(doc->redo());
        QCOMPARE(documentXml(doc->toDocx()), deleted);
        while (doc->canUndo()) QVERIFY(doc->undo());
        QCOMPARE(documentXml(doc->toDocx()), original);
        QVERIFY(!doc->canUndo());
        QVERIFY(doc->canRedo());
        while (doc->canRedo()) QVERIFY(doc->redo());
        QCOMPARE(documentXml(doc->toDocx()), deleted);
    }

    void deletingWithTrackingMarksTheTextDeletedAndKeepsIt()
    {
        auto doc = open(makeDocx(para(run("hello"))));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed"), QString());
        doc->setTrackChanges(true);
        QTextCursor c(doc->story());
        c.setPosition(1);
        c.setPosition(4, QTextCursor::KeepAnchor);
        removeSelection(*doc, c);
        QCOMPARE(textWithDeletions(*doc), QStringLiteral("hello"));
        QCOMPARE(finalText(*doc), QStringLiteral("ho"));
        const QByteArray x = documentXml(doc->toDocx());
        QVERIFY2(x.contains("<w:delText xml:space=\"preserve\">ell</w:delText></w:r></w:del>") && x.count("<w:del ") == 1 && x.contains("w:author=\"Zed\""), x.constData());
        QVERIFY2(!x.contains("<w:t xml:space=\"preserve\">ell"), x.constData());
        const QVector<Revision> all = revisionsIn(doc->story());
        QCOMPARE(all.size(), 1);
        QCOMPARE(all[0].kind, Revision::Deletion);
        QCOMPARE(revisionText(doc->story(), all[0]), QStringLiteral("ell"));
        // The deletion can be rejected.
        QCOMPARE(rejectAll(*doc), 1);
        QCOMPARE(finalText(*doc), QStringLiteral("hello"));
        QVERIFY(!documentXml(doc->toDocx()).contains("<w:del"));
    }

    void backspaceAndDeleteStepOverWhatIsDeletedAndJoinTheirDeletions()
    {
        auto doc = open(makeDocx(para(run("abcdef"))));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed"), QString());
        doc->setTrackChanges(true);
        QTextCursor c(doc->story());
        c.setPosition(3);
        deleteBack(*doc, c, false);   // c
        deleteBack(*doc, c, false);   // b
        QCOMPARE(finalText(*doc), QStringLiteral("adef"));
        QCOMPARE(textWithDeletions(*doc), QStringLiteral("abcdef"));
        QCOMPARE(documentXml(doc->toDocx()).count("<w:del "), 1);   // (one deletion of "bc")
        deleteForward(*doc, c, false);   // d
        QCOMPARE(finalText(*doc), QStringLiteral("aef"));
        QCOMPARE(documentXml(doc->toDocx()).count("<w:del "), 1);
        QCOMPARE(revisionText(doc->story(), revisionsIn(doc->story()).value(0)), QStringLiteral("bcd"));
        // A caret beside deleted text goes round it.
        insertText(*doc, c, QStringLiteral("Z"));
        QVERIFY2(finalText(*doc) == QStringLiteral("aZef") || finalText(*doc) == QStringLiteral("aeZf") || finalText(*doc) == QStringLiteral("aef") , qPrintable(finalText(*doc)));
    }

    void whatThePersonTypedWithTrackingIsTakenOutForGoodWhenDeleted()
    {
        auto doc = open(makeDocx(para(run("hello"))));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed"), QString());
        doc->setTrackChanges(true);
        QTextCursor c(doc->story());
        c.setPosition(5);
        insertText(*doc, c, QStringLiteral("abc"));
        deleteBack(*doc, c, false);
        QCOMPARE(finalText(*doc), QStringLiteral("helloab"));
        QCOMPARE(textWithDeletions(*doc), QStringLiteral("helloab"));
        QVERIFY(!documentXml(doc->toDocx()).contains("<w:del "));
        deleteBack(*doc, c, false);
        deleteBack(*doc, c, false);
        QCOMPARE(textWithDeletions(*doc), QStringLiteral("hello"));
        const QByteArray x = documentXml(doc->toDocx());
        QVERIFY2(!x.contains("<w:ins") && !x.contains("<w:del"), x.constData());
        QCOMPARE(revisionCount(doc->story()), 0);
        // Someone else's insertion is deleted by marking it so, inside it.
        auto other = open(makeDocx(para(run("a ") + inserted(1, "theirs", "Bob") + run(" z"))));
        other->setReviewer(QStringLiteral("Zed"), QString());
        other->setTrackChanges(true);
        QTextCursor d(other->story());
        d.setPosition(3);
        d.setPosition(9, QTextCursor::KeepAnchor);
        removeSelection(*other, d);
        QCOMPARE(finalText(*other), QStringLiteral("a  z"));
        QCOMPARE(textWithDeletions(*other), QStringLiteral("a theirs z"));
        const QByteArray y = documentXml(other->toDocx());
        QVERIFY2(y.indexOf("<w:ins ") < y.indexOf("<w:del ") && y.indexOf("<w:del ") < y.indexOf("</w:del>") && y.indexOf("</w:del>") < y.indexOf("</w:ins>"), y.constData());
    }

    void typingOverASelectionDeletesItAndInsertsAfterIt()
    {
        auto doc = open(makeDocx(para(run("hello"))));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed"), QString());
        doc->setTrackChanges(true);
        QTextCursor c(doc->story());
        c.setPosition(1);
        c.setPosition(4, QTextCursor::KeepAnchor);
        insertText(*doc, c, QStringLiteral("XY"));
        QCOMPARE(finalText(*doc), QStringLiteral("hXYo"));
        QCOMPARE(textWithDeletions(*doc), QStringLiteral("hellXYo").left(1) + QStringLiteral("ell") + QStringLiteral("XYo"));
        const QVector<Revision> all = revisionsIn(doc->story());
        QCOMPARE(all.size(), 2);
        QCOMPARE(all[0].kind, Revision::Deletion);
        QCOMPARE(all[1].kind, Revision::Insertion);
        QVERIFY(doc->undo());
        QCOMPARE(finalText(*doc), QStringLiteral("hello"));
        QCOMPARE(revisionCount(doc->story()), 0);
    }

    void enterMakesAnInsertedParagraphMarkAndBackspaceTakesTheReviewersOwnBack()
    {
        auto doc = open(makeDocx(para(run("AAABBB"))));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed"), QString());
        doc->setTrackChanges(true);
        QTextCursor c(doc->story());
        c.setPosition(3);
        insertParagraph(*doc, c);
        QCOMPARE(doc->story()->blockCount(), 2);
        const QByteArray x = documentXml(doc->toDocx());
        QVERIFY2(x.contains("<w:pPr><w:rPr><w:ins w:id=") && x.count("<w:p>") == 2, x.constData());
        QCOMPARE(revisionsIn(doc->story()).value(0).kind, Revision::MarkInserted);
        // Rejecting joins the halves again.
        {
            auto copy = open(doc->toDocx());
            QCOMPARE(rejectAll(*copy), 1);
            QCOMPARE(textWithDeletions(*copy), QStringLiteral("AAABBB"));
        }
        // Backspace at the start of the second takes the reviewer's mark away for good.
        deleteBack(*doc, c, false);
        QCOMPARE(doc->story()->blockCount(), 1);
        QCOMPARE(textWithDeletions(*doc), QStringLiteral("AAABBB"));
        QCOMPARE(revisionCount(doc->story()), 0);
        QVERIFY(!documentXml(doc->toDocx()).contains("<w:ins"));
    }

    void backspaceAtTheStartOfAParagraphMarksTheMarkBeforeItDeletedAndAcceptJoinsThem()
    {
        auto doc = open(makeDocx(para(run("one")) + para(run("two"))));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed"), QString());
        doc->setTrackChanges(true);
        QTextCursor c(doc->story());
        c.setPosition(doc->story()->findBlockByNumber(1).position());
        deleteBack(*doc, c, false);
        const QByteArray x = documentXml(doc->toDocx());
        QVERIFY2(x.contains("<w:pPr><w:rPr><w:del w:id=") && x.count("<w:p>") == 2, x.constData());
        QCOMPARE(revisionsIn(doc->story()).value(0).kind, Revision::MarkDeleted);
        // The lines show them as one paragraph; accepting makes it so.
        QCOMPARE(acceptAll(*doc), 1);
        QCOMPARE(textWithDeletions(*doc), QStringLiteral("onetwo"));
    }

    void formattingWithTrackingRecordsTheOldLookAndRejectingBringsItBack()
    {
        auto doc = open(makeDocx(para(run("plain words"), "<w:jc w:val=\"left\"/>")));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed"), QString());
        doc->setTrackChanges(true);
        QTextCursor c(doc->story());
        c.setPosition(0);
        c.setPosition(5, QTextCursor::KeepAnchor);
        toggleBold(*doc, c);
        setAlignment(*doc, c, Qt::AlignHCenter);
        QByteArray x = documentXml(doc->toDocx());
        QVERIFY2(x.contains("<w:rPrChange w:id=") && x.contains("<w:b/>") && x.contains("<w:pPrChange w:id=") && x.contains("w:val=\"center\""), x.constData());
        const QVector<Revision> all = revisionsIn(doc->story());
        QCOMPARE(all.size(), 2);
        QVERIFY(all[0].kind == Revision::ParagraphFormat || all[1].kind == Revision::ParagraphFormat);
        QVERIFY(all[0].kind == Revision::Format || all[1].kind == Revision::Format);
        // The file opens again with the changes, and rejecting them gives the old look back.
        auto again = open(doc->toDocx());
        QVERIFY(again);
        QCOMPARE(revisionCount(again->story()), 2);
        QCOMPARE(rejectAll(*again), 2);
        QTextCursor d(again->story());
        d.setPosition(3);
        QVERIFY(d.charFormat().fontWeight() < QFont::DemiBold);
        QCOMPARE(again->story()->begin().blockFormat().alignment(), Qt::AlignLeft);
        x = documentXml(again->toDocx());
        QVERIFY2(!x.contains("Change") && !x.contains("<w:b/>"), x.constData());
        // Text the reviewer inserted is formatted without a record.
        auto fresh = open(makeDocx(para(run("a"))));
        fresh->setReviewer(QStringLiteral("Zed"), QString());
        fresh->setTrackChanges(true);
        QTextCursor e(fresh->story());
        e.setPosition(1);
        insertText(*fresh, e, QStringLiteral("new"));
        e.setPosition(1);
        e.setPosition(4, QTextCursor::KeepAnchor);
        toggleItalic(*fresh, e);
        QVERIFY2(!documentXml(fresh->toDocx()).contains("rPrChange"), documentXml(fresh->toDocx()).constData());
    }

    void textPastedWithTrackingIsAnInsertionAndMovedTextIsADeletionAndAnInsertion()
    {
        auto doc = open(makeDocx(para(run("alpha beta gamma")) + para(run("second"))));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed"), QString());
        doc->setTrackChanges(true);
        QTextCursor c(doc->story());
        c.setPosition(0);
        pasteText(*doc, c, QStringLiteral("one\ntwo"));
        QCOMPARE(finalText(*doc), QStringLiteral("one\ntwoalpha beta gamma\nsecond"));
        QVector<Revision> all = revisionsIn(doc->story());
        int inserted = 0, marks = 0;
        for (const Revision &r : all) {
            inserted += r.kind == Revision::Insertion;
            marks += r.kind == Revision::MarkInserted;
        }
        QVERIFY2(inserted >= 1 && marks == 1, qPrintable(QStringLiteral("%1 insertions, %2 marks").arg(inserted).arg(marks)));
        // Rejecting everything gives the document back.
        QCOMPARE(rejectAll(*doc), int(all.size()));
        QCOMPARE(textWithDeletions(*doc), QStringLiteral("alpha beta gamma\nsecond"));
        // Moving words by drag and drop: the old place is a deletion, and the new one an insertion.
        auto fresh = open(makeDocx(para(run("alpha beta gamma"))));
        fresh->setReviewer(QStringLiteral("Zed"), QString());
        fresh->setTrackChanges(true);
        QTextCursor s(fresh->story());
        s.setPosition(0);
        s.setPosition(6, QTextCursor::KeepAnchor);
        QVERIFY(moveSelectedText(*fresh, s, 16, false));
        QCOMPARE(finalText(*fresh), QStringLiteral("beta gammaalpha "));
        const QVector<Revision> moved = revisionsIn(fresh->story());
        QCOMPARE(moved.size(), 2);
        QCOMPARE(rejectAll(*fresh), 2);
        QCOMPARE(textWithDeletions(*fresh), QStringLiteral("alpha beta gamma"));
    }

    void turningTrackingOffAndOnIsASettingOfTheDocument()
    {
        auto doc = open(makeDocx(para(run("x")), "<w:trackRevisions/>"));
        QVERIFY(doc);
        QVERIFY(doc->trackChanges());
        QVERIFY2(settingsXml(doc->toDocx()).contains("<w:trackRevisions/>"), "kept as it was");
        doc->setTrackChanges(false);
        QVERIFY2(!settingsXml(doc->toDocx()).contains("trackRevisions"), settingsXml(doc->toDocx()).constData());
        QTextCursor c(doc->story());
        c.setPosition(1);
        insertText(*doc, c, QStringLiteral("y"));
        QCOMPARE(revisionCount(doc->story()), 0);   // (typed without tracking: no change)
        auto none = open(makeDocx(para(run("x"))));
        QVERIFY(!none->trackChanges());
        none->setTrackChanges(true);
        QVERIFY2(settingsXml(none->toDocx()).contains("<w:trackRevisions/>"), "a document with no settings gets them");
    }

    void everyTrackedEditSavesAsValidMarks()
    {
        auto doc = open(makeDocx(para(run("one two three")) + para(run("four five"))));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed"), QString());
        doc->setTrackChanges(true);
        QTextCursor c(doc->story());
        c.setPosition(4);
        c.setPosition(7, QTextCursor::KeepAnchor);
        insertText(*doc, c, QStringLiteral("2"));
        c.setPosition(doc->story()->findBlockByNumber(1).position() + 2);
        insertParagraph(*doc, c);
        insertText(*doc, c, QStringLiteral("zz"));
        c.setPosition(0);
        c.setPosition(doc->story()->findBlockByNumber(0).position() + 2, QTextCursor::KeepAnchor);
        toggleBold(*doc, c);
        const QByteArray x = documentXml(doc->toDocx());
        // Every deletion holds w:delText and no w:t; every insertion holds w:t and no w:delText; ids are unique; the file opens again with the same changes.
        const QString s = QString::fromUtf8(x);
        static const QRegularExpression del(QStringLiteral("<w:del [^>]*>(.*?)</w:del>")), ins(QStringLiteral("<w:ins [^>]*>(.*?)</w:ins>")), ids(QStringLiteral("<w:(?:ins|del|rPrChange|pPrChange) w:id=\"(\\d+)\""));
        for (auto it = del.globalMatch(s); it.hasNext();) {
            const QString inner = it.next().captured(1);
            QVERIFY2(!inner.contains(QLatin1String("<w:t ")) && !inner.contains(QLatin1String("<w:t>")) && inner.contains(QLatin1String("delText")), qPrintable(inner));
        }
        for (auto it = ins.globalMatch(s); it.hasNext();) QVERIFY2(!it.next().captured(1).contains(QLatin1String("delText")), qPrintable(s));
        QSet<QString> seen;
        for (auto it = ids.globalMatch(s); it.hasNext();) {
            const QString id = it.next().captured(1);
            QVERIFY2(!seen.contains(id), qPrintable(QStringLiteral("id %1 twice: %2").arg(id, s)));
            seen.insert(id);
        }
        auto again = open(doc->toDocx());
        QVERIFY(again);
        QCOMPARE(revisionCount(again->story()), revisionCount(doc->story()));
        QCOMPARE(textWithDeletions(*again), textWithDeletions(*doc));
        QCOMPARE(documentXml(again->toDocx()), x);
    }

    // ---------------------------------------------------------------- Display for Review
    void changesAreShownAsTheViewSaysAndTheViewNeverChangesTheFile()
    {
        auto doc = open(makeDocx(para(run("one ") + inserted(1, "two ") + deleted(2, "three ", "Bob") + run("four"))));
        QVERIFY(doc);
        const QByteArray saved = doc->toDocx();
        // The document as it stands (No Markup, Simple Markup): the deleted words take no room.
        QCOMPARE(doc->revisionView(), 0);
        QCOMPARE(lineTexts(*doc), QStringList{QStringLiteral("one two four")});
        // All Markup: the deletion takes its place.
        doc->setRevisionView(tp::kRevisionShowDeleted | tp::kRevisionMark);
        QCOMPARE(lineTexts(*doc), QStringList{QStringLiteral("one two three four")});
        // Original: the insertion is left out and the deletion is there, unmarked.
        doc->setRevisionView(tp::kRevisionShowDeleted | tp::kRevisionHideInserted);
        QCOMPARE(lineTexts(*doc), QStringList{QStringLiteral("one three four")});
        // Back: nothing of the document changed, not the file, not the history.
        doc->setRevisionView(0);
        QCOMPARE(documentXml(doc->toDocx()), documentXml(saved));
        QVERIFY(!doc->canUndo());
        QCOMPARE(lineTexts(*doc), QStringList{QStringLiteral("one two four")});
        QCOMPARE(revisionCount(doc->story()), 2);
    }

    void markedChangesAreDrawnInTheirAuthorsColorsUnderlinedOrStruckThrough()
    {
        auto doc = open(makeDocx(para(run("one ") + inserted(1, "two ") + deleted(2, "three ", "Bob"))));
        QVERIFY(doc);
        doc->setRevisionView(tp::kRevisionShowDeleted | tp::kRevisionMark);
        QTextBlock b = doc->story()->begin();
        QTextCharFormat plain, ins, del;
        for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it) {
            const QTextCharFormat cf = it.fragment().charFormat();
            if (cf.hasProperty(prop::Atom)) continue;
            const QString t = it.fragment().text();
            if (t == QLatin1String("one ")) plain = cf;
            else if (t == QLatin1String("two ")) ins = cf;
            else if (t == QLatin1String("three ")) del = cf;
        }
        const LayoutEnv &env = doc->flow().env;
        const QTextCharFormat p = resolveCharFormat(plain, env), i = resolveCharFormat(ins, env), d = resolveCharFormat(del, env);
        QVERIFY(!p.fontStrikeOut() && p.underlineStyle() == QTextCharFormat::NoUnderline);
        QVERIFY(i.underlineStyle() != QTextCharFormat::NoUnderline && !i.fontStrikeOut());
        QVERIFY(d.fontStrikeOut());
        // (Each person has a color of their own, the same one every time.)
        QVERIFY(i.foreground().color() != d.foreground().color());
        QCOMPARE(i.foreground().color(), tp::revisionColor(doc->reviewerIndex(QStringLiteral("Ann"))));
        QCOMPARE(d.foreground().color(), tp::revisionColor(doc->reviewerIndex(QStringLiteral("Bob"))));
        // Not marked: as the text is.
        doc->setRevisionView(tp::kRevisionShowDeleted);
        const QTextCharFormat unmarked = resolveCharFormat(del, doc->flow().env);
        QVERIFY(!unmarked.fontStrikeOut());
    }

    void eachAuthorHasAColorOfTheirOwnThatTheyKeepUnlessOneColorIsChosen()
    {
        MarkupGuard guard;
        auto doc = open(makeDocx(para(inserted(1, "aa", "Ann") + run(" ") + inserted(2, "bb", "Bob") + run(" ") + inserted(3, "cc", "Ann"))));
        QVERIFY(doc);
        doc->setRevisionView(tp::kRevisionShowDeleted | tp::kRevisionMark);
        QCOMPARE(shownFormat(*doc, QStringLiteral("aa")).foreground().color(), shownFormat(*doc, QStringLiteral("cc")).foreground().color());
        QVERIFY(shownFormat(*doc, QStringLiteral("aa")).foreground().color() != shownFormat(*doc, QStringLiteral("bb")).foreground().color());
        // (The palette has eight colors, none twice; the person who comes first has the first.)
        QSet<QRgb> palette;
        for (int i = 0; i < 8; ++i) palette.insert(tp::revisionMarkColor(1, i).rgb());
        QCOMPARE(palette.size(), 8);
        QCOMPARE(tp::revisionMarkColor(1, doc->reviewerIndex(QStringLiteral("Ann"))), tp::revisionColor(0));
        // One color for everyone, chosen.
        tp::revisionMarkup().insertionColor = QColor(0, 0, 255);
        QCOMPARE(shownFormat(*doc, QStringLiteral("aa")).foreground().color(), QColor(0, 0, 255));
        QCOMPARE(shownFormat(*doc, QStringLiteral("bb")).foreground().color(), QColor(0, 0, 255));
        QCOMPARE(tp::revisionMarkColor(1, 5), QColor(0, 0, 255));
    }

    void theChosenLooksOfInsertionsAndDeletionsAreApplied()
    {
        MarkupGuard guard;
        auto doc = open(makeDocx(para(run("one ") + inserted(1, "two ") + deleted(2, "three ", "Bob"))));
        QVERIFY(doc);
        doc->setRevisionView(tp::kRevisionShowDeleted | tp::kRevisionMark);
        tp::RevisionMarkup &m = tp::revisionMarkup();
        const QColor ann = tp::revisionColor(doc->reviewerIndex(QStringLiteral("Ann"))), bob = tp::revisionColor(doc->reviewerIndex(QStringLiteral("Bob")));
        auto ins = [&](int style) {
            m.insertion = style;
            return shownFormat(*doc, QStringLiteral("two "));
        };
        auto del = [&](int style) {
            m.deletion = style;
            return shownFormat(*doc, QStringLiteral("three "));
        };
        QTextCharFormat f = ins(tp::RevisionMarkup::InsUnderline);
        QVERIFY(f.underlineStyle() != QTextCharFormat::NoUnderline && !(f.intProperty(tp::UnderlineKind) & 1));
        f = ins(tp::RevisionMarkup::InsDoubleUnderline);
        QVERIFY(f.underlineStyle() != QTextCharFormat::NoUnderline && (f.intProperty(tp::UnderlineKind) & 1));
        f = ins(tp::RevisionMarkup::InsStrike);
        QVERIFY(f.fontStrikeOut() && f.underlineStyle() == QTextCharFormat::NoUnderline);
        f = ins(tp::RevisionMarkup::InsBold);
        QVERIFY(f.fontWeight() >= QFont::Bold && f.underlineStyle() == QTextCharFormat::NoUnderline);
        f = ins(tp::RevisionMarkup::InsItalic);
        QVERIFY(f.fontItalic() && f.underlineStyle() == QTextCharFormat::NoUnderline);
        f = ins(tp::RevisionMarkup::InsColorOnly);
        QVERIFY(f.underlineStyle() == QTextCharFormat::NoUnderline && !f.fontItalic() && !f.fontStrikeOut());
        QCOMPARE(f.foreground().color(), ann);
        f = ins(tp::RevisionMarkup::InsNone);
        QVERIFY(f.underlineStyle() == QTextCharFormat::NoUnderline && !f.fontStrikeOut() && f.foreground().color() != ann);
        f = del(tp::RevisionMarkup::DelStrike);
        QVERIFY(f.fontStrikeOut() && !f.boolProperty(tp::DoubleStrike));
        f = del(tp::RevisionMarkup::DelDoubleStrike);
        QVERIFY(f.fontStrikeOut() && f.boolProperty(tp::DoubleStrike));
        f = del(tp::RevisionMarkup::DelColorOnly);
        QVERIFY(!f.fontStrikeOut());
        QCOMPARE(f.foreground().color(), bob);
        // The colors of each kind: the author's, or the one chosen.
        m.deletion = tp::RevisionMarkup::DelStrike;
        m.insertion = tp::RevisionMarkup::InsUnderline;
        m.deletionColor = QColor(0, 0, 255);
        QCOMPARE(shownFormat(*doc, QStringLiteral("three ")).foreground().color(), QColor(0, 0, 255));
        QCOMPARE(shownFormat(*doc, QStringLiteral("two ")).foreground().color(), ann);
    }

    void aChangeBarStandsBesideEachLineThatHoldsAChangeAndNoOther()
    {
        MarkupGuard guard;
        tp::revisionMarkup().barColor = QColor(0, 0, 255);
        auto bars = [&](const QByteArray &body, int placing) {
            tp::revisionMarkup().bars = placing;
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(900, 700);
            w.show();
            w.setDocument(open(makeDocx(body)), QString());
            w.act(QStringLiteral("review.view.simple"))->trigger();
            return blueBars(w.view()->pageImage(0, 600));
        };
        const QByteArray one = para(run("first line")) + para(inserted(1, "second line")) + para(run("third line"));
        const QByteArray all = para(inserted(1, "first line")) + para(inserted(2, "second line")) + para(inserted(3, "third line"));
        const BarRows mid = bars(one, tp::RevisionMarkup::BarsLeft), every = bars(all, tp::RevisionMarkup::BarsLeft);
        QVERIFY(mid.rows > 0);
        QVERIFY2(every.rows >= mid.rows * 5 / 2, qPrintable(QStringLiteral("%1 rows for one changed line, %2 for three").arg(mid.rows).arg(every.rows)));
        QVERIFY(mid.meanX < 300);
        QVERIFY(bars(one, tp::RevisionMarkup::BarsRight).meanX > 300);
        QVERIFY(bars(one, tp::RevisionMarkup::BarsOutside).meanX > 300);   // (page one is a right-hand page: its outside is at the right)
        QCOMPARE(bars(one, tp::RevisionMarkup::BarsNone).rows, 0);
    }

    void aMovedPairIsReadDrawnAsAMoveSavedAsAMoveAndAcceptedAsOne()
    {
        MarkupGuard guard;
        const QByteArray body = para(run("keep ") + moveFromOf("move9", 1, "moved")) + para(moveToOf("move9", 3, "moved") + run(" tail"));
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        QVector<Revision::Kind> kinds;
        for (const Revision &r : revisionsIn(doc->story())) kinds << r.kind;
        QCOMPARE(kinds, (QVector<Revision::Kind>{Revision::MovedFrom, Revision::MovedTo}));
        doc->setRevisionView(tp::kRevisionShowDeleted | tp::kRevisionMark);
        const QColor green(0x1A, 0x7F, 0x37);
        QTextCharFormat from, to;
        for (QTextBlock b = doc->story()->begin(); b.isValid(); b = b.next())
            for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it)
                if (it.fragment().text() == QLatin1String("moved")) (it.fragment().charFormat().intProperty(tp::Revision) == 3 ? from : to) = resolveCharFormat(it.fragment().charFormat(), doc->flow().env);
        QVERIFY(from.fontStrikeOut() && from.boolProperty(tp::DoubleStrike));
        QCOMPARE(from.foreground().color(), green);
        QVERIFY(to.underlineStyle() != QTextCharFormat::NoUnderline && (to.intProperty(tp::UnderlineKind) & 1));
        QCOMPARE(to.foreground().color(), green);
        // Saved as a move, with its ranges and the name that pairs them.
        const QByteArray saved = documentXml(doc->toDocx());
        QVERIFY2(saved.contains("<w:moveFrom ") && saved.contains("<w:moveTo ") && saved.contains("<w:moveFromRangeStart") && saved.contains("<w:moveToRangeEnd") && saved.contains("w:name=\"move9\""), saved.constData());
        auto again = open(doc->toDocx());
        QVERIFY(again);
        QCOMPARE(revisionCount(again->story()), 2);
        // Accepting one half takes both.
        QVector<Revision> which;
        for (const Revision &r : revisionsIn(doc->story()))
            if (r.kind == Revision::MovedTo) which << r;
        QCOMPARE(resolveRevisions(*doc, doc->story(), which, true), 2);
        QCOMPARE(revisionCount(doc->story()), 0);
        // Track moves off: a deletion and an insertion, in the looks and colors of those.
        tp::revisionMarkup().trackMoves = false;
        const QTextCharFormat d = shownFormat(*again, QStringLiteral("moved"));
        again->setRevisionView(tp::kRevisionShowDeleted | tp::kRevisionMark);
        for (QTextBlock b = again->story()->begin(); b.isValid(); b = b.next())
            for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it)
                if (it.fragment().text() == QLatin1String("moved")) (it.fragment().charFormat().intProperty(tp::Revision) == 3 ? from : to) = resolveCharFormat(it.fragment().charFormat(), again->flow().env);
        Q_UNUSED(d);
        QVERIFY(from.fontStrikeOut() && !from.boolProperty(tp::DoubleStrike));
        QVERIFY(to.underlineStyle() != QTextCharFormat::NoUnderline && !(to.intProperty(tp::UnderlineKind) & 1));
        QVERIFY(from.foreground().color() != green && to.foreground().color() != green);
        QCOMPARE(from.foreground().color(), tp::revisionColor(again->reviewerIndex(QStringLiteral("Ann"))));
    }

    void aChangeOfFormattingIsMarkedAsChosen()
    {
        MarkupGuard guard;
        auto doc = open(makeDocx(para(run("plain ") + "<w:r><w:rPr><w:i/><w:rPrChange" + rev(1) + "><w:rPr/></w:rPrChange></w:rPr><w:t>styled</w:t></w:r>")));
        QVERIFY(doc);
        QCOMPARE(revisionCount(doc->story()), 1);
        tp::RevisionMarkup &m = tp::revisionMarkup();
        const QColor ann = tp::revisionColor(doc->reviewerIndex(QStringLiteral("Ann")));
        auto look = [&](int view) {
            doc->setRevisionView(view);
            return shownFormat(*doc, QStringLiteral("styled"));
        };
        const int marked = tp::kRevisionShowDeleted | tp::kRevisionMark | tp::kRevisionMarkFormat;
        QVERIFY(look(marked).fontWeight() >= QFont::Bold);
        QVERIFY(look(tp::kRevisionShowDeleted | tp::kRevisionMark).fontWeight() < QFont::DemiBold);   // (formatting not shown)
        QVERIFY(shownFormat(*doc, QStringLiteral("plain ")).fontWeight() < QFont::DemiBold);
        m.formatting = tp::RevisionMarkup::FmtColorOnly;
        QVERIFY(look(marked).fontWeight() < QFont::DemiBold);
        QCOMPARE(look(marked).foreground().color(), ann);
        m.formatting = tp::RevisionMarkup::FmtNone;
        QVERIFY(look(marked).fontWeight() < QFont::DemiBold && look(marked).foreground().color() != ann);
        m.formatting = tp::RevisionMarkup::FmtBold;
        m.trackFormatting = false;
        QVERIFY(look(marked).fontWeight() < QFont::DemiBold);
    }

    void theChoicesAreKeptAndEveryOpenWindowRedrawsWhenTheyChange()
    {
        MarkupGuard guard;
        const QByteArray body = para(run("one ") + inserted(1, "two ") + deleted(2, "three ", "Bob") + run("four"));
        WriteWindow a, b;
        for (WriteWindow *w : {&a, &b}) {
            w->setNotifier([](const QString &, const QString &) {});
            w->show();
            w->setDocument(open(makeDocx(body)), QString());
        }
        QCOMPARE(lineTexts(*a.document()), QStringList{QStringLiteral("one two three four")});
        tp::RevisionMarkup m = tp::revisionMarkup();
        m.deletion = tp::RevisionMarkup::DelHidden;
        WriteWindow::applyRevisionMarkup(m);
        // (Hidden and caret deletions leave the words out of the lines; the other looks keep them.)
        QCOMPARE(lineTexts(*a.document()), QStringList{QStringLiteral("one two four")});
        QCOMPARE(lineTexts(*b.document()), QStringList{QStringLiteral("one two four")});
        m.deletion = tp::RevisionMarkup::DelCaret;
        WriteWindow::applyRevisionMarkup(m);
        QCOMPARE(lineTexts(*b.document()), QStringList{QStringLiteral("one two four")});
        m.deletion = tp::RevisionMarkup::DelDoubleStrike;
        m.trackFormatting = false;
        WriteWindow::applyRevisionMarkup(m);
        QCOMPARE(lineTexts(*b.document()), QStringList{QStringLiteral("one two three four")});
        QVERIFY(!(a.document()->revisionView() & tp::kRevisionMarkFormat));
        // Kept in the settings, and read back.
        tp::revisionMarkup() = tp::RevisionMarkup();
        WriteWindow::loadRevisionMarkup();
        QCOMPARE(tp::revisionMarkup().deletion, int(tp::RevisionMarkup::DelDoubleStrike));
        QVERIFY(!tp::revisionMarkup().trackFormatting);
    }

    void theTrackingOptionsDialogChoosesTheLooksAndTheyTakeEffect()
    {
        MarkupGuard guard;
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("one ") + inserted(1, "two ") + deleted(2, "three ", "Bob") + run("four")))), QString());
        withDialog([&] { w.act(QStringLiteral("review.trackOptions"))->trigger(); }, QStringLiteral("trackOptionsDialog"), [](QDialog *d) {
            auto *deletion = d->findChild<QComboBox *>(QStringLiteral("deletionLook"));
            QVERIFY(deletion && d->findChild<QComboBox *>(QStringLiteral("insertionLook")) && d->findChild<QComboBox *>(QStringLiteral("barsLook")));
            QVERIFY(d->findChild<QCheckBox *>(QStringLiteral("trackMoves")) && d->findChild<QCheckBox *>(QStringLiteral("trackFormatting")));
            deletion->setCurrentIndex(deletion->findData(int(tp::RevisionMarkup::DelHidden)));
        });
        QCOMPARE(tp::revisionMarkup().deletion, int(tp::RevisionMarkup::DelHidden));
        QCOMPARE(lineTexts(*w.document()), QStringList{QStringLiteral("one two four")});
    }

    void aParagraphWhollyDeletedIsAParagraphOfItsOwnWhereDeletionsAreShown()
    {
        const QByteArray body = para(run("keep")) + para(deleted(1, "gone"), "<w:rPr><w:del" + rev(2) + "/></w:rPr>") + para(run("tail"));
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        QCOMPARE(lineTexts(*doc), (QStringList{QStringLiteral("keep"), QStringLiteral("tail")}));
        doc->setRevisionView(tp::kRevisionShowDeleted | tp::kRevisionMark);
        QCOMPARE(lineTexts(*doc), (QStringList{QStringLiteral("keep"), QStringLiteral("gone"), QStringLiteral("tail")}));
        QCOMPARE(doc->pager().lines(0).size(), 3);
        doc->setRevisionView(0);
        QCOMPARE(doc->pager().lines(0).size(), 2);
    }

    void textTypedByTheReviewerShowsInThatColorAndTextTypedBesideChangesDoesNotInheritThem()
    {
        auto doc = open(makeDocx(para(run("a ") + inserted(1, "theirs", "Bob") + run(" z"))));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed"), QString());
        doc->setRevisionView(tp::kRevisionShowDeleted | tp::kRevisionMark);
        // Typed inside someone's insertion with tracking off: part of it, in its color.
        QTextCursor c(doc->story());
        c.setPosition(5);
        insertText(*doc, c, QStringLiteral("X"));
        QTextCursor look(doc->story());
        look.setPosition(6);
        QCOMPARE(look.charFormat().intProperty(tp::Revision), 1);
        QCOMPARE(look.charFormat().intProperty(tp::RevisionAuthor), doc->reviewerIndex(QStringLiteral("Bob")));
        // Typed after it: no mark.
        c.setPosition(doc->story()->characterCount() - 1);
        insertText(*doc, c, QStringLiteral("Y"));
        QTextCursor end(doc->story());
        end.setPosition(doc->story()->characterCount() - 1);
        QCOMPARE(end.charFormat().intProperty(tp::Revision), 0);
        // Typed with tracking on: in the reviewer's color.
        doc->setTrackChanges(true);
        c.setPosition(1);
        insertText(*doc, c, QStringLiteral("Q"));
        QTextCursor mine(doc->story());
        mine.setPosition(c.position());
        QCOMPARE(mine.charFormat().intProperty(tp::Revision), 1);
        QCOMPARE(mine.charFormat().intProperty(tp::RevisionAuthor), doc->reviewerIndex(QStringLiteral("Zed")));
    }

    // ---------------------------------------------------------------- comments
    void aFilesCommentsAreListedWithTheirRepliesAndResolvedState()
    {
        const QByteArray cmXml = commentElement(1, "Ann", "First", "0000000A") + commentElement(2, "Bob", "A reply", "0000000B", "2020-02-03T10:00:00Z") + commentElement(3, "Ann", "Third", "0000000C");
        const QByteArray ext = "<w15:commentEx w15:paraId=\"0000000A\" w15:done=\"1\"/><w15:commentEx w15:paraId=\"0000000B\" w15:paraIdParent=\"0000000A\" w15:done=\"1\"/><w15:commentEx w15:paraId=\"0000000C\" w15:done=\"0\"/>";
        auto doc = open(makeDocxWithComments(para(run("see ") + commented(1, "these words") + commented(2, "these words") + run(" and ") + commented(3, "that")), cmXml, ext));
        QVERIFY(doc);
        const QVector<Comment> all = comments(*doc);
        QCOMPARE(all.size(), 3);
        QCOMPARE(all[0].id, 1);
        QCOMPARE(all[0].author, QStringLiteral("Ann"));
        QCOMPARE(all[0].initials, QStringLiteral("AB"));
        QCOMPARE(all[0].text, QStringLiteral("First"));
        QCOMPARE(all[0].date, QDateTime(QDate(2020, 2, 2), QTime(10, 0), QTimeZone::UTC));
        QVERIFY(all[0].done);
        QCOMPARE(all[0].parent, -1);
        QCOMPARE(all[1].parent, 1);
        QVERIFY(all[1].done);
        QCOMPARE(all[2].parent, -1);
        QVERIFY(!all[2].done);
        QVERIFY(all[0].to > all[0].from);
        QCOMPARE(doc->story()->toPlainText().mid(all[0].from + 1, 1), QStringLiteral("t"));
        QCOMPARE(repliesTo(*doc, 1).size(), 1);
        QCOMPARE(commentAt(*doc, all[2].from + 2)->id, 3);
        QCOMPARE(nextComment(*doc, all[0].from)->id, 3);   // (the reply is not another comment to step to)
        QCOMPARE(previousComment(*doc, all[2].from)->id, 1);
        // Saved without a change, the parts are the file's own bytes.
        const QByteArray saved = doc->toDocx();
        QCOMPARE(partOf(saved, "/word/comments.xml"), partOf(makeDocxWithComments(QByteArray(), cmXml, ext), "/word/comments.xml"));
        QCOMPARE(partOf(saved, "/word/commentsExtended.xml"), partOf(makeDocxWithComments(QByteArray(), cmXml, ext), "/word/commentsExtended.xml"));
    }

    void aCommentIsAddedToTheSelectionAndUndoTakesItBack()
    {
        auto doc = open(makeDocx(para(run("some words here"))));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed Ypsilon"), QString());
        const QByteArray original = documentXml(doc->toDocx());
        QTextCursor c(doc->story());
        c.setPosition(5);
        c.setPosition(10, QTextCursor::KeepAnchor);
        const int id = addComment(*doc, c, QStringLiteral("Why \"these\"?\nSecond line & more"));
        QVERIFY(id > 0);
        const QVector<Comment> all = comments(*doc);
        QCOMPARE(all.size(), 1);
        QCOMPARE(all[0].id, id);
        QCOMPARE(all[0].author, QStringLiteral("Zed Ypsilon"));
        QCOMPARE(all[0].initials, QStringLiteral("ZY"));
        QCOMPARE(all[0].text, QStringLiteral("Why \"these\"?\nSecond line & more"));
        QVERIFY(all[0].to > all[0].from);
        const QByteArray saved = doc->toDocx();
        const QByteArray x = documentXml(saved);
        QVERIFY2(x.indexOf("commentRangeStart") < x.indexOf("words") && x.indexOf("words") < x.indexOf("commentRangeEnd") && x.indexOf("commentRangeEnd") < x.indexOf("commentReference"), x.constData());
        const QByteArray commentsPart = partOf(saved, "/word/comments.xml");
        QVERIFY2(commentsPart.contains("w:author=\"Zed Ypsilon\"") && commentsPart.contains("w:initials=\"ZY\"") && commentsPart.contains("Why \"these\"?") && commentsPart.contains("Second line &amp; more") &&
                     commentsPart.contains("<w:annotationRef/>") && commentsPart.contains("w14:paraId="),
                 commentsPart.constData());
        // It opens again as the same comment.
        auto again = open(saved);
        QVERIFY(again);
        QCOMPARE(comments_text(*again), QStringLiteral("Why \"these\"?\nSecond line & more"));
        // Undo takes the marks and the comment out in one step; nothing of it is in the file then.
        QVERIFY(doc->undo());
        QVERIFY(comments(*doc).isEmpty());
        QVERIFY(!doc->canUndo());
        QCOMPARE(documentXml(doc->toDocx()), original);
        QVERIFY2(!partOf(doc->toDocx(), "/word/comments.xml").contains("w:comment "), "an undone comment is not written");
        QVERIFY(doc->redo());
        QCOMPARE(comments(*doc).size(), 1);
    }

    void aReplyIsInTheRangeOfItsCommentAndResolvingAndReopeningChangeTheThread()
    {
        const QByteArray cm = commentElement(1, "Ann", "Question", "0000000A");
        auto doc = open(makeDocxWithComments(para(run("a ") + commented(1, "range") + run(" b")), cm, "<w15:commentEx w15:paraId=\"0000000A\" w15:done=\"0\"/>",
                                             "<w16cid:commentId w16cid:paraId=\"0000000A\" w16cid:durableId=\"11111111\"/>",
                                             "<w15:person w15:author=\"Ann\"><w15:presenceInfo w15:providerId=\"None\" w15:userId=\"Ann\"/></w15:person>"));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Bob"), QStringLiteral("B"));
        const int reply = replyToComment(*doc, 1, QStringLiteral("Answer"));
        QVERIFY(reply > 0);
        QVector<Comment> all = comments(*doc);
        QCOMPARE(all.size(), 2);
        QCOMPARE(all[1].id, reply);
        QCOMPARE(all[1].parent, 1);
        QCOMPARE(all[1].from, all[0].from + 1);
        QVERIFY(setCommentDone(*doc, 1, true));
        all = comments(*doc);
        QVERIFY(all[0].done && all[1].done);
        QByteArray saved = doc->toDocx();
        QByteArray ext = partOf(saved, "/word/commentsExtended.xml");
        QVERIFY2(ext.count("w15:done=\"1\"") == 2 && ext.contains("w15:paraIdParent=\"0000000A\"") && ext.contains("w15:paraId=\"0000000A\""), ext.constData());
        const QByteArray commentsPart = partOf(saved, "/word/comments.xml");
        QVERIFY2(commentsPart.contains("Answer") && commentsPart.contains("Question") && commentsPart.contains("w:author=\"Bob\"") && commentsPart.indexOf("Question") < commentsPart.indexOf("Answer"), commentsPart.constData());
        QVERIFY2(commentsPart.contains(commentElement(1, "Ann", "Question", "0000000A")), "the file's own comment stays as it was written");
        const QByteArray ids = partOf(saved, "/word/commentsIds.xml");
        QVERIFY2(ids.contains("w16cid:durableId=\"11111111\"") && ids.count("w16cid:commentId ") == 2, ids.constData());
        QVERIFY2(partOf(saved, "/word/people.xml").contains("w15:author=\"Bob\"") && partOf(saved, "/word/people.xml").contains("w15:author=\"Ann\""), partOf(saved, "/word/people.xml").constData());
        // Reopening it, and the whole thing coming back from the file.
        QVERIFY(setCommentDone(*doc, 1, false));
        QVERIFY(!comments_done(*doc, 1));
        auto again = open(saved);
        QVERIFY(again);
        const QVector<Comment> back = comments(*again);
        QCOMPARE(back.size(), 2);
        QCOMPARE(back[1].parent, 1);
        QVERIFY(back[0].done && back[1].done);
        QVERIFY(setCommentDone(*again, 1, false));
        ext = partOf(again->toDocx(), "/word/commentsExtended.xml");
        QVERIFY2(ext.count("w15:done=\"0\"") == 2 && ext.count("w15:done=\"1\"") == 0, ext.constData());
    }

    void aCommentAndItsRepliesAreDeletedTogetherAndItsPartsGoWithIt()
    {
        const QByteArray cms = commentElement(1, "Ann", "One", "0000000A") + commentElement(2, "Bob", "Reply", "0000000B") + commentElement(3, "Cy", "Other", "0000000C");
        const QByteArray ext = "<w15:commentEx w15:paraId=\"0000000A\" w15:done=\"0\"/><w15:commentEx w15:paraId=\"0000000B\" w15:paraIdParent=\"0000000A\" w15:done=\"0\"/><w15:commentEx w15:paraId=\"0000000C\" w15:done=\"0\"/>";
        auto doc = open(makeDocxWithComments(para(commented(1, "x") + commented(2, "x") + commented(3, "y")), cms, ext));
        QVERIFY(doc);
        QCOMPARE(deleteComment(*doc, 1), 2);
        QCOMPARE(comments(*doc).size(), 1);
        QCOMPARE(comments(*doc)[0].id, 3);
        const QByteArray saved = doc->toDocx();
        QVERIFY2(!documentXml(saved).contains("w:id=\"1\"") && !documentXml(saved).contains("w:id=\"2\""), documentXml(saved).constData());
        const QByteArray parts = partOf(saved, "/word/comments.xml");
        QVERIFY2(!parts.contains("One") && !parts.contains("Reply") && parts.contains("Other"), parts.constData());
        const QByteArray e = partOf(saved, "/word/commentsExtended.xml");
        QVERIFY2(e.count("w15:commentEx ") == 1 && e.contains("0000000C"), e.constData());
        // One step.
        QVERIFY(doc->undo());
        QCOMPARE(comments(*doc).size(), 3);
        QVERIFY(!doc->canUndo());
        QCOMPARE(deleteAllComments(*doc), 3);
        QVERIFY(comments(*doc).isEmpty());
        QVERIFY(!documentXml(doc->toDocx()).contains("comment"));
    }

    void commentsWithMissingRangesOrLoopsOfRepliesAreKeptAndBounded()
    {
        // A reference with no range, a range with no reference, a reference to a comment the file lacks, and two comments that reply to each other.
        const QByteArray cms = commentElement(1, "Ann", "Lonely", "0000000A") + commentElement(2, "Ann", "Loop one", "0000000B") + commentElement(3, "Ann", "Loop two", "0000000C");
        const QByteArray ext = "<w15:commentEx w15:paraId=\"0000000B\" w15:paraIdParent=\"0000000C\" w15:done=\"0\"/><w15:commentEx w15:paraId=\"0000000C\" w15:paraIdParent=\"0000000B\" w15:done=\"0\"/>"
                               "<w15:commentEx w15:paraId=\"0000000A\" w15:paraIdParent=\"0000000A\" w15:done=\"0\"/>";
        const QByteArray body = para("<w:r><w:commentReference w:id=\"1\"/></w:r><w:commentRangeStart w:id=\"9\"/>" + run("x") + "<w:r><w:commentReference w:id=\"77\"/></w:r>" + commented(2, "a") + commented(3, "b"));
        auto doc = open(makeDocxWithComments(body, cms, ext));
        QVERIFY(doc);
        const QVector<Comment> all = comments(*doc);
        QCOMPARE(all.size(), 3);   // (the reference to a comment the file lacks is none)
        for (const Comment &c : all) QCOMPARE(c.parent, c.id == 3 ? 2 : -1);   // (a loop is broken at one of its two)
        QVERIFY(all[0].from >= 0 && all[0].to == all[0].from);
        // Saving keeps all three, and deleting them works.
        QCOMPARE(partOf(doc->toDocx(), "/word/comments.xml").count("<w:comment "), 3);
        QCOMPARE(deleteAllComments(*doc), 3);
    }

    // ---------------------------------------------------------------- the window
    void theReviewTabHasItsCommandsAndItsShortcutsAndBuildsCleanly()
    {
        WriteWindow w;
        QVERIFY2(w.ribbonErrors().isEmpty(), qPrintable(w.ribbonErrors()));
        for (const char *id : {"review.trackChanges", "review.accept", "review.reject", "review.acceptAll", "review.rejectAll", "review.acceptShown", "review.rejectShown", "review.acceptAllStop",
                               "review.nextChange", "review.previousChange", "review.view.simple", "review.view.all", "review.view.none", "review.view.original", "review.show.insdel",
                               "review.show.formatting", "review.show.comments", "review.balloons.inline", "review.balloons.balloons", "review.balloons.comments", "review.reviewingPane",
                               "review.newComment", "review.deleteComment", "review.deleteAllComments", "review.deleteShownComments", "review.nextComment", "review.previousComment", "review.replyComment", "review.resolveComment"})
            QVERIFY2(w.act(QString::fromLatin1(id)), id);
        QCOMPARE(w.act(QStringLiteral("review.trackChanges"))->shortcut().toString(QKeySequence::NativeText), QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_E).toString(QKeySequence::NativeText));
        QCOMPARE(w.act(QStringLiteral("review.newComment"))->shortcut().toString(QKeySequence::NativeText), QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_M).toString(QKeySequence::NativeText));
        QVERIFY(w.act(QStringLiteral("review.trackChanges"))->isCheckable());
        QVERIFY(w.act(QStringLiteral("review.view.all"))->isChecked());
    }

    // A message on the status bar is not covered by the Track Changes item: the item steps aside for it, even when the review
    // state is brought up to date while the message shows, and comes back after (Nov 16: "Track Changes: Off" stood over a message).
    void aStatusMessageIsNotCoveredByTheTrackChangesItem()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        auto *track = w.findChild<QToolButton *>(QStringLiteral("trackStatus"));
        QVERIFY(track);
        QTRY_VERIFY(track->isVisible());
        w.statusBar()->showMessage(QStringLiteral("A message"));
        w.act(QStringLiteral("review.trackChanges"))->trigger();   // (brings the item up to date while the message shows)
        QVERIFY(!track->isVisible());
        w.statusBar()->clearMessage();
        QTRY_VERIFY(track->isVisible());
        QCOMPARE(track->text(), QStringLiteral("Track Changes: On"));
    }

    void trackChangesTurnsOnAndOffAndTypingInTheWindowIsRecorded()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        write::WriteDoc *doc = w.document();
        QVERIFY(doc);
        QVERIFY(!doc->trackChanges());
        w.act(QStringLiteral("review.trackChanges"))->trigger();
        QVERIFY(doc->trackChanges());
        QVERIFY(w.act(QStringLiteral("review.trackChanges"))->isChecked());
        w.view()->insertText(QStringLiteral("hello"));
        QCOMPARE(revisionCount(doc->story()), 1);
        // (a computer whose account has no full name records the change as by "Author")
        const QString me = Settings::get().userName().trimmed();
        QCOMPARE(revisionsIn(doc->story()).value(0).author, me.isEmpty() ? QStringLiteral("Author") : me);
        QTRY_COMPARE(w.findChild<QToolButton *>(QStringLiteral("trackStatus"))->text(), QStringLiteral("Track Changes: On"));
        w.act(QStringLiteral("review.trackChanges"))->trigger();
        QVERIFY(!doc->trackChanges());
        w.view()->insertText(QStringLiteral("!"));
        QCOMPARE(revisionCount(doc->story()), 1);
        QTRY_COMPARE(w.findChild<QToolButton *>(QStringLiteral("trackStatus"))->text(), QStringLiteral("Track Changes: Off"));
        // Accept All through the command: one step.
        w.act(QStringLiteral("review.acceptAll"))->trigger();
        QCOMPARE(revisionCount(doc->story()), 0);
        QVERIFY(w.act(QStringLiteral("review.accept")) != nullptr);
    }

    void aDocumentWithChangesOpensShowingTheirMarkupAndTheViewsChangeOnlyWhatIsShown()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        const QString path = dir.filePath(QStringLiteral("changes.docx"));
        QFile f(path);
        QVERIFY(f.open(QIODevice::WriteOnly));
        const QByteArray original = makeDocx(para(run("one ") + inserted(1, "two ") + deleted(2, "three ", "Bob") + run("four")));
        f.write(original);
        f.close();
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        QVERIFY(w.openFile(path));
        write::WriteDoc *doc = w.document();
        QVERIFY(doc);
        QCOMPARE(w.reviewView(), WriteWindow::ReviewView::AllMarkup);
        QCOMPARE(doc->revisionView(), tp::kRevisionShowDeleted | tp::kRevisionMark | tp::kRevisionMarkFormat);
        QCOMPARE(lineTexts(*doc), QStringList{QStringLiteral("one two three four")});
        const QByteArray saved = documentXml(doc->toDocx());
        w.act(QStringLiteral("review.view.none"))->trigger();
        QCOMPARE(doc->revisionView(), 0);
        QCOMPARE(lineTexts(*doc), QStringList{QStringLiteral("one two four")});
        QVERIFY(!w.view()->reviewMarks().changeBars);
        w.act(QStringLiteral("review.view.simple"))->trigger();
        QCOMPARE(doc->revisionView(), 0);
        QVERIFY(w.view()->reviewMarks().changeBars);
        w.act(QStringLiteral("review.view.original"))->trigger();
        QCOMPARE(lineTexts(*doc), QStringList{QStringLiteral("one three four")});
        w.act(QStringLiteral("review.view.all"))->trigger();
        QCOMPARE(lineTexts(*doc), QStringList{QStringLiteral("one two three four")});
        // Insertions and deletions off: the document as it stands, whatever else is on.
        w.act(QStringLiteral("review.show.insdel"))->trigger();
        QCOMPARE(doc->revisionView(), 0);
        w.act(QStringLiteral("review.show.insdel"))->trigger();
        // Revisions in balloons: the deletion leaves the line and is in the margin.
        w.act(QStringLiteral("review.balloons.balloons"))->trigger();
        QCOMPARE(lineTexts(*doc), QStringList{QStringLiteral("one two four")});
        QVERIFY(w.view()->reviewMarks().deletions);
        w.act(QStringLiteral("review.balloons.inline"))->trigger();
        QCOMPARE(lineTexts(*doc), QStringList{QStringLiteral("one two three four")});
        // None of it was an edit: the file and the history are as they were.
        QCOMPARE(documentXml(doc->toDocx()), saved);
        QVERIFY(!doc->canUndo());
        QVERIFY(!doc->isModified());
    }

    void acceptAndRejectByCommandKeepToOneStepAndMoveOn()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        auto made = open(makeDocx(para(run("a ") + inserted(1, "b ") + run("c ") + deleted(2, "d ") + run("e"))));
        w.setDocument(std::move(made), QString());
        write::WriteDoc *doc = w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        w.view()->setCursor(c);
        w.act(QStringLiteral("review.nextChange"))->trigger();
        QVERIFY(w.view()->cursor().hasSelection());
        QCOMPARE(revisionAt(doc->story(), w.view()->cursor().position())->kind, Revision::Insertion);
        w.act(QStringLiteral("review.accept"))->trigger();   // accepted, and on to the next
        QCOMPARE(revisionCount(doc->story()), 1);
        QCOMPARE(revisionAt(doc->story(), w.view()->cursor().position())->kind, Revision::Deletion);
        w.act(QStringLiteral("review.reject"))->trigger();
        QCOMPARE(revisionCount(doc->story()), 0);
        QCOMPARE(finalText(*doc), QStringLiteral("a b c d e"));
        QVERIFY(doc->undo());
        QVERIFY(doc->undo());
        QCOMPARE(revisionCount(doc->story()), 2);
        // "All shown" is those Show Markup has on.
        w.act(QStringLiteral("review.show.insdel"))->trigger();   // off
        QCOMPARE(w.act(QStringLiteral("review.acceptShown"))->isEnabled(), true);
        w.act(QStringLiteral("review.acceptShown"))->trigger();
        QCOMPARE(revisionCount(doc->story()), 2);   // (none shown)
        w.act(QStringLiteral("review.show.insdel"))->trigger();
        w.act(QStringLiteral("review.rejectShown"))->trigger();
        QCOMPARE(revisionCount(doc->story()), 0);
        // Accept All and Stop Tracking.
        QVERIFY(doc->undo());
        doc->setTrackChanges(true);
        w.act(QStringLiteral("review.acceptAllStop"))->trigger();
        QCOMPARE(revisionCount(doc->story()), 0);
        QVERIFY(!doc->trackChanges());
    }

    void theReviewingPaneListsChangesAndCommentsAndItsButtonsWork()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        const QByteArray cm = commentElement(1, "Ann", "A question", "0000000A");
        auto made = open(makeDocxWithComments(para(run("see ") + commented(1, "this") + inserted(5, " more", "Bob") + deleted(6, " gone", "Bob")), cm,
                                              "<w15:commentEx w15:paraId=\"0000000A\" w15:done=\"0\"/>"));
        w.setDocument(std::move(made), QString());
        write::WriteDoc *doc = w.document();
        w.act(QStringLiteral("review.reviewingPane"))->trigger();
        ReviewPane *pane = w.reviewPane();
        QVERIFY(pane);
        QCOMPARE(pane->commentList()->topLevelItemCount(), 1);
        QVERIFY(pane->commentList()->topLevelItem(0)->text(0).contains(QStringLiteral("A question")));
        QVERIFY(pane->commentList()->topLevelItem(0)->text(0).contains(QStringLiteral("Ann")));
        QCOMPARE(pane->changeList()->topLevelItemCount(), 2);
        QVERIFY(pane->changeList()->topLevelItem(0)->text(0).contains(QStringLiteral("more")));
        QCOMPARE(pane->changeList()->topLevelItem(1)->text(1), QStringLiteral("Bob"));
        // Choosing a comment shows its words selected.
        pane->commentList()->topLevelItem(0)->setSelected(true);
        QCOMPARE(w.view()->cursor().selectedText().remove(QChar::ObjectReplacementCharacter), QStringLiteral("this"));
        // A reply from the pane.
        pane->replyField()->setText(QStringLiteral("An answer"));
        QVERIFY(pane->postReply());
        QCOMPARE(pane->commentList()->topLevelItem(0)->childCount(), 1);
        QVERIFY(pane->commentList()->topLevelItem(0)->child(0)->text(0).contains(QStringLiteral("An answer")));
        // Resolve, and it shows so; delete takes the thread.
        pane->commentList()->topLevelItem(0)->setSelected(true);
        auto *resolve = pane->findChild<QPushButton *>(QStringLiteral("resolveButton"));
        QVERIFY(resolve);
        QCOMPARE(resolve->text(), QStringLiteral("Resolve"));
        resolve->click();
        QVERIFY(write::commentById(*doc, 1)->done);
        QCOMPARE(pane->findChild<QPushButton *>(QStringLiteral("resolveButton"))->text(), QStringLiteral("Reopen"));
        // Accept a change from the list.
        pane->showPage(ReviewPane::Changes);
        pane->changeList()->topLevelItem(0)->setSelected(true);
        pane->findChild<QPushButton *>(QStringLiteral("acceptButton"))->click();
        QCOMPARE(revisionCount(doc->story()), 1);
        pane->commentList()->topLevelItem(0)->setSelected(true);
        pane->findChild<QPushButton *>(QStringLiteral("deleteCommentButton"))->click();
        QCOMPARE(pane->commentList()->topLevelItemCount(), 0);
        QVERIFY(write::comments(*doc).isEmpty());
    }

    void changeBarsAndCommentBalloonsAreDrawnOverThePagesAndNeverAreTheDocument()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        const QByteArray cm = commentElement(1, "Ann", "A comment in the margin", "0000000A");
        auto made = open(makeDocxWithComments(para(run("one ") + inserted(5, "two") + run(" ") + commented(1, "three")), cm));
        w.setDocument(std::move(made), QString());
        w.act(QStringLiteral("review.view.none"))->trigger();
        w.view()->viewport()->repaint();
        const QImage plain = w.view()->viewport()->grab().toImage();
        w.act(QStringLiteral("review.view.simple"))->trigger();
        w.view()->viewport()->repaint();
        const QImage marked = w.view()->viewport()->grab().toImage();
        QVERIFY(plain != marked);
        // The bar is red, in the left margin of the page; the balloon is at the right.
        int red = 0;
        for (int y = 0; y < marked.height(); ++y)
            for (int x = 0; x < marked.width(); ++x) {
                const QColor c = marked.pixelColor(x, y);
                if (c.red() > 170 && c.green() < 90 && c.blue() < 90 && plain.pixelColor(x, y) != c) ++red;
            }
        QVERIFY(red > 4);
        QVERIFY(!w.document()->isModified());
    }

    // ---------------------------------------------------------------- review fixes: cost
    void changesOfRunPropertiesAreResolvedInOnePassOverTheRuns()
    {
        const int n = 20000;
        QByteArray content;
        for (int i = 0; i < n; ++i)
            content += "<w:r><w:rPr><w:b/><w:rPrChange" + rev(i + 1) + "><w:rPr/></w:rPrChange></w:rPr><w:t>x</w:t></w:r><w:r><w:t>y</w:t></w:r>";
        for (const bool accept : {true, false}) {
            auto doc = open(makeDocx(para(content)));
            QVERIFY(doc);
            QCOMPARE(revisionCount(doc->story()), n);
            const qint64 before = revisionRunsVisitedForTest();
            QCOMPARE(accept ? acceptAll(*doc) : rejectAll(*doc), n);
            const qint64 visited = revisionRunsVisitedForTest() - before;
            QVERIFY2(visited < qint64(n) * 2 * 8, qPrintable(QStringLiteral("%1 runs looked at for %2 changes").arg(visited).arg(n)));
            QCOMPARE(revisionCount(doc->story()), 0);
            QVERIFY(doc->undo());
            QCOMPARE(revisionCount(doc->story()), n);
        }
    }

    void theWordsOfEachChangeAreFoundWithoutLookingAtTheRunsBeforeIt()
    {
        const int n = 5000;
        QByteArray content;
        for (int i = 0; i < n; ++i) content += inserted(i + 1, "ab") + run("-");
        auto doc = open(makeDocx(para(content)));
        QVERIFY(doc);
        const QVector<Revision> all = revisionsIn(doc->story());
        QCOMPARE(all.size(), n);
        // The words of the last change cost what the first's do: nothing of the thousands of runs before it is looked at.
        qint64 before = revisionRunsVisitedForTest();
        QCOMPARE(revisionText(doc->story(), all.first()), QStringLiteral("ab"));
        const qint64 first = revisionRunsVisitedForTest() - before;
        before = revisionRunsVisitedForTest();
        QCOMPARE(revisionText(doc->story(), all.last()), QStringLiteral("ab"));
        const qint64 last = revisionRunsVisitedForTest() - before;
        QVERIFY2(first > 0 && last > 0 && last <= first + 4, qPrintable(QStringLiteral("%1 runs looked at for the first change, %2 for the last").arg(first).arg(last)));
        before = revisionRunsVisitedForTest();
        for (const Revision &r : all) QCOMPARE(revisionText(doc->story(), r), QStringLiteral("ab"));
        const qint64 visited = revisionRunsVisitedForTest() - before;
        QVERIFY2(visited < qint64(n) * 20, qPrintable(QStringLiteral("%1 runs looked at for %2 changes").arg(visited).arg(n)));
    }

    void manyPeopleAreMetInTimeThatGrowsWithThem()
    {
        const int n = 20000;
        QByteArray content;
        for (int i = 0; i < n; ++i) content += "<w:ins w:id=\"" + QByteArray::number(i + 1) + "\" w:author=\"person" + QByteArray::number(i) + "\" w:date=\"2020-01-01T00:00:00Z\"><w:r><w:t>x</w:t></w:r></w:ins>";
        const QByteArray zip = makeDocx(para(content));
        const qint64 before = reviewerProbesForTest();
        auto doc = open(zip);
        QVERIFY(doc);
        const qint64 probes = reviewerProbesForTest() - before;
        QVERIFY2(probes > 0 && probes < qint64(n) * 8, qPrintable(QStringLiteral("%1 people looked at to meet %2 people").arg(probes).arg(n)));
        QCOMPARE(doc->reviewerIndex(QStringLiteral("person7")), 7);
    }

    void aChainOfRepliesIsSettledInOnePass()
    {
        const int n = 5000;
        QByteArray cms, ext, body;
        for (int i = 0; i < n; ++i) {
            const QByteArray para8 = QByteArray::number(i + 1, 16).rightJustified(8, '0').toUpper();
            cms += commentElement(i, "Ann", "c", para8);
            ext += "<w15:commentEx w15:paraId=\"" + para8 + "\" " + (i ? "w15:paraIdParent=\"" + QByteArray::number(i, 16).rightJustified(8, '0').toUpper() + "\" " : QByteArray()) + "w15:done=\"0\"/>";
            body += commented(i, "x");
        }
        auto doc = open(makeDocxWithComments(para(body), cms, ext));
        QVERIFY(doc);
        qint64 before = commentReplyStepsForTest();
        const QVector<Comment> all = comments(*doc);
        qint64 steps = commentReplyStepsForTest() - before;
        QVERIFY2(steps > 0 && steps <= qint64(n) * 3, qPrintable(QStringLiteral("%1 steps along the replies for a chain of %2").arg(steps).arg(n)));
        QCOMPARE(all.size(), n);
        QCOMPARE(all[5].parent, 4);
        // A loop through all of them is broken at one place only.
        QByteArray ext2;
        for (int i = 0; i < n; ++i) {
            const QByteArray para8 = QByteArray::number(i + 1, 16).rightJustified(8, '0').toUpper();
            ext2 += "<w15:commentEx w15:paraId=\"" + para8 + "\" w15:paraIdParent=\"" + QByteArray::number(((i + n - 1) % n) + 1, 16).rightJustified(8, '0').toUpper() + "\" w15:done=\"0\"/>";
        }
        auto loop = open(makeDocxWithComments(para(body), cms, ext2));
        before = commentReplyStepsForTest();
        const QVector<Comment> looped = comments(*loop);
        steps = commentReplyStepsForTest() - before;
        QVERIFY2(steps > 0 && steps <= qint64(n) * 3, qPrintable(QStringLiteral("%1 steps along the replies for a loop of %2").arg(steps).arg(n)));
        int roots = 0;
        for (const Comment &c : looped) roots += c.parent < 0;
        QCOMPARE(roots, 1);
    }

    void deletingAllCommentsIsOnePassAndOneStep()
    {
        const int n = 3000;
        QByteArray cms, body;
        for (int i = 0; i < n; ++i) {
            cms += commentElement(i + 1, "Ann", "text", QByteArray::number(i + 1, 16).rightJustified(8, '0').toUpper().constData());
            body += para(commented(i + 1, "word"));
        }
        auto doc = open(makeDocxWithComments(body, cms));
        QVERIFY(doc);
        QCOMPARE(int(comments(*doc).size()), n);
        const QByteArray saved = documentXml(doc->toDocx());
        const qint64 before = commentBlocksScannedForTest();
        QCOMPARE(deleteAllComments(*doc), n);
        const qint64 scanned = commentBlocksScannedForTest() - before;
        QVERIFY2(scanned < qint64(n) * 6, qPrintable(QStringLiteral("%1 paragraphs looked through for %2 comments").arg(scanned).arg(n)));
        QVERIFY(comments(*doc).isEmpty());
        QVERIFY(doc->undo());
        QVERIFY2(!doc->canUndo(), "Delete All was more than one step");
        QCOMPARE(int(comments(*doc).size()), n);
        QCOMPARE(documentXml(doc->toDocx()), saved);
        QVERIFY(doc->redo());
        QVERIFY(comments(*doc).isEmpty());
    }

    void typingInABigDocumentWithChangesCostsNothingMoreForEachKey()
    {
        QByteArray body;
        const int n = 30000;
        for (int i = 0; i < n; ++i) body += para(run("a ") + inserted(i + 1, "b"));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        auto made = open(makeDocx(body));
        QVERIFY(made);
        w.setDocument(std::move(made), QString());
        const qint64 first = revisionBlocksScannedForTest();
        w.show();
        QTest::qWait(200);
        w.view()->viewport()->repaint();
        QVERIFY2(revisionBlocksScannedForTest() > first, "the pages were not painted with their marks");
        const qint64 blocks = revisionBlocksScannedForTest(), commentBlocks = commentBlocksScannedForTest();
        for (int i = 0; i < 10; ++i) {
            w.view()->insertText(QStringLiteral("k"));
            w.view()->viewport()->repaint();
        }
        QVERIFY2(revisionBlocksScannedForTest() - blocks < 10 * 300, qPrintable(QStringLiteral("%1 paragraphs looked through for changes").arg(revisionBlocksScannedForTest() - blocks)));
        QVERIFY2(commentBlocksScannedForTest() - commentBlocks < 10 * 300, qPrintable(QStringLiteral("%1 paragraphs looked through for comments").arg(commentBlocksScannedForTest() - commentBlocks)));
    }

    // ---------------------------------------------------------------- review fixes: behavior
    void deletingAcrossTheCellsOfATableWithTrackingMarksTheTextAndKeepsIt()
    {
        const QByteArray body = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"2000\"/><w:gridCol w:w=\"2000\"/></w:tblGrid><w:tr>"
                                "<w:tc><w:p><w:r><w:t>aaa</w:t></w:r></w:p></w:tc><w:tc><w:p><w:r><w:t>bbb</w:t></w:r></w:p></w:tc></w:tr></w:tbl><w:p><w:r><w:t>after</w:t></w:r></w:p>";
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed"), QString());
        doc->setTrackChanges(true);
        QTextDocument *s = doc->story();
        QCOMPARE(s->blockCount(), 3);
        QTextCursor c(s);
        c.setPosition(s->findBlockByNumber(0).position() + 1);
        c.setPosition(s->findBlockByNumber(1).position() + 2, QTextCursor::KeepAnchor);
        removeSelection(*doc, c);
        QCOMPARE(textWithDeletions(*doc), QStringLiteral("aaa\nbbb\nafter"));
        QCOMPARE(finalText(*doc), QStringLiteral("a\nb\nafter"));
        QCOMPARE(s->blockCount(), 3);
        const QByteArray x = documentXml(doc->toDocx());
        QCOMPARE(x.count("<w:del "), 2);
        QCOMPARE(x.count("<w:tc>"), 2);
        QCOMPARE(acceptAll(*doc), 2);
        QCOMPARE(textWithDeletions(*doc), QStringLiteral("a\nb\nafter"));
        // A selection that holds the whole table: its words are marked, and the table stays.
        auto whole = open(makeDocx("<w:p><w:r><w:t>before</w:t></w:r></w:p>" + body));
        QVERIFY(whole);
        whole->setReviewer(QStringLiteral("Zed"), QString());
        whole->setTrackChanges(true);
        QTextCursor d(whole->story());
        d.setPosition(0);
        d.setPosition(whole->story()->characterCount() - 1, QTextCursor::KeepAnchor);
        removeSelection(*whole, d);
        QCOMPARE(textWithDeletions(*whole), QStringLiteral("before\naaa\nbbb\nafter"));
        QCOMPARE(finalText(*whole), QStringLiteral("\n\n\n"));
        QCOMPARE(documentXml(whole->toDocx()).count("<w:tc>"), 2);
        QVERIFY(whole->undo());
        QCOMPARE(revisionCount(whole->story()), 0);
    }

    void deletingAcrossEndnotesWithTrackingMarksTheTextOnBothSidesAndLeavesTheNotes()
    {
        // Two sections that each set their endnotes at their end: the story is First, Second, the notes of the first section, Third, and the notes of the second.
        office::PackageWriter w;
        const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
        const QByteArray sect = "<w:sectPr><w:endnotePr><w:pos w:val=\"sectEnd\"/></w:endnotePr><w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" w:left=\"1440\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/></w:sectPr>";
        const QByteArray body = para(run("First body") + "<w:r><w:endnoteReference w:id=\"2\"/></w:r>") + para(run("Second body"), sect) +
                                para(run("Third body") + "<w:r><w:endnoteReference w:id=\"3\"/></w:r>") + sect;
        const QByteArray notes = "<w:endnotes " + QByteArray(kNs) + "><w:endnote w:type=\"separator\" w:id=\"-1\"><w:p><w:r><w:t>Sources</w:t></w:r></w:p></w:endnote>"
                                 "<w:endnote w:id=\"2\"><w:p><w:r><w:endnoteRef/></w:r><w:r><w:t xml:space=\"preserve\"> Alpha body note</w:t></w:r></w:p></w:endnote>"
                                 "<w:endnote w:id=\"3\"><w:p><w:r><w:endnoteRef/></w:r><w:r><w:t xml:space=\"preserve\"> Beta body note</w:t></w:r></w:p></w:endnote></w:endnotes>";
        w.addPart(QStringLiteral("/word/document.xml"), xml(QByteArray("<w:document ") + kNs + "><w:body>" + body + "</w:body></w:document>"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
        w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
        w.addPart(QStringLiteral("/word/endnotes.xml"), xml(notes), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.endnotes+xml"));
        w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("endnotes"), QStringLiteral("/word/endnotes.xml"));
        const QByteArray zip = w.finish();
        auto doc = open(zip);
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed"), QString());
        doc->setTrackChanges(true);
        QTextDocument *story = doc->story();
        int notesSeen = 0, third = -1;
        for (QTextBlock b = story->begin(); b.isValid(); b = b.next()) {
            notesSeen += b.blockFormat().hasProperty(prop::EndnoteBlock);
            if (b.text().startsWith(QLatin1String("Third"))) third = b.blockNumber();
        }
        QVERIFY2(notesSeen >= 3 && third > 2, "the notes of the first section are set between its text and the next section's");
        const int blocks = story->blockCount();
        QTextCursor c(story);
        c.setPosition(story->findBlockByNumber(1).position() + 3);   // (after the first note's reference, so that the note stays)
        c.setPosition(story->findBlockByNumber(third).position() + 2, QTextCursor::KeepAnchor);
        removeSelection(*doc, c);
        // The text on both sides is marked as deleted and is still there, no paragraph is joined to another, and the notes are as they were.
        const QString all = textWithDeletions(*doc);
        for (const char *text : {"First body", "Second body", "Third body", "Alpha body note"}) QVERIFY2(all.contains(QLatin1String(text)), qPrintable(all));
        QCOMPARE(story->blockCount(), blocks);
        const QByteArray x = documentXml(doc->toDocx());
        QVERIFY2(x.contains("<w:del ") && x.contains("ond body") && x.contains("Sec"), x.constData());
        QCOMPARE(x.count("<w:p>") + x.count("<w:p "), 3);
        QCOMPARE(partOf(doc->toDocx(), "/word/endnotes.xml"), partOf(zip, "/word/endnotes.xml"));
        QVERIFY(doc->undo());
        QCOMPARE(revisionCount(doc->story()), 0);
    }

    void deletingAcrossAFrameWithTrackingMarksTheTextOfBothAndJoinsNone()
    {
        const QByteArray frame = "<w:p><w:pPr><w:framePr w:w=\"3000\" w:h=\"1000\" w:wrap=\"around\" w:vAnchor=\"text\" w:hAnchor=\"margin\" w:x=\"0\" w:y=\"0\"/></w:pPr><w:r><w:t>Frame text</w:t></w:r></w:p>";
        const QByteArray body = "<w:p><w:r><w:t>Before</w:t></w:r></w:p>" + frame + "<w:p><w:r><w:t>After</w:t></w:r></w:p>";
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        QVERIFY(!doc->flow().frames.isEmpty());
        doc->setReviewer(QStringLiteral("Zed"), QString());
        doc->setTrackChanges(true);
        QTextDocument *s = doc->story();
        QCOMPARE(s->blockCount(), 3);
        QTextCursor c(s);
        c.setPosition(s->findBlockByNumber(0).position() + 2);
        c.setPosition(s->findBlockByNumber(2).position() + 2, QTextCursor::KeepAnchor);
        removeSelection(*doc, c);
        QCOMPARE(textWithDeletions(*doc), QStringLiteral("Before\nFrame text\nAfter"));
        QCOMPARE(s->blockCount(), 3);
        QCOMPARE(finalText(*doc), QStringLiteral("Be\n\nter"));
        QVERIFY(!doc->flow().frames.isEmpty());
        const QByteArray x = documentXml(doc->toDocx());
        QVERIFY2(x.count("<w:framePr") == 1 && x.count("<w:del ") >= 3, x.constData());
        QVERIFY(doc->undo());
        QCOMPARE(revisionCount(doc->story()), 0);
    }

    void everyViewShowsWhatItsNameSaysOfAnEditedDocument()
    {
        const QByteArray nested = "<w:ins" + rev(5, "Ann") + "><w:del" + rev(6, "Bob") + "><w:r><w:delText xml:space=\"preserve\">four </w:delText></w:r></w:del></w:ins>";
        auto doc = open(makeDocx(para(run("AAABBB")) + para(run("one ") + inserted(1, "two ", "Ann") + deleted(2, "three ", "Bob") + nested + run("five")) +
                                 para(deleted(7, "whole"), "<w:rPr><w:del" + rev(8, "Bob") + "/></w:rPr>") + para(run("end"))));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed"), QString());
        doc->setTrackChanges(true);
        QTextCursor c(doc->story());
        c.setPosition(3);
        insertParagraph(*doc, c);   // (an inserted mark, in the first paragraph)
        c.setPosition(doc->story()->findBlockByNumber(2).position());
        insertText(*doc, c, QStringLiteral("typed "));
        doc->setTrackChanges(false);
        const QByteArray saved = doc->toDocx();
        auto accepted = open(saved), rejected = open(saved);
        acceptAll(*accepted);
        rejectAll(*rejected);
        const QString acceptedText = textWithDeletions(*accepted), rejectedText = textWithDeletions(*rejected);
        QCOMPARE(acceptedText, QStringLiteral("AAA\nBBB\ntyped one two five\nend"));
        QCOMPARE(rejectedText, QStringLiteral("AAABBB\none three five\nwhole\nend"));
        auto shown = [&](int view) {
            doc->setRevisionView(view);
            return lineTexts(*doc).join(QLatin1Char('\n'));
        };
        QCOMPARE(shown(0), acceptedText);   // (No Markup, and Simple Markup, which differs by the bars only)
        QCOMPARE(shown(tp::kRevisionShowDeleted | tp::kRevisionHideInserted), rejectedText);   // (Original)
        QCOMPARE(shown(tp::kRevisionShowDeleted | tp::kRevisionMark), QStringLiteral("AAA\nBBB\ntyped one two three four five\nwhole\nend"));   // (All Markup)
    }

    void wordsThatAreDeletedAreNotCountedNorSpelledNorFound()
    {
        const QByteArray body = para(run("one ") + deleted(1, "badwrdz gone ") + run("two teh"));
        // The count of words, in every view.
        auto countShown = [&](const QByteArray &b, int view) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.setDocument(open(makeDocx(b)), QString());
            w.document()->setRevisionView(view);
            w.show();
            QLabel *label = w.findChild<QLabel *>(QStringLiteral("wordCount"));
            // (the count comes from a 500 ms timer, after the view is set: wait for it, not for a fixed time; a slow runner took longer than 700 ms)
            QTest::qWaitFor([&] { return !label->text().isEmpty(); }, 15000);
            return label->text();
        };
        const QString plain = countShown(para(run("one two teh")), 0);
        QVERIFY(!plain.isEmpty());
        for (const int view : {0, tp::kRevisionShowDeleted | tp::kRevisionMark, tp::kRevisionShowDeleted | tp::kRevisionHideInserted})
            QCOMPARE(countShown(body, view), plain);
        // Spelling: the words that are deleted are not flagged (and the one that is not is).
        auto doc = open(makeDocx(body));
        SpellCheck sc(doc->story());
        QCOMPARE(flaggedWords(sc, *doc), QStringList{QStringLiteral("teh")});
        // Find: the deleted words are not found, and the words round them are one stretch.
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.setDocument(open(makeDocx(body)), QString());
        w.show();
        w.showFindPane();
        WriteFindPane *pane = w.findPane();
        pane->findBox()->setText(QStringLiteral("gone"));
        QVERIFY(!pane->findNext());
        pane->findBox()->setText(QStringLiteral("one two"));
        QVERIFY(pane->findNext());
    }

    void thePaneResolvesTheChangeOfTheRowAndNoOther()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        // A paragraph mark that was inserted is followed by a paragraph with an insertion: the mark's row is the mark.
        w.setDocument(open(makeDocx(para(inserted(1, "AAA"), "<w:rPr><w:ins" + rev(2) + "/></w:rPr>") + para(inserted(3, "BBB")))), QString());
        w.act(QStringLiteral("review.reviewingPane"))->trigger();
        ReviewPane *pane = w.reviewPane();
        QVERIFY(pane);
        auto rowOf = [&](Revision::Kind kind) -> QTreeWidgetItem * {
            for (int i = 0; i < pane->changeList()->topLevelItemCount(); ++i)
                if (pane->changeList()->topLevelItem(i)->data(0, Qt::UserRole + 2).toInt() == int(kind)) return pane->changeList()->topLevelItem(i);
            return nullptr;
        };
        pane->showPage(ReviewPane::Changes);
        QTreeWidgetItem *mark = rowOf(Revision::MarkInserted);
        QVERIFY(mark);
        mark->setSelected(true);
        pane->findChild<QPushButton *>(QStringLiteral("acceptButton"))->click();
        const QVector<Revision> left = revisionsIn(w.document()->story());
        QCOMPARE(left.size(), 2);
        for (const Revision &r : left) QCOMPARE(r.kind, Revision::Insertion);
        // An insertion that holds a deletion from its first place: its row is the insertion.
        w.setDocument(open(makeDocx(para("<w:ins" + rev(1, "Ann") + "><w:del" + rev(2, "Bob") + "><w:r><w:delText>y</w:delText></w:r></w:del>" + run("x") + "</w:ins>"))), QString());
        pane->refresh();
        QTreeWidgetItem *outer = rowOf(Revision::Insertion);
        QVERIFY(outer);
        outer->setSelected(true);
        pane->findChild<QPushButton *>(QStringLiteral("acceptButton"))->click();
        const QVector<Revision> inner = revisionsIn(w.document()->story());
        QCOMPARE(inner.size(), 1);
        QCOMPARE(inner[0].kind, Revision::Deletion);
    }

    void textThatIsFreeOfControlCharactersGoesIntoTheCommentParts()
    {
        auto doc = open(makeDocx(para(run("some words here"))));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed\x02 Y"), QStringLiteral("Z\x03"));
        QTextCursor c(doc->story());
        c.setPosition(0);
        c.setPosition(4, QTextCursor::KeepAnchor);
        const int id = addComment(*doc, c, QStringLiteral("bell\x07 and nul-ish \x01 text"));
        QVERIFY(id > 0);
        QVERIFY(replyToComment(*doc, id, QStringLiteral("reply\x08 text")) > 0);   // (a reply makes the extension and people parts)
        doc->setTrackChanges(true);
        QTextCursor t(doc->story());
        t.setPosition(doc->story()->characterCount() - 1);
        insertText(*doc, t, QStringLiteral("typed"));   // (a change made under the same name)
        const QByteArray saved = doc->toDocx();
        for (const char *name : {"/word/comments.xml", "/word/commentsExtended.xml", "/word/people.xml", "/word/document.xml"}) {
            const QByteArray part = partOf(saved, name);
            QVERIFY2(!part.isEmpty(), name);   // (each of the parts is written: the comment's person is in people.xml)
            wml::XmlTree tree;
            QString err;
            QVERIFY2(tree.parse(part, &err), qPrintable(QStringLiteral("%1: %2").arg(QString::fromLatin1(name), err)));
        }
        QVERIFY(partOf(saved, "/word/comments.xml").contains("bell and nul-ish  text"));
    }

    void aFieldThatIsDeletedWithTrackingHasItsCodeAsDeletedCode()
    {
        const QByteArray field = "<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> PAGE </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r>"
                                 "<w:r><w:t>1</w:t></w:r><w:r><w:fldChar w:fldCharType=\"end\"/></w:r>";
        auto doc = open(makeDocx(para(run("a ") + field + run(" b"))));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed"), QString());
        doc->setTrackChanges(true);
        QTextCursor c(doc->story());
        c.select(QTextCursor::Document);
        removeSelection(*doc, c);
        const QByteArray x = documentXml(doc->toDocx());
        QRegularExpression del(QStringLiteral("<w:del [^>]*>(.*?)</w:del>"), QRegularExpression::DotMatchesEverythingOption);
        QString all;
        for (auto it = del.globalMatch(QString::fromUtf8(x)); it.hasNext();) all += it.next().captured(1);
        QVERIFY2(all.contains(QLatin1String("<w:delInstrText")) && !all.contains(QLatin1String("<w:instrText")), x.constData());
        QVERIFY2(!QString::fromUtf8(x).remove(del).contains(QLatin1String("delInstrText")), x.constData());
        // Rejected, the code is code again, outside any deletion.
        auto again = open(doc->toDocx());
        rejectAll(*again);
        const QByteArray y = documentXml(again->toDocx());
        QVERIFY2(y.contains("<w:instrText") && !y.contains("delInstrText") && !y.contains("<w:del"), y.constData());
    }

    void everyIdOfASavedDocumentIsUniqueAcrossChangesCommentsAndBookmarks()
    {
        // The body's highest id is 5, so the next one is 6: a header's change has 6, a note's change has 7, and an orphan comment (kept in the comments part, with no mark in the text) has 8.
        office::PackageWriter w;
        const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
        const QByteArray ns = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" xmlns:w14=\"http://schemas.microsoft.com/office/word/2010/wordml\"";
        const QByteArray body = para("<w:bookmarkStart w:id=\"4\" w:name=\"mark\"/>" + run("hello world") + "<w:bookmarkEnd w:id=\"4\"/>" + inserted(5, "kept") + "<w:r><w:footnoteReference w:id=\"2\"/></w:r>") +
                                "<w:sectPr><w:headerReference w:type=\"default\" r:id=\"rIdH\"/></w:sectPr>";
        w.addPart(QStringLiteral("/word/document.xml"), xml("<w:document " + ns + "><w:body>" + body + "</w:body></w:document>"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
        w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
        w.addPart(QStringLiteral("/word/header1.xml"), xml("<w:hdr " + ns + "><w:p><w:ins" + rev(6) + "><w:r><w:t>head</w:t></w:r></w:ins></w:p></w:hdr>"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml"));
        w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdH"), rel + QStringLiteral("header"), QStringLiteral("/word/header1.xml"));
        w.addPart(QStringLiteral("/word/footnotes.xml"), xml("<w:footnotes " + ns + "><w:footnote w:id=\"2\"><w:p><w:ins" + rev(7) + "><w:r><w:t>note</w:t></w:r></w:ins></w:p></w:footnote></w:footnotes>"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.footnotes+xml"));
        w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("footnotes"), QStringLiteral("/word/footnotes.xml"));
        w.addPart(QStringLiteral("/word/comments.xml"), xml("<w:comments " + ns + ">" + commentElement(8, "Ann", "orphan", "0000000A") + "</w:comments>"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.comments+xml"));
        w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("comments"), QStringLiteral("/word/comments.xml"));
        auto doc = open(w.finish());
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed"), QString());
        doc->setTrackChanges(true);
        // The first new id is above every id of every part (the body's highest is 5; the header's, the note's, and the comment's are 6, 7, and 8).
        QVERIFY2(doc->nextRevisionId() > 8, "a new id must not be one the header, the notes, or the comments have");
        QTextCursor c(doc->story());
        c.setPosition(3);
        for (const QChar ch : QStringLiteral("abc")) insertText(*doc, c, QString(ch));
        // Bold on a stretch, then a paragraph split inside it and inside the insertion, and the bold text copied and pasted twice.
        c.setPosition(0);
        c.setPosition(4, QTextCursor::KeepAnchor);
        toggleBold(*doc, c);
        const Clip clip = copySelection(*doc, c);
        c.setPosition(2);
        insertParagraph(*doc, c);
        c.movePosition(QTextCursor::End);
        pasteClip(*doc, c, clip);
        pasteClip(*doc, c, clip);
        QTextCursor d(doc->story());
        d.setPosition(1);
        d.setPosition(2, QTextCursor::KeepAnchor);
        QVERIFY(addComment(*doc, d, QStringLiteral("remark")) > 0);
        const QByteArray saved = doc->toDocx();
        // The ids of every part, by what they name.
        static const QRegularExpression changeId(QStringLiteral("<w:(?:ins|del|moveFrom|moveTo|rPrChange|pPrChange)\\b[^>]*?w:id=\"(\\d+)\""));
        static const QRegularExpression commentId(QStringLiteral("<w:comment\\b[^>]*?w:id=\"(\\d+)\""));
        static const QRegularExpression rangeId(QStringLiteral("<w:commentRangeStart\\b[^>]*?w:id=\"(\\d+)\""));
        static const QRegularExpression bookmarkId(QStringLiteral("<w:bookmarkStart\\b[^>]*?w:id=\"(\\d+)\""));
        QStringList changes, comments, ranges, bookmarks;
        auto gather = [&](const QRegularExpression &re, const QString &x, QStringList *into) {
            for (auto it = re.globalMatch(x); it.hasNext();) into->push_back(it.next().captured(1));
        };
        int partsSeen = 0;
        for (const char *name : {"/word/document.xml", "/word/header1.xml", "/word/footer1.xml", "/word/footnotes.xml", "/word/endnotes.xml", "/word/comments.xml"}) {
            const QString x = QString::fromUtf8(partOf(saved, name));
            if (x.isEmpty()) continue;
            ++partsSeen;
            gather(changeId, x, &changes);
            gather(commentId, x, &comments);
            gather(rangeId, x, &ranges);
            gather(bookmarkId, x, &bookmarks);
        }
        QVERIFY2(partsSeen >= 4, "the body, the header, the notes, and the comments are all saved");
        auto unique = [](const QStringList &l) { return QSet<QString>(l.cbegin(), l.cend()).size() == l.size(); };
        const QString all = changes.join(QLatin1Char(',')) + QLatin1Char('|') + comments.join(QLatin1Char(',')) + QLatin1Char('|') + bookmarks.join(QLatin1Char(','));
        QVERIFY2(unique(changes), qPrintable(all));
        QVERIFY2(unique(comments) && unique(ranges) && unique(bookmarks), qPrintable(all));
        const QSet<QString> c1(changes.cbegin(), changes.cend()), c2(comments.cbegin(), comments.cend()), c3(bookmarks.cbegin(), bookmarks.cend());
        QVERIFY2(!c1.intersects(c2) && !c1.intersects(c3) && !c2.intersects(c3), qPrintable(all));
        for (const QString &id : ranges) QVERIFY2(c2.contains(id), qPrintable(all));
        // The ids the file had are kept, and new changes took ids above all of them.
        for (const QString &id : {QStringLiteral("5"), QStringLiteral("6"), QStringLiteral("7")}) QVERIFY2(c1.contains(id), qPrintable(all));
        QVERIFY2(c2.contains(QStringLiteral("8")) && c3.contains(QStringLiteral("4")), qPrintable(all));
        QVERIFY2(changes.size() > 3, qPrintable(all));
    }

    void aCarriageReturnLaysOutExactlyAsTheLineBreakItReplaced()
    {
        auto layout = [&](const char *mark, QStringList *out) {
            auto doc = open(makeDocx(para("<w:r><w:rPr><w:sz w:val=\"28\"/></w:rPr><w:t>one two</w:t></w:r><w:r><w:rPr><w:b/><w:sz w:val=\"36\"/></w:rPr>" + QByteArray(mark) + "</w:r><w:r><w:t>three four</w:t></w:r>") +
                                     para(run("next"))));
            if (!doc) return false;
            *out << lineTexts(*doc).join(QLatin1Char('|'));
            for (const auto &l : doc->pager().lines(0)) *out << QStringLiteral("%1,%2,%3,%4,%5,%6").arg(l.pos).arg(l.end).arg(l.rect.left()).arg(l.rect.top()).arg(l.rect.width()).arg(l.rect.height());
            return true;
        };
        QStringList cr, br;
        QVERIFY(layout("<w:cr/>", &cr) && layout("<w:br/>", &br));
        QCOMPARE(cr, br);
        QVERIFY(cr.size() >= 4);
        QVERIFY(cr[0].contains(QLatin1Char('|')));
    }

    void acceptAllAndRejectAllCoverHeadersNotesAndTextBoxesInOneStep()
    {
        const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
        const QByteArray ns = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" xmlns:v=\"urn:schemas-microsoft-com:vml\"";
        auto build = [&]() {
            office::PackageWriter w;
            const QByteArray box = "<w:r><w:pict><v:shape style=\"width:100pt;height:40pt\"><v:textbox><w:txbxContent><w:p>" + inserted(31, "boxin ") + deleted(32, "boxout") + "</w:p></w:txbxContent></v:textbox></v:shape></w:pict></w:r>";
            const QByteArray body = para(run("body ") + inserted(30, "new ") + "<w:r><w:footnoteReference w:id=\"2\"/></w:r><w:r><w:endnoteReference w:id=\"2\"/></w:r>" + box) +
                                    "<w:sectPr><w:headerReference w:type=\"default\" r:id=\"rIdH\"/><w:footerReference w:type=\"default\" r:id=\"rIdF\"/></w:sectPr>";
            w.addPart(QStringLiteral("/word/document.xml"), xml("<w:document " + ns + "><w:body>" + body + "</w:body></w:document>"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
            w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
            w.addPart(QStringLiteral("/word/header1.xml"), xml("<w:hdr " + ns + "><w:p>" + inserted(33, "headin ") + deleted(34, "headout") + "</w:p></w:hdr>"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml"));
            w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdH"), rel + QStringLiteral("header"), QStringLiteral("/word/header1.xml"));
            w.addPart(QStringLiteral("/word/footer1.xml"), xml("<w:ftr " + ns + "><w:p>" + inserted(37, "footin ") + deleted(38, "footout") + "</w:p></w:ftr>"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.footer+xml"));
            w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdF"), rel + QStringLiteral("footer"), QStringLiteral("/word/footer1.xml"));
            w.addPart(QStringLiteral("/word/footnotes.xml"), xml("<w:footnotes " + ns + "><w:footnote w:id=\"2\"><w:p>" + inserted(35, "noteIn ") + deleted(36, "noteOut") + "</w:p></w:footnote></w:footnotes>"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.footnotes+xml"));
            w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("footnotes"), QStringLiteral("/word/footnotes.xml"));
            w.addPart(QStringLiteral("/word/endnotes.xml"), xml("<w:endnotes " + ns + "><w:endnote w:id=\"2\"><w:p>" + inserted(39, "endIn ") + deleted(40, "endOut") + "</w:p></w:endnote></w:endnotes>"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.endnotes+xml"));
            w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("endnotes"), QStringLiteral("/word/endnotes.xml"));
            return w.finish();
        };
        // What each part must hold after the change is accepted, and after it is rejected.
        struct Part { const char *name; const char *in; const char *out; };
        const Part parts[] = {{"/word/document.xml", "boxin", "boxout"}, {"/word/header1.xml", "headin", "headout"}, {"/word/footer1.xml", "footin", "footout"},
                              {"/word/footnotes.xml", "noteIn", "noteOut"}, {"/word/endnotes.xml", "endIn", "endOut"}};
        for (const bool accept : {true, false}) {
            auto doc = open(build());
            QVERIFY(doc);
            if (accept) acceptAll(*doc); else rejectAll(*doc);
            const QByteArray saved = doc->toDocx();
            for (const Part &part : parts) {
                const QByteArray x = partOf(saved, part.name);
                const QString what = QString::fromLatin1(part.name) + QLatin1Char(' ') + QString::fromUtf8(x);
                QVERIFY2(!x.isEmpty(), qPrintable(what));
                QVERIFY2(!xmlHasChanges(x), qPrintable(what));
                QVERIFY2(x.contains(accept ? part.in : part.out), qPrintable(what));
                QVERIFY2(!x.contains(accept ? part.out : part.in), qPrintable(what));
            }
            // One step brings every change back, and one redo does it all again.
            doc->undo();
            QVERIFY(!doc->canUndo());
            const QByteArray undone = doc->toDocx();
            for (const Part &part : parts) {
                const QByteArray x = partOf(undone, part.name);
                QVERIFY2(xmlHasChanges(x) && x.contains(part.in) && x.contains(part.out), part.name);
            }
            QVERIFY(doc->canRedo());
            doc->redo();
            const QByteArray again = doc->toDocx();
            for (const Part &part : parts) QVERIFY2(!xmlHasChanges(partOf(again, part.name)) && partOf(again, part.name).contains(accept ? part.in : part.out), part.name);
            QVERIFY(!doc->canRedo());
        }
    }

    // ---------------------------------------------------------------- Round B2: changes in headers, footers, and notes
    void theChangesOfHeadersFootersAndNotesAreListedInDocumentOrder()
    {
        auto doc = open(makeDocxWithStories(everyStory()));
        QVERIFY(doc);
        QCOMPARE(revisionCount(doc->story()), 1);   // (the text's own: the endnote is not in it)
        const QVector<StoryRevision> all = documentRevisions(*doc);
        // The text with the endnotes the pages set, the footnote, the header, then the footer.
        QCOMPARE(idsOf(all), (QStringList{"30", "39", "40", "35", "36", "33", "34", "37", "38"}));
        QCOMPARE(all[3].container, QStringLiteral("footnote:2"));
        QCOMPARE(all[5].container, QStringLiteral("header:1:0"));
        QCOMPARE(all[7].container, QStringLiteral("footer:1:0"));
        QCOMPARE(documentRevisionCount(*doc), 9);
        QVERIFY(documentHasRevisions(*doc));
        QCOMPARE(documentRevisions(*doc, 4).size(), 4);
        // The Reviewing pane's model lists them all, each with its story.
        const jp::review::ChangeList list = reviewChanges(*doc);
        QCOMPARE(list.size(), 9);
        QStringList where;
        for (const auto &c : list.changes) where << c.target.container;
        QCOMPARE(where, (QStringList{"body", "body", "body", "footnote:2", "footnote:2", "header:1:0", "header:1:0", "footer:1:0", "footer:1:0"}));
        // A document with changes only in a header has them too.
        StoryParts onlyHeader;
        onlyHeader.body = para(run("plain"));
        onlyHeader.header = para(inserted(5, "H"));
        auto other = open(makeDocxWithStories(onlyHeader));
        QVERIFY(other);
        QCOMPARE(revisionCount(other->story()), 0);
        QVERIFY(documentHasRevisions(*other));
        QCOMPARE(documentRevisionCount(*other), 1);
        auto none = open(makeDocxWithStories(StoryParts{para(run("plain")), para(run("h")), QByteArray(), QByteArray(), QByteArray()}));
        QVERIFY(none);
        QVERIFY(!documentHasRevisions(*none));
    }

    void theChangesInHeadersFootersAndNotesAreMarkedAsTheViewSays()
    {
        MarkupGuard guard;
        auto doc = open(makeDocxWithStories(everyStory()));
        QVERIFY(doc);
        const QColor ann = tp::revisionColor(doc->reviewerIndex(QStringLiteral("Ann")));
        doc->setRevisionView(tp::kRevisionShowDeleted | tp::kRevisionMark);
        QTextDocument *header = doc->headerFooterStory(0, false, 0), *footer = doc->headerFooterStory(0, true, 0), *note = doc->editableFootnote(2);
        QVERIFY(header && footer && note);
        const struct { QTextDocument *story; const char *in, *out; } stories[] = {{header, "headin ", "headout"}, {footer, "footin ", "footout"}, {note, "noteIn ", "noteOut"}};
        for (const auto &s : stories) {
            const QTextCharFormat in = shownFormatIn(*doc, s.story, QString::fromLatin1(s.in)), out = shownFormatIn(*doc, s.story, QString::fromLatin1(s.out));
            QCOMPARE(storedFormatIn(s.story, QString::fromLatin1(s.in)).intProperty(tp::Revision), 1);
            QCOMPARE(storedFormatIn(s.story, QString::fromLatin1(s.out)).intProperty(tp::Revision), 2);
            QVERIFY2(in.underlineStyle() != QTextCharFormat::NoUnderline, s.in);
            QCOMPARE(in.foreground().color(), ann);
            QVERIFY2(out.fontStrikeOut(), s.out);
            QCOMPARE(out.foreground().color(), ann);
            // The views: as it was (insertions out, deletions in), and as it stands (deletions out).
            QVERIFY(tp::hiddenInView(storedFormatIn(s.story, QString::fromLatin1(s.in)), tp::kRevisionShowDeleted | tp::kRevisionHideInserted));
            QVERIFY(!tp::hiddenInView(storedFormatIn(s.story, QString::fromLatin1(s.out)), tp::kRevisionShowDeleted | tp::kRevisionHideInserted));
            QVERIFY(tp::hiddenInView(storedFormatIn(s.story, QString::fromLatin1(s.out)), 0));
            QVERIFY(!tp::hiddenInView(storedFormatIn(s.story, QString::fromLatin1(s.in)), 0));
        }
        // Showing is no edit: the file and the history are as they were.
        QVERIFY(!doc->canUndo());
        QVERIFY(!doc->isModified());
    }

    void nextAndPreviousChangeGoThroughEveryStoryInOrder()
    {
        auto doc = open(makeDocxWithStories(everyStory()));
        QVERIFY(doc);
        const QVector<StoryRevision> all = documentRevisions(*doc);
        QStringList forward;
        QTextDocument *story = doc->story();
        int at = -1;
        std::optional<StoryRevision> r;
        QVector<StoryRevision> walked;
        while ((r = nextDocumentRevision(*doc, story, at, true)) && walked.size() < 30) {
            walked.push_back(*r);
            story = r->story;
            at = r->revision.from;
        }
        QCOMPARE(idsOf(walked), idsOf(all));
        QCOMPARE(walked.last().story, all.last().story);
        // And back.
        QVector<StoryRevision> back;
        story = walked.last().story;
        at = walked.last().revision.from;
        back.push_back(walked.last());
        while ((r = nextDocumentRevision(*doc, story, at, false)) && back.size() < 30) {
            back.push_back(*r);
            story = r->story;
            at = r->revision.from;
        }
        std::reverse(back.begin(), back.end());
        QCOMPARE(idsOf(back), idsOf(all));
    }

    void oneChangeInAHeaderOrANoteIsAcceptedOrRejectedAsOneStepAndWrittenBack()
    {
        // Rejecting a header's insertion, at the caret in the header.
        {
            auto doc = open(makeDocxWithStories(everyStory()));
            QVERIFY(doc);
            QTextDocument *header = doc->editableHeaderFooter(0, false, 0);
            QVERIFY(header);
            const QVector<Revision> inHeader = revisionsIn(header);
            QCOMPARE(inHeader.size(), 2);
            QTextCursor c(header);
            c.setPosition(inHeader[0].from + 1);
            QCOMPARE(resolveAtCursor(*doc, c, false), 1);
            const QByteArray saved = partOf(doc->toDocx(), "/word/header1.xml");
            QVERIFY2(!saved.contains("headin") && saved.contains("headout") && saved.contains("<w:del "), saved.constData());
            QVERIFY(!saved.contains("<w:ins "));
            // The caret goes on to the next change, which is the header's deletion.
            QCOMPARE(c.document(), header);
            QCOMPARE(revisionAt(header, c.position())->kind, Revision::Deletion);
            // One step of Undo brings it back, and there is no more.
            QVERIFY(doc->undo());
            QVERIFY(!doc->canUndo());
            const QByteArray undone = partOf(doc->toDocx(), "/word/header1.xml");
            QVERIFY2(undone.contains("headin") && undone.contains("<w:ins ") && undone.contains("headout"), undone.constData());
            QVERIFY(doc->redo());
            QVERIFY(!partOf(doc->toDocx(), "/word/header1.xml").contains("headin"));
        }
        // Accepting a footnote's deletion, and the next change is in the story after it.
        {
            auto doc = open(makeDocxWithStories(everyStory()));
            QVERIFY(doc);
            QTextDocument *note = doc->editableFootnote(2);
            QVERIFY(note);
            std::optional<Revision> del;
            for (const Revision &r : revisionsIn(note))
                if (r.kind == Revision::Deletion) del = r;
            QVERIFY(del);
            QTextCursor c(note);
            c.setPosition(del->from + 1);
            QCOMPARE(resolveAtCursor(*doc, c, true), 1);
            const QByteArray saved = partOf(doc->toDocx(), "/word/footnotes.xml");
            QVERIFY2(!saved.contains("noteOut") && saved.contains("noteIn") && !saved.contains("<w:del "), saved.constData());
            QVERIFY(c.document() != note);   // (on to the header)
            QCOMPARE(c.document(), doc->headerFooterStory(0, false, 0));
            QVERIFY(doc->undo());
            QVERIFY(!doc->canUndo());
            QVERIFY(partOf(doc->toDocx(), "/word/footnotes.xml").contains("noteOut"));
        }
        // An endnote's insertion, rejected from the cursor in it.
        {
            auto doc = open(makeDocxWithStories(everyStory()));
            QVERIFY(doc);
            std::optional<StoryRevision> ins;
            for (const StoryRevision &r : documentRevisions(*doc))
                if (r.revision.id == QLatin1String("39")) ins = r;
            QVERIFY(ins);
            QCOMPARE(ins->story, doc->story());
            QCOMPARE(resolveDocumentRevisions(*doc, {*ins}, false), 1);
            const QByteArray saved = partOf(doc->toDocx(), "/word/endnotes.xml");
            QVERIFY2(!saved.contains("endIn") && saved.contains("endOut"), saved.constData());
            QVERIFY(doc->undo());
            QVERIFY(!doc->canUndo());
        }
    }

    void changesOfLookInHeadersFootersAndNotesAreListedAndRejectedOrAccepted()
    {
        const QByteArray change = " w:id=\"50\" w:author=\"Ann\" w:date=\"2020-01-01T00:00:00Z\"";
        StoryParts p;
        p.body = para(run("plain"));
        p.header = para("<w:r><w:rPr><w:b/><w:rPrChange" + change + "><w:rPr/></w:rPrChange></w:rPr><w:t>bold</w:t></w:r>");
        p.footer = para("<w:r><w:t>centered</w:t></w:r>", "<w:jc w:val=\"center\"/><w:pPrChange w:id=\"51\" w:author=\"Bob\" w:date=\"2020-01-01T00:00:00Z\"><w:pPr/></w:pPrChange>");
        p.footnote = para("<w:r><w:rPr><w:i/><w:rPrChange w:id=\"52\" w:author=\"Ann\" w:date=\"2020-01-01T00:00:00Z\"><w:rPr/></w:rPrChange></w:rPr><w:t>slanted</w:t></w:r>");
        const QByteArray file = makeDocxWithStories(p);
        {
            auto doc = open(file);
            QVERIFY(doc);
            const QVector<StoryRevision> all = documentRevisions(*doc);
            QVector<Revision::Kind> kinds;
            for (const StoryRevision &r : all) kinds << r.revision.kind;
            QCOMPARE(kinds, (QVector<Revision::Kind>{Revision::Format, Revision::Format, Revision::ParagraphFormat}));   // (the note, the header, the footer)
            QCOMPARE(all[0].container, QStringLiteral("footnote:2"));
            QCOMPARE(resolveDocumentRevisions(*doc, all, false), 3);
            const QByteArray saved = doc->toDocx();
            for (const char *name : {"/word/header1.xml", "/word/footer1.xml", "/word/footnotes.xml"}) {
                const QByteArray x = partOf(saved, name);
                QVERIFY2(!x.contains("Change") && !x.contains("<w:b/>") && !x.contains("<w:i/>") && !x.contains("<w:jc "), x.constData());
            }
            QVERIFY(doc->undo());
            QVERIFY(!doc->canUndo());
            QVERIFY(partOf(doc->toDocx(), "/word/header1.xml").contains("rPrChange"));
        }
        {
            auto doc = open(file);
            QVERIFY(doc);
            QCOMPARE(acceptAll(*doc), 3);
            const QByteArray saved = doc->toDocx();
            QVERIFY(partOf(saved, "/word/header1.xml").contains("<w:b/>") && !partOf(saved, "/word/header1.xml").contains("rPrChange"));
            QVERIFY(partOf(saved, "/word/footer1.xml").contains("<w:jc w:val=\"center\"/>") && !partOf(saved, "/word/footer1.xml").contains("pPrChange"));
            QVERIFY(partOf(saved, "/word/footnotes.xml").contains("<w:i/>"));
        }
    }

    void aChangeThatBeginsWhereAnotherEndsIsTheNextOneAndIsNotResolvedWithIt()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(para(run("a ") + inserted(1, "new") + deleted(2, "old") + run(" z")))), QString());
        write::WriteDoc *doc = w.document();
        QTextCursor c(doc->story());
        c.setPosition(0);
        w.view()->setCursor(c);
        w.act(QStringLiteral("review.nextChange"))->trigger();
        QCOMPARE(revisionAt(doc->story(), w.view()->cursor().selectionStart() + 1)->kind, Revision::Insertion);
        w.act(QStringLiteral("review.nextChange"))->trigger();   // (the deletion that follows at once, not the end)
        QCOMPARE(revisionAt(doc->story(), w.view()->cursor().selectionStart() + 1)->kind, Revision::Deletion);
        w.act(QStringLiteral("review.previousChange"))->trigger();
        QCOMPARE(revisionAt(doc->story(), w.view()->cursor().selectionStart() + 1)->kind, Revision::Insertion);
        // Rejecting the insertion, which is selected, leaves the deletion beside it as it was.
        w.act(QStringLiteral("review.reject"))->trigger();
        QCOMPARE(revisionCount(doc->story()), 1);
        QCOMPARE(revisionsIn(doc->story()).first().kind, Revision::Deletion);
        QCOMPARE(textWithDeletions(*doc), QStringLiteral("a old z"));
    }

    void thePaneAndTheCommandsReachChangesInHeadersFootersAndNotes()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        StoryParts p;
        p.body = para(run("plain text"));
        p.header = para(inserted(33, "headin ") + deleted(34, "headout"));
        p.footnote = para(inserted(35, "noteIn ") + deleted(36, "noteOut"));
        w.setDocument(open(makeDocxWithStories(p)), QString());
        write::WriteDoc *doc = w.document();
        QVERIFY(doc);
        QCOMPARE(revisionCount(doc->story()), 0);
        // A document that has changes only outside its text has its commands on, and opens showing its markup.
        QVERIFY(w.act(QStringLiteral("review.acceptAll"))->isEnabled());
        QVERIFY(w.act(QStringLiteral("review.nextChange"))->isEnabled());
        QCOMPARE(w.reviewView(), WriteWindow::ReviewView::AllMarkup);
        QCOMPARE(doc->revisionView(), tp::kRevisionShowDeleted | tp::kRevisionMark | tp::kRevisionMarkFormat);
        // Next Change: the footnote's, then the header's, then no more.
        QTextCursor start(doc->story());
        start.setPosition(0);
        w.view()->setCursor(start);
        w.act(QStringLiteral("review.nextChange"))->trigger();
        QTRY_VERIFY(w.view()->inNote());
        QCOMPARE(w.view()->cursor().document(), doc->editableFootnote(2));
        QCOMPARE(revisionAt(w.view()->cursor().document(), w.view()->cursor().position())->id, QStringLiteral("35"));
        w.act(QStringLiteral("review.nextChange"))->trigger();
        QCOMPARE(revisionAt(w.view()->cursor().document(), w.view()->cursor().position())->id, QStringLiteral("36"));
        w.act(QStringLiteral("review.nextChange"))->trigger();
        QTRY_VERIFY(w.view()->inHeaderFooter());
        QCOMPARE(w.view()->cursor().document(), doc->headerFooterStory(0, false, 0));
        QCOMPARE(revisionAt(w.view()->cursor().document(), w.view()->cursor().position())->id, QStringLiteral("33"));
        // Previous Change goes back into the note.
        w.act(QStringLiteral("review.previousChange"))->trigger();
        QCOMPARE(revisionAt(w.view()->cursor().document(), w.view()->cursor().position())->id, QStringLiteral("36"));
        QVERIFY(w.view()->inNote());
        // Accept at the caret: the change is done where it is, and the caret goes on to the next.
        w.act(QStringLiteral("review.accept"))->trigger();
        QCOMPARE(documentRevisionCount(*doc), 3);
        QVERIFY(!partOf(doc->toDocx(), "/word/footnotes.xml").contains("noteOut"));
        QCOMPARE(revisionAt(w.view()->cursor().document(), w.view()->cursor().position())->id, QStringLiteral("33"));
        QVERIFY(doc->undo());
        QCOMPARE(documentRevisionCount(*doc), 4);
        QVERIFY(!doc->canUndo());
        // The Reviewing pane lists all four, in order, and its buttons reach the header's.
        w.act(QStringLiteral("review.reviewingPane"))->trigger();
        ReviewPane *pane = w.reviewPane();
        QVERIFY(pane);
        pane->showPage(ReviewPane::Changes);
        pane->refresh();
        QCOMPARE(pane->changeList()->topLevelItemCount(), 4);
        QVERIFY(pane->changeList()->topLevelItem(0)->text(0).contains(QStringLiteral("noteIn")));
        QVERIFY(pane->changeList()->topLevelItem(3)->text(0).contains(QStringLiteral("headout")));
        pane->changeList()->topLevelItem(3)->setSelected(true);
        QTRY_VERIFY(w.view()->inHeaderFooter());
        pane->findChild<QPushButton *>(QStringLiteral("rejectButton"))->click();
        QCOMPARE(pane->changeList()->topLevelItemCount(), 3);
        QVERIFY(partOf(doc->toDocx(), "/word/header1.xml").contains("headout"));
        // Accept All Changes Shown takes every story's.
        w.act(QStringLiteral("review.acceptShown"))->trigger();
        QCOMPARE(documentRevisionCount(*doc), 0);
        QVERIFY(!w.act(QStringLiteral("review.acceptAll"))->isEnabled());
    }

    void oneHalfOfAMoveResolvesItsPairToo()
    {
        const QByteArray from = "<w:moveFromRangeStart w:id=\"1\" w:name=\"move9\"/><w:moveFrom" + rev(2) + "><w:r><w:delText>moved</w:delText></w:r></w:moveFrom><w:moveFromRangeEnd w:id=\"1\"/>";
        const QByteArray to = "<w:moveToRangeStart w:id=\"3\" w:name=\"move9\"/><w:moveTo" + rev(4) + "><w:r><w:t>moved</w:t></w:r></w:moveTo><w:moveToRangeEnd w:id=\"3\"/>";
        const QByteArray body = para(run("keep ") + from) + para(to + run(" tail"));
        for (const bool accept : {true, false}) {
            for (const bool fromHalf : {true, false}) {
                auto doc = open(makeDocx(body));
                QVERIFY(doc);
                QVector<Revision> which;
                for (const Revision &r : revisionsIn(doc->story()))
                    if (r.kind == (fromHalf ? Revision::MovedFrom : Revision::MovedTo)) which << r;
                QCOMPARE(which.size(), 1);
                QCOMPARE(resolveRevisions(*doc, doc->story(), which, accept), 2);
                QCOMPARE(revisionCount(doc->story()), 0);
                QCOMPARE(textWithDeletions(*doc), accept ? QStringLiteral("keep \nmoved tail") : QStringLiteral("keep moved\n tail"));
            }
        }
    }

    // ---------------------------------------------------------------- Round B2: moves
    void aMovedParagraphGoesWithItsMarkAndItsRangeWhicheverHalfIsChosen()
    {
        const QByteArray markOf = "<w:rPr><w:moveFrom" + rev(20) + "/></w:rPr>", markTo = "<w:rPr><w:moveTo" + rev(21) + "/></w:rPr>";
        const QByteArray body = para(moveFromOf("move1", 1, "moved text"), markOf) + para(run("keep"), "<w:jc w:val=\"center\"/>") + para(moveToOf("move1", 5, "moved text"), markTo);
        for (const bool accept : {true, false}) {
            for (const bool fromHalf : {true, false}) {
                auto doc = open(makeDocx(body));
                QVERIFY(doc);
                QVector<Revision::Kind> kinds;
                for (const Revision &r : revisionsIn(doc->story())) kinds << r.kind;
                QCOMPARE(kinds, (QVector<Revision::Kind>{Revision::MovedFrom, Revision::MarkDeleted, Revision::MovedTo, Revision::MarkInserted}));
                QVector<Revision> which;
                for (const Revision &r : revisionsIn(doc->story()))
                    if (r.kind == (fromHalf ? Revision::MovedFrom : Revision::MovedTo)) which << r;
                QCOMPARE(which.size(), 1);
                // The two halves and the two marks: all four, whichever half was asked for.
                QCOMPARE(resolveRevisions(*doc, doc->story(), which, accept), 4);
                QCOMPARE(revisionCount(doc->story()), 0);
                QCOMPARE(textWithDeletions(*doc), accept ? QStringLiteral("keep\nmoved text") : QStringLiteral("moved text\nkeep"));
                QCOMPARE(doc->story()->findBlockByNumber(accept ? 0 : 1).blockFormat().alignment(), Qt::AlignHCenter);   // ("keep" keeps its own look)
                // Nothing of the move is left in the file: no mark, no range.
                const QByteArray saved = documentXml(doc->toDocx());
                for (const char *left : {"<w:moveFrom", "<w:moveTo", "RangeStart", "RangeEnd"}) QVERIFY2(!saved.contains(left), saved.constData());
                QVERIFY(doc->undo());
                QCOMPARE(revisionCount(doc->story()), 4);
                QVERIFY(!doc->canUndo());
            }
        }
    }

    void twoMovesAreEachPairedByTheirOwnNameAndAreWrittenBackPaired()
    {
        const QByteArray body = para(moveFromOf("mA", 1, "AA")) + para(moveFromOf("mB", 5, "BB")) + para(moveToOf("mB", 9, "BB")) + para(moveToOf("mA", 13, "AA"));
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        QVector<Revision> which;
        for (const Revision &r : revisionsIn(doc->story()))
            if (r.kind == Revision::MovedTo && r.id == QLatin1String("10")) which << r;   // (B's other half)
        QCOMPARE(which.size(), 1);
        QCOMPARE(resolveRevisions(*doc, doc->story(), which, true), 2);
        QCOMPARE(revisionCount(doc->story()), 2);
        const QByteArray saved = documentXml(doc->toDocx());
        QCOMPARE(saved.count("<w:moveFromRangeStart"), 1);
        QCOMPARE(saved.count("<w:moveToRangeStart"), 1);
        QCOMPARE(saved.count("w:name=\"mA\""), 2);
        QVERIFY(!saved.contains("w:name=\"mB\""));
        // And what is left is still a pair that reads back as one.
        auto again = open(doc->toDocx());
        QVERIFY(again);
        QVector<Revision> left;
        for (const Revision &r : revisionsIn(again->story())) left << r;
        QCOMPARE(left.size(), 2);
        QCOMPARE(resolveRevisions(*again, again->story(), {left[0]}, false), 2);
        QCOMPARE(revisionCount(again->story()), 0);
    }

    void moveNamesThatAreHostileAreHandledAndNothingIsLeftInTheFile()
    {
        // A name that two halves have joins nothing: the half asked for is the only one resolved.
        {
            auto doc = open(makeDocx(para(run("a ") + moveFromOf("dup", 1, "x")) + para(run("b ") + moveFromOf("dup", 5, "y")) + para(moveToOf("dup", 9, "x"))));
            QVERIFY(doc);
            QVector<Revision> which;
            for (const Revision &r : revisionsIn(doc->story()))
                if (r.kind == Revision::MovedTo) which << r;
            QCOMPARE(resolveRevisions(*doc, doc->story(), which, true), 1);
            QCOMPARE(revisionCount(doc->story()), 2);
        }
        // A half with no partner is a change of its own, both ways, and leaves its range marks out of the file.
        for (const bool accept : {true, false}) {
            auto doc = open(makeDocx(para(moveFromOf("only", 1, "x") + run(" tail")) + para(moveToOf("lonely", 5, "z") + run(" end"))));
            QVERIFY(doc);
            QCOMPARE(acceptAllOrReject(*doc, accept), 2);
            QCOMPARE(textWithDeletions(*doc), accept ? QStringLiteral(" tail\nz end") : QStringLiteral("x tail\n end"));
            const QByteArray saved = documentXml(doc->toDocx());
            for (const char *left : {"<w:moveFrom", "<w:moveTo", "RangeStart", "RangeEnd"}) QVERIFY2(!saved.contains(left), saved.constData());
        }
        // A move inside a move, and a name that is empty or has odd characters.
        {
            const QByteArray nested = "<w:moveFromRangeStart w:id=\"1\" w:name=\"a\"/><w:moveFrom" + rev(2) + "><w:moveFrom" + rev(3) + "><w:r><w:delText>in</w:delText></w:r></w:moveFrom></w:moveFrom><w:moveFromRangeEnd w:id=\"1\"/>";
            auto doc = open(makeDocx(para(nested) + para(moveToOf("a", 5, "in")) + para(moveToOf("", 9, "q") + moveFromOf("&lt;&amp;&gt;", 13, "r"))));
            QVERIFY(doc);
            QVERIFY(acceptAll(*doc) > 0);
            QCOMPARE(revisionCount(doc->story()), 0);
            QVERIFY(!documentXml(doc->toDocx()).contains("<w:moveFrom"));
        }
    }

    void movesInAHeaderAndANoteArePairedAndAMoveAcrossStoriesIsNot()
    {
        StoryParts p;
        p.body = para(moveFromOf("far", 1, "X"));
        p.header = para(run("h ") + moveFromOf("h1", 10, "x")) + para(moveToOf("h1", 14, "x"));
        p.footnote = para(run("n ") + moveFromOf("n1", 20, "y")) + para(moveToOf("n1", 24, "y"));
        p.footer = para(moveToOf("far", 30, "X"));
        const QByteArray file = makeDocxWithStories(p);
        auto doc = open(file);
        QVERIFY(doc);
        QVector<StoryRevision> all = documentRevisions(*doc), toHalves;
        QCOMPARE(all.size(), 6);
        for (const StoryRevision &r : all)
            if (r.revision.kind == Revision::MovedTo && r.container != QLatin1String("footer:1:0")) toHalves << r;
        QCOMPARE(toHalves.size(), 2);   // (the header's and the note's)
        QCOMPARE(resolveDocumentRevisions(*doc, toHalves, true), 4);
        QCOMPARE(documentRevisionCount(*doc), 2);
        const QByteArray saved = doc->toDocx();
        for (const char *part : {"/word/header1.xml", "/word/footnotes.xml"})
            for (const char *left : {"<w:moveFrom", "<w:moveTo", "RangeStart", "RangeEnd"}) QVERIFY2(!partOf(saved, part).contains(left), part);
        QVERIFY(doc->undo());
        QVERIFY(!doc->canUndo());
        QCOMPARE(documentRevisionCount(*doc), 6);
        // The halves of "far" are in two stories: each is a change of its own.
        QVector<StoryRevision> far;
        for (const StoryRevision &r : documentRevisions(*doc))
            if (r.container == QLatin1String("footer:1:0")) far << r;
        QCOMPARE(far.size(), 1);
        QCOMPARE(resolveDocumentRevisions(*doc, far, true), 1);
        QCOMPARE(documentRevisionCount(*doc), 5);
    }

    void acceptingThousandsOfMovesIsOnePassOverTheParagraphs()
    {
        const int moves = 1500;
        QByteArray body;
        for (int i = 0; i < moves; ++i) body += para(moveFromOf(("m" + QByteArray::number(i)).constData(), 10 + i * 4, "x"), "<w:jc w:val=\"left\"/>");
        for (int i = moves - 1; i >= 0; --i) body += para(moveToOf(("m" + QByteArray::number(i)).constData(), 10 + i * 4 + 2000000, "x"));
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        const int paragraphs = int(doc->story()->blockCount());
        QCOMPARE(revisionCount(doc->story()), 2 * moves);
        const qint64 before = revisionBlocksScannedForTest();
        QCOMPARE(acceptAll(*doc), 2 * moves);
        // The paragraphs looked through do not grow with the square of the moves: a few passes, not one for each move.
        QVERIFY2(revisionBlocksScannedForTest() - before < qint64(paragraphs) * 12, qPrintable(QString::number(revisionBlocksScannedForTest() - before)));
        QCOMPARE(revisionCount(doc->story()), 0);
        QCOMPARE(int(doc->story()->blockCount()), 2 * moves);   // (these paragraphs have no marks that moved: they stay)
    }

    // ---------------------------------------------------------------- Round B2: tables
    void aTablesInsertedAndDeletedRowsAreListedAndAcceptedOrRejectedAsRows()
    {
        const QByteArray body = tableOf({{QByteArray(), {cellOf({}, para(run("a1"))), cellOf({}, para(run("a2")))}},
                                         {revTag("ins", 60), {cellOf({}, para(inserted(70, "b1"))), cellOf({}, para(inserted(71, "b2")))}},
                                         {revTag("del", 61, "Bob"), {cellOf({}, para(deleted(72, "c1"))), cellOf({}, para(deleted(73, "c2")))}}}, 2);
        const QByteArray file = makeDocx(body);
        {
            auto doc = open(file);
            QVERIFY(doc);
            QVector<Revision::Kind> kinds;
            QStringList authors;
            for (const Revision &r : revisionsIn(doc->story())) {
                if (r.inTable()) { kinds << r.kind; authors << r.author; }
            }
            QCOMPARE(kinds, (QVector<Revision::Kind>{Revision::RowInserted, Revision::RowDeleted}));
            QCOMPARE(authors, (QStringList{"Ann", "Bob"}));
            QCOMPARE(revisionCount(doc->story()), 4);   // (the two rows, and the runs of text that were written by other people than the row's)
            // The pane's model says what each is.
            QStringList summaries;
            for (const auto &c : reviewChanges(*doc).changes)
                if (c.summary.contains(QStringLiteral("row"))) summaries << c.summary;
            QCOMPARE(summaries, (QStringList{"Inserted row", "Deleted row"}));
        }
        // Accept All: the inserted row stays, its mark gone; the deleted row goes with its words.
        {
            auto doc = open(file);
            QVERIFY(doc);
            QCOMPARE(acceptAll(*doc), 4);
            QCOMPARE(revisionCount(doc->story()), 0);
            const QByteArray saved = documentXml(doc->toDocx());
            QCOMPARE(count(saved, "<w:tr>") + count(saved, "<w:tr "), 2);
            QVERIFY2(saved.contains("b1") && saved.contains("b2") && !saved.contains("c1") && !saved.contains("<w:ins ") && !saved.contains("<w:del "), saved.constData());
            QVERIFY(doc->undo());
            QVERIFY(!doc->canUndo());
            QCOMPARE(revisionCount(doc->story()), 4);
        }
        // Reject All: the inserted row goes, the deleted one stays, its mark gone.
        {
            auto doc = open(file);
            QVERIFY(doc);
            QCOMPARE(rejectAll(*doc), 4);
            QCOMPARE(revisionCount(doc->story()), 0);
            const QByteArray saved = documentXml(doc->toDocx());
            QCOMPARE(count(saved, "<w:tr>") + count(saved, "<w:tr "), 2);
            QVERIFY2(!saved.contains("b1") && saved.contains("c1") && saved.contains("c2") && !saved.contains("<w:ins ") && !saved.contains("<w:del "), saved.constData());
            QVERIFY(doc->undo());
            QVERIFY(!doc->canUndo());
        }
        // One row alone, from the list: its own change and no other.
        {
            auto doc = open(file);
            QVERIFY(doc);
            QVector<Revision> one;
            for (const Revision &r : revisionsIn(doc->story()))
                if (r.kind == Revision::RowDeleted) one << r;
            QCOMPARE(resolveRevisions(*doc, doc->story(), one, false), 1);
            QCOMPARE(revisionCount(doc->story()), 3);
            QVERIFY(!documentXml(doc->toDocx()).contains("<w:del w:id=\"61\""));
            QVERIFY(documentXml(doc->toDocx()).contains("<w:ins w:id=\"60\""));
        }
    }

    void aTablesInsertedDeletedAndMergedCellsAreResolved()
    {
        const QByteArray merged = tableOf({{QByteArray(), {cellOf("<w:vMerge w:val=\"restart\"/>" + revTag("cellMerge", 80).replace("/>", " w:vMerge=\"rest\"/>"), para(run("m1"))), cellOf({}, para(run("x")))}},
                                           {QByteArray(), {cellOf("<w:vMerge/>" + revTag("cellMerge", 81).replace("/>", " w:vMerge=\"cont\"/>"), para(run(""))), cellOf({}, para(run("y")))}}}, 2);
        for (const bool accept : {true, false}) {
            auto doc = open(makeDocx(merged));
            QVERIFY(doc);
            QVector<Revision::Kind> kinds;
            for (const Revision &r : revisionsIn(doc->story())) kinds << r.kind;
            QCOMPARE(kinds, (QVector<Revision::Kind>{Revision::CellMerged, Revision::CellMerged}));
            QCOMPARE(acceptAllOrReject(*doc, accept), 2);
            const QByteArray saved = documentXml(doc->toDocx());
            QVERIFY2(!saved.contains("cellMerge"), saved.constData());
            QCOMPARE(count(saved, "<w:vMerge"), accept ? 2 : 0);   // (rejected: the cells are not joined, as they were)
        }
        // A cell a person deleted goes when that is accepted; one a person inserted goes when that is rejected; else the mark is all that goes.
        const QByteArray cells = tableOf({{QByteArray(), {cellOf({}, para(run("p"))), cellOf(revTag("cellDel", 82), para(deleted(90, "q"))), cellOf(revTag("cellIns", 83), para(inserted(91, "r")))}}}, 3);
        struct Case { bool accept; int cellsLeft; bool q, r; };
        for (const Case c : {Case{true, 2, false, true}, Case{false, 2, true, false}}) {
            auto doc = open(makeDocx(cells));
            QVERIFY(doc);
            QCOMPARE(acceptAllOrReject(*doc, c.accept), 4);   // (the two cells and the two runs of text)
            QCOMPARE(revisionCount(doc->story()), 0);
            const QByteArray saved = documentXml(doc->toDocx());
            QVERIFY2(!saved.contains("cellDel") && !saved.contains("cellIns"), saved.constData());
            QCOMPARE(count(saved, "<w:tc>"), c.cellsLeft);
            QCOMPARE(saved.contains(">q<"), c.q);
            QCOMPARE(saved.contains(">r<"), c.r);
            QVERIFY(doc->undo());
            QVERIFY(!doc->canUndo());
        }
    }

    void changesOfTheLookOfATableARowAndACellAreResolvedByKeepingOrGivingBackTheOldOnes()
    {
        const QByteArray tblChange = "<w:tblPrChange" + rev(100) + "><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr></w:tblPrChange>";
        const QByteArray trChange = "<w:cantSplit/><w:trPrChange" + rev(101, "Bob") + "><w:trPr/></w:trPrChange>";
        const QByteArray tcChange = "<w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"FFFF00\"/><w:tcPrChange" + rev(102) + "><w:tcPr/></w:tcPrChange>";
        const QByteArray body = tableOf({{trChange, {cellOf(tcChange, para(run("one"))), cellOf({}, para(run("two")))}}}, 2, "<w:tblW w:w=\"5000\" w:type=\"dxa\"/>" + tblChange);
        {
            auto doc = open(makeDocx(body));
            QVERIFY(doc);
            QVector<Revision::Kind> kinds;
            for (const Revision &r : revisionsIn(doc->story())) kinds << r.kind;
            QCOMPARE(kinds, (QVector<Revision::Kind>{Revision::TableFormat, Revision::RowFormat}));   // (the cell's is the table's: the same person)
            QCOMPARE(rejectAll(*doc), 2);
            const QByteArray saved = documentXml(doc->toDocx());
            QVERIFY2(!saved.contains("Change") && !saved.contains("cantSplit") && !saved.contains("FFFF00") && !saved.contains("w:w=\"5000\"") && saved.contains("w:type=\"auto\""), saved.constData());
            QVERIFY(doc->undo());
            QVERIFY(!doc->canUndo());
            QVERIFY(documentXml(doc->toDocx()).contains("tblPrChange"));
        }
        {
            auto doc = open(makeDocx(body));
            QVERIFY(doc);
            QCOMPARE(acceptAll(*doc), 2);
            const QByteArray saved = documentXml(doc->toDocx());
            QVERIFY2(!saved.contains("Change") && saved.contains("<w:cantSplit/>") && saved.contains("FFFF00") && saved.contains("w:w=\"5000\""), saved.constData());
        }
    }

    // What the reference program writes when the look of a table changes while changes are tracked: one record on the table, its grid, each row, and each cell, all one change in its list. The saved
    // forms below are those of its samples (a column inserted, a table style, a cell's shading, and a row's height). Accept and Reject each do the one change in one step.
    void aChangeOfATablesLookAsAnotherProgramWritesItIsOneChangeInTheListAndOneStepToResolve()
    {
        const QByteArray tw = "<w:tcW w:w=\"4680\" w:type=\"dxa\"/>", shdAuto = "<w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"auto\"/>", autoWidth = "<w:tblW w:w=\"0\" w:type=\"auto\"/>";
        struct Sample {
            const char *name;
            QByteArray body;
            QByteArray acceptedHas, rejectedHas;   // what the table has once the change is accepted, and once it is rejected
            int columns;
        };
        const QVector<Sample> samples = {
            {"column inserted", refPropTable("<w:tblW w:w=\"14040\" w:type=\"dxa\"/>", autoWidth, 3,
                 {{{}, {{shdAuto, tw + shdAuto, "R1C1"}, {{}, tw, ""}, {shdAuto, tw + shdAuto, "R1C2"}}}, {{}, {{shdAuto, tw + shdAuto, "R2C1"}, {{}, tw, ""}, {shdAuto, tw + shdAuto, "R2C2"}}}}),
             "w:w=\"14040\"", "w:type=\"auto\"", 3},
            {"table style", refPropTable("<w:tblStyle w:val=\"GridTable4-Accent1\"/>" + autoWidth, autoWidth, 2,
                 {{{}, {{{}, tw + shdAuto, "R1C1"}, {{}, tw + shdAuto, "R1C2"}}}, {{}, {{{}, tw + shdAuto, "R2C1"}, {{}, tw + shdAuto, "R2C2"}}}}),
             "GridTable4-Accent1", "w:type=\"auto\"", 2},
            {"cell shaded", refPropTable(autoWidth, autoWidth, 2,
                 {{{}, {{"<w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"FF0000\"/>", tw + shdAuto, "R1C1"}, {shdAuto, tw + shdAuto, "R1C2"}}}, {{}, {{shdAuto, {}, "R2C1"}, {shdAuto, {}, "R2C2"}}, false}}),
             "FF0000", "w:fill=\"auto\"", 2},
            {"row height", refPropTable(autoWidth, autoWidth, 2,
                 {{"<w:trHeight w:val=\"1200\"/>", {{shdAuto, tw + shdAuto, "R1C1"}, {shdAuto, tw + shdAuto, "R1C2"}}}, {{}, {{shdAuto, {}, "R2C1"}, {shdAuto, {}, "R2C2"}}, false}}),
             "w:val=\"1200\"", "w:type=\"auto\"", 2},   // (no record has the old height, so a row the change touched has none once it is rejected, as the reference's rejected file has it)
        };
        for (const Sample &sample : samples) {
            for (const bool accept : {true, false}) {
                auto doc = open(makeDocx(sample.body));
                QVERIFY2(doc, sample.name);
                const QVector<Revision> list = revisionsIn(doc->story());
                QVERIFY2(list.size() == 1 && list[0].kind == Revision::TableFormat, sample.name);
                QCOMPARE(documentRevisionCount(*doc), 1);
                // One change, one step: resolved as the one change of the list.
                QCOMPARE(resolveRevisions(*doc, doc->story(), list, accept), 1);
                const QByteArray saved = documentXml(doc->toDocx());
                QVERIFY2(!saved.contains("Change"), sample.name);
                QVERIFY2(saved.contains(accept ? sample.acceptedHas : sample.rejectedHas), sample.name);
                if (QByteArray(sample.name) == "row height") QCOMPARE(saved.contains("trHeight"), accept);
                const QVector<SavedTable> tables = savedTables(saved);
                QVERIFY2(tables.size() == 1 && tables[0].columns == sample.columns && tables[0].valid(), sample.name);
                QCOMPARE(documentRevisionCount(*doc), 0);
                QVERIFY(doc->undo());
                QVERIFY(!doc->canUndo());
                QCOMPARE(documentRevisionCount(*doc), 1);
                QVERIFY(documentXml(doc->toDocx()).contains("tblPrChange"));
                QVERIFY(open(doc->toDocx()));
            }
        }
        // Rejecting a cell's shading gives the old shading back, and nothing else of the table changes.
        {
            auto doc = open(makeDocx(samples[2].body));
            QCOMPARE(rejectAll(*doc), 1);
            QVERIFY(!documentXml(doc->toDocx()).contains("FF0000"));
        }
    }

    // A record of a row or a cell that another person made is a change of its own: only the same person's records go into the table's.
    void aRecordOfAnotherPersonInATableWithAChangeOfItsLookIsListedApart()
    {
        const QByteArray tw = "<w:tcW w:w=\"4680\" w:type=\"dxa\"/>", shdAuto = "<w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"auto\"/>";
        QByteArray body = refPropTable("<w:tblW w:w=\"0\" w:type=\"auto\"/>", "<w:tblW w:w=\"0\" w:type=\"auto\"/>", 2,
                                       {{{}, {{"<w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"FF0000\"/>", tw + shdAuto, "R1C1"}, {shdAuto, tw + shdAuto, "R1C2"}}}});
        body.replace("<w:tcPrChange w:id=\"3\" w:author=\"Ann\"", "<w:tcPrChange w:id=\"3\" w:author=\"Bob\"");
        for (const bool accept : {true, false}) {
            auto doc = open(makeDocx(body));
            QVERIFY(doc);
            QStringList who;
            for (const Revision &r : revisionsIn(doc->story())) who << QString::number(int(r.kind)) + r.author;
            QCOMPARE(who, (QStringList{QString::number(int(Revision::TableFormat)) + "Ann", QString::number(int(Revision::CellFormat)) + "Bob"}));
            QCOMPARE(acceptAllOrReject(*doc, accept), 2);
            QVERIFY(!documentXml(doc->toDocx()).contains("Change"));
        }
    }

    // The records of 20,000 cells: each start is read once while the story is looked through again and again (the memory of what was read holds a whole table), and the change is settled as one.
    void aTableOf20000CellsWithARecordOnEachIsReadOnceAndSettledAsOneChange()
    {
        const QByteArray tw = "<w:tcW w:w=\"4680\" w:type=\"dxa\"/>", shdAuto = "<w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"auto\"/>", autoWidth = "<w:tblW w:w=\"0\" w:type=\"auto\"/>";
        const int rows = 10000;
        QVector<RefPropRow> many;
        for (int i = 0; i < rows; ++i) many.push_back({{}, {{shdAuto, tw + shdAuto, "a"}, {shdAuto, tw + shdAuto, "b"}}});
        auto doc = open(makeDocx(refPropTable(autoWidth, autoWidth, 2, many)));
        QVERIFY(doc);
        qint64 before = tableRecordParsesForTest();
        QCOMPARE(revisionCount(doc->story()), 1);
        const qint64 first = tableRecordParsesForTest() - before;
        QVERIFY2(first <= 1 + 3 * rows, qPrintable(QString::number(first)));
        before = tableRecordParsesForTest();
        for (int i = 0; i < 3; ++i) QCOMPARE(revisionCount(doc->story()), 1);
        QVERIFY2(tableRecordParsesForTest() - before == 0, qPrintable(QString::number(tableRecordParsesForTest() - before)));
        before = tableRecordParsesForTest();
        QCOMPARE(rejectAll(*doc), 1);
        QVERIFY2(tableRecordParsesForTest() - before <= 1 + 3 * rows, qPrintable(QString::number(tableRecordParsesForTest() - before)));
    }

    // A table with a record on each of its many cells is one change, found and resolved with the table's start read once, and a table with a very long start is not looked into for it.
    void aTableWithARecordOnEachOfManyCellsIsOneChangeAndCostsNoMoreThanItsRecords()
    {
        const QByteArray tw = "<w:tcW w:w=\"4680\" w:type=\"dxa\"/>", shdAuto = "<w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"auto\"/>", autoWidth = "<w:tblW w:w=\"0\" w:type=\"auto\"/>";
        const int rows = 400;
        QVector<RefPropRow> many;
        for (int i = 0; i < rows; ++i) many.push_back({{}, {{shdAuto, tw + shdAuto, "a"}, {shdAuto, tw + shdAuto, "b"}}});
        const QByteArray big = refPropTable(autoWidth, autoWidth, 2, many);
        auto doc = open(makeDocx(big));
        QVERIFY(doc);
        const qint64 before = tableRecordParsesForTest();
        QCOMPARE(revisionCount(doc->story()), 1);
        // (the table's start once, each row's and each cell's start once at most: 1 + rows + 2 * rows)
        QVERIFY(tableRecordParsesForTest() - before <= 1 + 3 * rows);
        QCOMPARE(rejectAll(*doc), 1);
        QVERIFY(!documentXml(doc->toDocx()).contains("Change"));
        QVERIFY(open(doc->toDocx()));
        // A start too long to look into for the records of its rows and cells: they are listed as they were.
        const QByteArray longStart = "<w:tblCaption w:val=\"" + QByteArray(20000, 'x') + "\"/>";
        auto apart = open(makeDocx(refPropTable(autoWidth + longStart, autoWidth, 2, {{{}, {{shdAuto, tw + shdAuto, "a"}, {shdAuto, tw + shdAuto, "b"}}}})));
        QVERIFY(apart);
        QCOMPARE(revisionCount(apart->story()), 5);   // (the table's two records, the row's, and the two cells')
        QCOMPARE(rejectAll(*apart), 5);
    }

    void aTablesRecordsWithHostileValuesAreResolvedWithoutHarm()
    {
        const QByteArray longName(3000, 'x');
        QByteArray row1 = "<w:ins w:id=\"1\" w:author=\"" + longName + "\" w:date=\"not a date\"/><w:ins w:id=\"1\" w:author=\"Ann\" w:date=\"9999-99-99T99:99:99Z\"/><w:del w:id=\"-5\"/>";
        const QByteArray body = tableOf({{row1, {cellOf(revTag("cellDel", 5) + revTag("cellDel", 5) + revTag("cellIns", 6), para(run("one")))}},
                                         {revTag("ins", 7), {cellOf({}, para(run("two")))}}}, 1);
        for (const bool accept : {true, false}) {
            auto doc = open(makeDocx(body));
            QVERIFY(doc);
            QVERIFY(revisionsIn(doc->story()).size() >= 4);
            acceptAllOrReject(*doc, accept);
            QVERIFY(doc->toDocx().size() > 0);
            QVERIFY(open(doc->toDocx()));
        }
        // A table with thousands of inserted rows is resolved in a few passes, not one for each row.
        const int rows = 1500;
        QVector<TableRow> many;
        many.push_back({QByteArray(), {cellOf({}, para(run("head")))}});
        for (int i = 0; i < rows; ++i) many.push_back({revTag("ins", 1000 + i), {cellOf({}, para(inserted(5000 + i, "r")))}});
        const QByteArray big = makeDocx(tableOf(many, 1));
        for (const bool accept : {true, false}) {
            auto doc = open(big);
            QVERIFY(doc);
            const qint64 before = revisionBlocksScannedForTest();
            QCOMPARE(acceptAllOrReject(*doc, accept), rows);   // (a row with its words is one change)
            QVERIFY2(revisionBlocksScannedForTest() - before < qint64(rows) * 40, qPrintable(QString::number(revisionBlocksScannedForTest() - before)));
            const QByteArray saved = documentXml(doc->toDocx());
            QCOMPARE(count(saved, "<w:tr>") + count(saved, "<w:tr "), accept ? rows + 1 : 1);
        }
    }

    // ---------------------------------------------------------------- Round B2 review fixes: the changes of tables
    void cellsAndRowsOfOneTableAreResolvedByTheirPlacesNotByPlacesThatWentStale()
    {
        // Four rows of three cells: one cell and one row carry a change, in the same row or in different rows, the cell before the row or after it.
        struct Case { int cellRow, rowGone; };
        for (const Case c : {Case{0, 2}, Case{2, 0}, Case{1, 1}, Case{0, 3}, Case{3, 0}, Case{1, 2}, Case{2, 1}}) {
            for (const bool accept : {true, false}) {
                QVector<TableRow> rows;
                QVector<QStringList> expected;
                for (int r = 0; r < 4; ++r) {
                    TableRow row;
                    if (r == c.rowGone) row.props = revTag(accept ? "del" : "ins", 60 + r);
                    QStringList kept;
                    for (int k = 0; k < 3; ++k) {
                        const QByteArray name = QByteArray(1, char('a' + r)) + char('1' + k);
                        const bool marked = r == c.cellRow && k == 1, goes = marked || r == c.rowGone;
                        const QByteArray content = para(run(name.constData()));   // (words that stay until the row or cell goes: a stale place would cut the wrong ones)
                        row.cells.push_back(cellOf(marked ? revTag(accept ? "cellDel" : "cellIns", 80 + r) : QByteArray(), content));
                        if (!goes) kept << QString::fromLatin1(name);
                    }
                    rows.push_back(row);
                    if (r != c.rowGone) expected.push_back(kept);
                }
                auto doc = open(makeDocx(tableOf(rows, 3)));
                QVERIFY(doc);
                acceptAllOrReject(*doc, accept);
                const QByteArray saved = documentXml(doc->toDocx());
                const QVector<SavedTable> tables = savedTables(saved);
                const QString where = QStringLiteral("cell in row %1, row %2 gone, accept %3").arg(c.cellRow).arg(c.rowGone).arg(accept);
                QVERIFY2(tables.size() == 1, qPrintable(where));
                QVERIFY2(tables[0].rows == expected, qPrintable(where));
                QVERIFY2(tables[0].columns == 3 && tables[0].valid(), qPrintable(where));
                QVERIFY2(!saved.contains("<w:ins ") && !saved.contains("<w:del ") && !saved.contains("cellDel") && !saved.contains("cellIns"), qPrintable(where));
                QCOMPARE(revisionCount(doc->story()), 0);
            }
        }
    }

    void changesThatCannotBeTakenOutAreKeptCountedAndNothingIsLeftForASecondRun()
    {
        const QByteArray other = QByteArray();
        for (const bool accept : {true, false}) {
            const char *mark = accept ? "cellDel" : "cellIns";
            auto words = [&](int id, const char *t) { return para(accept ? deleted(id, t) : inserted(id, t)); };
            // A cell joined with the one below it (the mark on the first of them, or on the one that is joined)
            for (const bool onFirst : {true, false}) {
                const QByteArray body = tableOf({{other, {cellOf("<w:vMerge w:val=\"restart\"/>" + (onFirst ? revTag(mark, 80) : QByteArray()), words(90, "m1")), cellOf({}, para(run("x")))}},
                                                 {other, {cellOf("<w:vMerge/>" + (onFirst ? QByteArray() : revTag(mark, 81)), words(91, "m2")), cellOf({}, para(run("y")))}},
                                                 {other, {cellOf({}, para(run("p"))), cellOf({}, para(run("q")))}}}, 2);
                auto doc = open(makeDocx(body));
                QVERIFY(doc);
                int kept = 0;
                const int done = acceptAllOrRejectKept(*doc, accept, &kept);
                QCOMPARE(kept, 1);
                QVERIFY(done >= 2);
                const QByteArray saved = documentXml(doc->toDocx());
                const QVector<SavedTable> tables = savedTables(saved);
                QCOMPARE(tables.size(), 1);
                QCOMPARE(tables[0].rows.size(), 3);
                QVERIFY(tables[0].valid());
                QVERIFY(tables[0].rows[0].size() == 2 && tables[0].rows[1].size() == 2 && tables[0].rows[2] == (QStringList{"p", "q"}));
                QCOMPARE(tables[0].rows[0][1], QStringLiteral("x"));
                QVERIFY(!saved.contains("cellDel") && !saved.contains("cellIns"));
                QCOMPARE(documentRevisionCount(*doc), 0);
                int again = -1;
                QCOMPARE(acceptAllOrRejectKept(*doc, accept, &again), 0);
                QCOMPARE(again, 0);
            }
            // A row written with the mark on every one of its cells is the row's change.
            {
                const QByteArray body = tableOf({{other, {cellOf({}, para(run("a1"))), cellOf({}, para(run("a2"))), cellOf({}, para(run("a3")))}},
                                                 {other, {cellOf(revTag(mark, 82), words(92, "b1")), cellOf(revTag(mark, 83), words(93, "b2")), cellOf(revTag(mark, 84), words(94, "b3"))}},
                                                 {other, {cellOf({}, para(run("c1"))), cellOf({}, para(run("c2"))), cellOf({}, para(run("c3")))}}}, 3);
                auto doc = open(makeDocx(body));
                QVERIFY(doc);
                int kept = -1;
                acceptAllOrRejectKept(*doc, accept, &kept);
                QCOMPARE(kept, 0);
                const QVector<SavedTable> tables = savedTables(documentXml(doc->toDocx()));
                QCOMPARE(tables.size(), 1);
                QCOMPARE(tables[0].rows, (QVector<QStringList>{{"a1", "a2", "a3"}, {"c1", "c2", "c3"}}));
                QVERIFY(tables[0].valid());
                QCOMPARE(documentRevisionCount(*doc), 0);
                int again = -1;
                QCOMPARE(acceptAllOrRejectKept(*doc, accept, &again), 0);
            }
            // A table of one cell, which carries the mark: it is the table's only row, so the table goes.
            {
                auto doc = open(makeDocx(tableOf({{other, {cellOf(revTag(mark, 85), words(95, "only"))}}}, 1)));
                QVERIFY(doc);
                int kept = -1;
                acceptAllOrRejectKept(*doc, accept, &kept);
                QCOMPARE(kept, 0);
                const QByteArray saved = documentXml(doc->toDocx());
                QVERIFY2(!saved.contains("<w:tbl>") && !saved.contains("only") && saved.contains("after"), saved.constData());
                QCOMPARE(documentRevisionCount(*doc), 0);
                QVERIFY(open(doc->toDocx()));
            }
        }
    }

    void aGridChangeThatTheRowsCannotFollowIsKeptAndTheTableStaysValid()
    {
        auto withGridChange = [](int oldColumns, int oldWidth) {
            QByteArray t = tableOf({{QByteArray(), {cellOf({}, para(run("a1"))), cellOf({}, para(run("a2"))), cellOf({}, para(run("a3")))}},
                                    {QByteArray(), {cellOf({}, para(run("b1"))), cellOf({}, para(run("b2"))), cellOf({}, para(run("b3")))}}}, 3);
            QByteArray old = "<w:tblGridChange" + rev(110) + "><w:tblGrid>";
            for (int i = 0; i < oldColumns; ++i) old += "<w:gridCol w:w=\"" + QByteArray::number(oldWidth) + "\"/>";
            old += "</w:tblGrid></w:tblGridChange></w:tblGrid>";
            t.replace(t.indexOf("</w:tblGrid>"), 12, old);
            return t;
        };
        // Fewer or more columns than the rows have cells: giving them back would break the table.
        for (const int oldColumns : {2, 4}) {
            auto doc = open(makeDocx(withGridChange(oldColumns, 3000)));
            QVERIFY(doc);
            QCOMPARE(revisionCount(doc->story()), 1);
            int kept = 0;
            QCOMPARE(rejectAll(*doc, &kept), 0);
            QCOMPARE(kept, 1);
            QByteArray saved = documentXml(doc->toDocx());
            QVector<SavedTable> tables = savedTables(saved);
            QCOMPARE(tables.size(), 1);
            QVERIFY2(tables[0].columns == 3 && tables[0].valid(), saved.constData());
            QCOMPARE(tables[0].rows, (QVector<QStringList>{{"a1", "a2", "a3"}, {"b1", "b2", "b3"}}));
            QCOMPARE(revisionCount(doc->story()), 1);   // (the change is still there, to be accepted)
            QCOMPARE(acceptAll(*doc), 1);
            saved = documentXml(doc->toDocx());
            tables = savedTables(saved);
            QVERIFY2(tables[0].columns == 3 && tables[0].valid() && !saved.contains("tblGridChange"), saved.constData());
        }
        // The same number of columns, of other widths: they are given back.
        {
            auto doc = open(makeDocx(withGridChange(3, 1500)));
            QVERIFY(doc);
            int kept = 0;
            QCOMPARE(rejectAll(*doc, &kept), 1);
            QCOMPARE(kept, 0);
            const QByteArray saved = documentXml(doc->toDocx());
            const QVector<SavedTable> tables = savedTables(saved);
            QVERIFY2(tables[0].columns == 3 && tables[0].valid() && !saved.contains("tblGridChange") && saved.contains("w:w=\"1500\""), saved.constData());
        }
    }

    void tableChangesInHeadersFootersAndNotesAreListedAndResolvedLikeTheTextsOwn()
    {
        const QByteArray table = tableOf({{QByteArray(), {cellOf({}, para(run("h1")))}},
                                          {revTag("ins", 60), {cellOf({}, para(inserted(70, "h2")))}},
                                          {revTag("del", 61), {cellOf({}, para(deleted(72, "h3")))}}}, 1);
        struct Where { QByteArray StoryParts::*field; const char *part, *container; };
        for (const Where w : {Where{&StoryParts::header, "/word/header1.xml", "header:1:0"}, Where{&StoryParts::footer, "/word/footer1.xml", "footer:1:0"}}) {
            for (const bool accept : {true, false}) {
                StoryParts p;
                p.body = para(run("body"));
                p.*(w.field) = table;
                auto doc = open(makeDocxWithStories(p));
                QVERIFY(doc);
                QStringList kinds;
                for (const StoryRevision &sr : documentRevisions(*doc))
                    if (sr.revision.inTable()) kinds << sr.container + QLatin1Char(':') + QString::number(int(sr.revision.kind));
                const QString c = QString::fromLatin1(w.container);
                QVERIFY2(kinds == (QStringList{c + QLatin1Char(':') + QString::number(int(Revision::RowInserted)), c + QLatin1Char(':') + QString::number(int(Revision::RowDeleted))}), qPrintable(kinds.join(QLatin1Char(' '))));
                QCOMPARE(documentRevisionCount(*doc), 2);   // (a row with its words is one change)
                QCOMPARE(acceptAllOrReject(*doc, accept), 2);
                QCOMPARE(documentRevisionCount(*doc), 0);
                const QByteArray saved = partXml(doc->toDocx(), w.part);
                const QVector<SavedTable> tables = savedTables(saved);
                QVERIFY2(tables.size() == 1, w.part);
                QCOMPARE(tables[0].rows, (QVector<QStringList>{{"h1"}, {accept ? "h2" : "h3"}}));
                QVERIFY2(!saved.contains("<w:ins ") && !saved.contains("<w:del "), saved.constData());
                QCOMPARE(acceptAllOrReject(*doc, accept), 0);
                QVERIFY(doc->undo());
                QCOMPARE(documentRevisionCount(*doc), 2);
            }
        }
        // A part whose only changes are a cell's and a table's properties is listed too (nothing else in it says there is a change).
        {
            StoryParts p;
            p.body = para(run("body"));
            p.header = tableOf({{QByteArray(), {cellOf({}, para(run("k1"))), cellOf(revTag("cellIns", 80), para(run("k2")))}}}, 2);
            p.footer = tableOf({{QByteArray(), {cellOf({}, para(run("f1")))}}}, 1, "<w:tblW w:w=\"5000\" w:type=\"dxa\"/><w:tblPrChange" + rev(81) + "><w:tblPr/></w:tblPrChange>");
            auto doc = open(makeDocxWithStories(p));
            QVERIFY(doc);
            QStringList found;
            for (const StoryRevision &sr : documentRevisions(*doc)) found << QString::number(int(sr.revision.kind));
            QCOMPARE(found, (QStringList{QString::number(int(Revision::CellInserted)), QString::number(int(Revision::TableFormat))}));
            QCOMPARE(rejectAll(*doc), 2);
            const QByteArray saved = doc->toDocx();
            QCOMPARE(savedTables(partXml(saved, "/word/header1.xml"))[0].rows, (QVector<QStringList>{{"k1"}}));
            QVERIFY(!partXml(saved, "/word/footer1.xml").contains("tblPrChange"));
        }
    }

    // ---------------------------------------------------------------- Round B2 review fixes: stepping through and picking changes
    void nextChangeStepsPastAChangeInAHeaderThatNoPageUsesAndTheChangeCanStillBeAccepted()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        StoryParts p;
        p.body = para(run("plain text"));
        p.header = para(inserted(33, "evenhead"));
        p.headerType = "even";   // (the document does not turn on different odd and even pages: no page uses it)
        p.footer = para(inserted(37, "foot") + inserted(38, "more"));
        w.setDocument(open(makeDocxWithStories(p)), QString());
        write::WriteDoc *doc = w.document();
        QVERIFY(doc);
        QCOMPARE(documentRevisionCount(*doc), 3);
        QTextCursor start(doc->story());
        start.setPosition(0);
        w.view()->setCursor(start);
        // Next Change: the header's (which no page shows), then the footer's two. The step past the first is not stuck.
        w.act(QStringLiteral("review.nextChange"))->trigger();
        QVERIFY(!w.view()->inHeaderFooter());
        w.act(QStringLiteral("review.nextChange"))->trigger();
        QTRY_VERIFY(w.view()->inHeaderFooter());
        QCOMPARE(w.view()->cursor().document(), doc->headerFooterStory(0, true, 0));
        QCOMPARE(revisionAt(w.view()->cursor().document(), w.view()->cursor().position())->id, QStringLiteral("37"));
        w.act(QStringLiteral("review.nextChange"))->trigger();
        QCOMPARE(revisionAt(w.view()->cursor().document(), w.view()->cursor().position())->id, QStringLiteral("38"));
        // Previous Change goes back to the footer's first, then to the header's that is not shown, and Accept acts on that one.
        w.act(QStringLiteral("review.previousChange"))->trigger();
        w.act(QStringLiteral("review.previousChange"))->trigger();
        QCOMPARE(documentRevisionCount(*doc), 3);
        w.act(QStringLiteral("review.accept"))->trigger();
        QCOMPARE(documentRevisionCount(*doc), 2);
        QVERIFY(!partOf(doc->toDocx(), "/word/header1.xml").contains("<w:ins "));
        QVERIFY(partOf(doc->toDocx(), "/word/footer1.xml").contains("<w:ins "));
    }

    void nextAndPreviousVisitEveryChangeThatBeginsAtTheSamePlace()
    {
        // The records of a table all begin at the table's first paragraph, and so does the text inserted at its start.
        const QByteArray body = tableOf({{revTag("ins", 60), {cellOf(revTag("cellIns", 61), para(inserted(70, "t")))}}}, 1, "<w:tblW w:w=\"5000\" w:type=\"dxa\"/><w:tblPrChange" + rev(100) + "><w:tblPr/></w:tblPrChange>");
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        const QVector<Revision> all = revisionsIn(doc->story());
        QCOMPARE(all.size(), 3);   // (the table's, the row's with its text, and the cell's)
        for (const Revision &r : all) QCOMPARE(r.from, all.first().from);
        QVector<Revision> forward, backward;
        for (std::optional<Revision> r = nextRevision(doc->story(), -1); r && forward.size() < 10; r = nextRevision(doc->story(), *r)) forward << *r;
        QCOMPARE(forward.size(), 3);
        for (std::optional<Revision> r = previousRevision(doc->story(), doc->story()->characterCount()); r && backward.size() < 10; r = previousRevision(doc->story(), *r)) backward << *r;
        QCOMPARE(backward.size(), 3);
        for (int i = 0; i < 3; ++i) QVERIFY(backward[i] == forward[2 - i]);
        QStringList kinds;
        for (const Revision &r : forward) kinds << QString::number(int(r.kind));
        QStringList wanted{QString::number(int(Revision::RowInserted)), QString::number(int(Revision::CellInserted)), QString::number(int(Revision::TableFormat))};
        kinds.sort();
        wanted.sort();
        QCOMPARE(kinds, wanted);
        // Through the document's own walk, which the commands use.
        QVector<QString> seen;
        std::optional<StoryRevision> at = nextDocumentRevision(*doc, doc->story(), -1, true, nullptr);
        while (at && seen.size() < 10) {
            seen << QString::number(int(at->revision.kind));
            at = nextDocumentRevision(*doc, at->story, at->revision.from, true, &*at);
        }
        QCOMPARE(seen.size(), 3);
    }

    void changesThatHaveTheSameIdAreToldApartByTheirPlace()
    {
        // Real files often give every mark the Id 0.
        const QByteArray rows = tableOf({{QByteArray(), {cellOf({}, para(run("head")))}},
                                         {revTag("ins", 0), {cellOf({}, para(run("r1")))}},
                                         {revTag("ins", 0), {cellOf({}, para(run("r2")))}},
                                         {revTag("ins", 0), {cellOf({}, para(run("r3")))}}}, 1);
        {
            auto doc = open(makeDocx(rows));
            QVERIFY(doc);
            QVector<Revision> third;
            for (const Revision &r : revisionsIn(doc->story()))
                if (r.kind == Revision::RowInserted) third = {r};
            QCOMPARE(resolveRevisions(*doc, doc->story(), third, false), 1);
            const QVector<SavedTable> tables = savedTables(documentXml(doc->toDocx()));
            QCOMPARE(tables[0].rows, (QVector<QStringList>{{"head"}, {"r1"}, {"r2"}}));
            QCOMPARE(revisionCount(doc->story()), 2);
        }
        // The same across stories: the third row of a header's table, picked beside a change of the text.
        {
            StoryParts p;
            p.body = rows;
            p.header = rows;
            auto doc = open(makeDocxWithStories(p));
            QVERIFY(doc);
            QVector<StoryRevision> which, bodyRows, headerRows;
            for (const StoryRevision &sr : documentRevisions(*doc))
                if (sr.revision.kind == Revision::RowInserted) (sr.container == QLatin1String("body") ? bodyRows : headerRows) << sr;
            QCOMPARE(bodyRows.size(), 3);
            QCOMPARE(headerRows.size(), 3);
            which << bodyRows[0] << headerRows[2];
            QCOMPARE(resolveDocumentRevisions(*doc, which, false), 2);
            const QByteArray saved = doc->toDocx();
            QCOMPARE(savedTables(documentXml(saved))[0].rows, (QVector<QStringList>{{"head"}, {"r2"}, {"r3"}}));
            QCOMPARE(savedTables(partXml(saved, "/word/header1.xml"))[0].rows, (QVector<QStringList>{{"head"}, {"r1"}, {"r2"}}));
        }
        // A text change in a story after the first, which shares its Id with another, too.
        {
            StoryParts p;
            p.body = para(inserted(0, "A") + inserted(0, "B"));
            p.header = para(inserted(0, "C") + inserted(0, "D"));
            auto doc = open(makeDocxWithStories(p));
            QVERIFY(doc);
            QVector<StoryRevision> which, all = documentRevisions(*doc);
            QCOMPARE(all.size(), 4);
            which << all[0] << all[3];
            QCOMPARE(resolveDocumentRevisions(*doc, which, false), 2);
            QCOMPARE(textWithDeletions(*doc), QStringLiteral("B"));
            QCOMPARE(documentRevisionCount(*doc), 2);
            QVERIFY(partOf(doc->toDocx(), "/word/header1.xml").contains(">C<"));
            QVERIFY(!partOf(doc->toDocx(), "/word/header1.xml").contains(">D<"));
        }
    }

    void theCommandsAndThePaneFollowChangesThatAreOnlyInAHeaderOrANote()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        StoryParts p;
        p.body = para(run("plain text"));
        p.header = para(inserted(33, "headin"));
        p.footnote = para(inserted(35, "notein"));
        w.setDocument(open(makeDocxWithStories(p)), QString());
        write::WriteDoc *doc = w.document();
        QVERIFY(doc);
        w.act(QStringLiteral("review.reviewingPane"))->trigger();
        ReviewPane *pane = w.reviewPane();
        QVERIFY(pane);
        pane->showPage(ReviewPane::Changes);
        pane->refresh();
        QCOMPARE(pane->changeList()->topLevelItemCount(), 2);
        QVERIFY(w.act(QStringLiteral("review.acceptAll"))->isEnabled());
        // The changes of the header and the note are accepted and the text is not touched: the lists and commands follow, with no change of the text's own revision.
        const int revision = doc->story()->revision();
        QCOMPARE(acceptAll(*doc), 2);
        QCOMPARE(doc->story()->revision(), revision);
        w.refreshForTest();
        pane->refresh();
        QVERIFY(!w.act(QStringLiteral("review.acceptAll"))->isEnabled());
        QCOMPARE(pane->changeList()->topLevelItemCount(), 0);
        QVERIFY(doc->undo());
        w.refreshForTest();
        pane->refresh();
        QVERIFY(w.act(QStringLiteral("review.acceptAll"))->isEnabled());
        QCOMPARE(pane->changeList()->topLevelItemCount(), 2);
    }

    // ---------------------------------------------------------------- Round B2 review fixes: headers, moves, and cost
    void aParagraphThatWasDeletedInAHeaderOrFooterIsListedAndResolvedLikeOneInTheText()
    {
        const QByteArray gone = para(deleted(40, "gone"), "<w:rPr><w:del" + rev(41) + "/></w:rPr>");
        for (QByteArray StoryParts::*field : {&StoryParts::header, &StoryParts::footer}) {
            const bool header = field == &StoryParts::header;
            for (const bool accept : {true, false}) {
                StoryParts p;
                p.body = para(run("body"));
                p.*field = gone + para(run("keep"));
                auto doc = open(makeDocxWithStories(p));
                QVERIFY(doc);
                QStringList kinds;
                for (const StoryRevision &sr : documentRevisions(*doc)) kinds << QString::number(int(sr.revision.kind));
                QCOMPARE(kinds, (QStringList{QString::number(int(Revision::Deletion)), QString::number(int(Revision::MarkDeleted))}));
                QCOMPARE(acceptAllOrReject(*doc, accept), 2);
                QCOMPARE(documentRevisionCount(*doc), 0);
                const QByteArray saved = partXml(doc->toDocx(), header ? "/word/header1.xml" : "/word/footer1.xml");
                QVERIFY2(!saved.contains("<w:del") && saved.contains("keep") && saved.contains("gone") == !accept, saved.constData());
                QCOMPARE(count(saved, "<w:p>") + count(saved, "<w:p "), accept ? 1 : 2);
            }
        }
    }

    void aMovesRangeMarksGoWithItEvenWithABookmarkBetweenThem()
    {
        const QByteArray from = "<w:moveFromRangeStart w:id=\"1\" w:name=\"mv\"/><w:bookmarkStart w:id=\"7\" w:name=\"bkA\"/><w:moveFrom" + rev(2) + "><w:r><w:delText>moved</w:delText></w:r></w:moveFrom><w:bookmarkEnd w:id=\"7\"/><w:moveFromRangeEnd w:id=\"1\"/>";
        const QByteArray to = "<w:moveToRangeStart w:id=\"3\" w:name=\"mv\"/><w:bookmarkStart w:id=\"8\" w:name=\"bkB\"/><w:moveTo" + rev(4) + "><w:r><w:t>moved</w:t></w:r></w:moveTo><w:bookmarkEnd w:id=\"8\"/><w:moveToRangeEnd w:id=\"3\"/>";
        for (const bool accept : {true, false}) {
            for (const bool fromHalf : {true, false}) {
                auto doc = open(makeDocx(para(run("keep ") + from) + para(to + run(" tail"))));
                QVERIFY(doc);
                QVector<Revision> which;
                for (const Revision &r : revisionsIn(doc->story()))
                    if (r.kind == (fromHalf ? Revision::MovedFrom : Revision::MovedTo)) which << r;
                QCOMPARE(which.size(), 1);
                QCOMPARE(resolveRevisions(*doc, doc->story(), which, accept), 2);
                const QByteArray saved = documentXml(doc->toDocx());
                for (const char *left : {"<w:moveFrom", "<w:moveTo", "RangeStart", "RangeEnd"}) QVERIFY2(!saved.contains(left), saved.constData());
                QCOMPARE(count(saved, "<w:bookmarkStart"), 2);
                QCOMPARE(count(saved, "<w:bookmarkEnd"), 2);
                QVERIFY(open(doc->toDocx()));
            }
        }
    }

    void aMoveOfThreeParagraphsIsPairedPieceByPiece()
    {
        // One range for each side, and a piece of the move in each of the three paragraphs (each with its paragraph mark moved too).
        const QByteArray markFrom = "<w:rPr><w:moveFrom" + rev(30) + "/></w:rPr>", markTo = "<w:rPr><w:moveTo" + rev(31) + "/></w:rPr>";
        auto fromPiece = [](int id, const char *t) { return "<w:moveFrom" + rev(id) + "><w:r><w:delText>" + QByteArray(t) + "</w:delText></w:r></w:moveFrom>"; };
        auto toPiece = [](int id, const char *t) { return "<w:moveTo" + rev(id) + "><w:r><w:t>" + QByteArray(t) + "</w:t></w:r></w:moveTo>"; };
        const QByteArray body = para("<w:moveFromRangeStart w:id=\"1\" w:name=\"three\"/>" + fromPiece(10, "P1"), markFrom) + para(fromPiece(11, "P2"), markFrom) + para(fromPiece(12, "P3") + "<w:moveFromRangeEnd w:id=\"1\"/>", markFrom) +
                                para(run("keep")) +
                                para("<w:moveToRangeStart w:id=\"2\" w:name=\"three\"/>" + toPiece(20, "P1"), markTo) + para(toPiece(21, "P2"), markTo) + para(toPiece(22, "P3") + "<w:moveToRangeEnd w:id=\"2\"/>", markTo);
        for (const bool accept : {true, false}) {
            for (const bool fromHalf : {true, false}) {
                auto doc = open(makeDocx(body));
                QVERIFY(doc);
                QVector<Revision> which;
                for (const Revision &r : revisionsIn(doc->story()))
                    if (r.kind == (fromHalf ? Revision::MovedFrom : Revision::MovedTo)) { which << r; break; }   // (the first piece only)
                QCOMPARE(which.size(), 1);
                const int done = resolveRevisions(*doc, doc->story(), which, accept);
                QCOMPARE(revisionCount(doc->story()), 0);
                QVERIFY2(done >= 6, qPrintable(QString::number(done)));
                QCOMPARE(textWithDeletions(*doc), accept ? QStringLiteral("keep\nP1\nP2\nP3") : QStringLiteral("P1\nP2\nP3\nkeep"));
                const QByteArray saved = documentXml(doc->toDocx());
                for (const char *left : {"<w:moveFrom", "<w:moveTo", "RangeStart", "RangeEnd"}) QVERIFY2(!saved.contains(left), saved.constData());
            }
        }
    }

    void movePiecesInOneParagraphArePairedWithoutRescanningTheParagraphForEach()
    {
        const int moves = 1500;
        QByteArray from, to;
        for (int i = 0; i < moves; ++i) from += moveFromOf(("m" + QByteArray::number(i)).constData(), 10 + i * 4, "x");
        for (int i = moves - 1; i >= 0; --i) to += moveToOf(("m" + QByteArray::number(i)).constData(), 10 + i * 4 + 2000000, "x");
        auto doc = open(makeDocx(para(from) + para(to)));
        QVERIFY(doc);
        QVector<Revision> which;
        for (const Revision &r : revisionsIn(doc->story()))
            if (r.kind == Revision::MovedFrom) which << r;
        QCOMPARE(which.size(), moves);
        const qint64 before = revisionBlocksScannedForTest();
        QCOMPARE(resolveRevisions(*doc, doc->story(), which, true), 2 * moves);
        // A few passes over the two paragraphs, not one for each piece.
        QVERIFY2(revisionBlocksScannedForTest() - before < 40, qPrintable(QString::number(revisionBlocksScannedForTest() - before)));
        QCOMPARE(revisionCount(doc->story()), 0);
        QVERIFY(!documentXml(doc->toDocx()).contains("RangeStart"));
    }

    void tablesWithNothingMarkedAreNotParsedAndRecordsAreParsedOnce()
    {
        // The borders of a table are named insideH and insideV, and a table of many rows says nothing of changes.
        const QByteArray borders = "<w:tblBorders><w:top w:val=\"single\" w:sz=\"4\"/><w:insideH w:val=\"single\" w:sz=\"4\"/><w:insideV w:val=\"single\" w:sz=\"4\"/></w:tblBorders>";
        QVector<TableRow> rows;
        for (int i = 0; i < 40; ++i) rows.push_back({QByteArray(), {cellOf({}, para(run("c")))}});
        auto plain = open(makeDocx(tableOf(rows, 1, borders)));
        QVERIFY(plain);
        qint64 before = tableRecordParsesForTest();
        QCOMPARE(revisionCount(plain->story()), 0);
        QCOMPARE(tableRecordParsesForTest() - before, qint64(0));
        // Rows that do record changes are parsed once for each different record, and not again while the story is looked through again and again.
        QVector<TableRow> marked;
        for (int i = 0; i < 40; ++i) marked.push_back({"<w:cantSplit/><w:trPrChange" + rev(200 + i) + "><w:trPr/></w:trPrChange>", {cellOf({}, para(run("c")))}});
        auto doc = open(makeDocx(tableOf(marked, 1, borders)));
        QVERIFY(doc);
        QCOMPARE(revisionCount(doc->story()), 40);
        before = tableRecordParsesForTest();
        for (int i = 0; i < 5; ++i) QCOMPARE(revisionCount(doc->story()), 40);
        QCOMPARE(tableRecordParsesForTest() - before, qint64(0));
    }

    void aRecordNestedInItsOwnOldPropertiesIsNotANewChangeAfterReject()
    {
        const QByteArray tbl = "<w:tblW w:w=\"5000\" w:type=\"dxa\"/><w:tblPrChange" + rev(100) + "><w:tblPr><w:tblPrChange" + rev(101) + "><w:tblPr/></w:tblPrChange></w:tblPr></w:tblPrChange>";
        const QByteArray tr = "<w:cantSplit/><w:trPrChange" + rev(102) + "><w:trPr><w:trPrChange" + rev(103) + "><w:trPr/></w:trPrChange></w:trPr></w:trPrChange>";
        const QByteArray tc = "<w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"FFFF00\"/><w:tcPrChange" + rev(104) + "><w:tcPr><w:tcPrChange" + rev(105) + "><w:tcPr/></w:tcPrChange></w:tcPr></w:tcPrChange>";
        const QByteArray rpr = "<w:r><w:rPr><w:b/><w:rPrChange" + rev(106) + "><w:rPr><w:rPrChange" + rev(107) + "><w:rPr/></w:rPrChange></w:rPr></w:rPrChange></w:rPr><w:t>x</w:t></w:r>";
        auto doc = open(makeDocx(tableOf({{tr, {cellOf(tc, para(run("c")))}}}, 1, tbl) + para(rpr)));
        QVERIFY(doc);
        QCOMPARE(rejectAll(*doc), 2);
        const QByteArray saved = documentXml(doc->toDocx());
        QVERIFY2(!saved.contains("Change"), saved.constData());
        QCOMPARE(revisionCount(doc->story()), 0);
        QCOMPARE(rejectAll(*doc), 0);
    }

    void documentChangesAreResolvedWithTheListOfStoriesMadeOnceNotForEachStory()
    {
        StoryParts p = everyStory();
        auto doc = open(makeDocxWithStories(p));
        QVERIFY(doc);
        const QVector<StoryRevision> all = documentRevisions(*doc);
        QCOMPARE(all.size(), 9);
        const qint64 before = siteListsBuiltForTest();
        QCOMPARE(resolveDocumentRevisions(*doc, all, true), 9);
        QVERIFY2(siteListsBuiltForTest() - before <= 2, qPrintable(QString::number(siteListsBuiltForTest() - before)));
        QStringList left;
        for (const StoryRevision &sr : documentRevisions(*doc)) left << sr.container + QLatin1Char(':') + sr.revision.id;
        QVERIFY2(left.isEmpty(), qPrintable(left.join(QLatin1Char(' '))));
        QCOMPARE(documentRevisionCount(*doc), 0);
    }

    void aDocumentWithChangesInItsHeadersOpensUnmodifiedWithTheSamePages()
    {
        // The same words in the header, with and without tracked changes round them (the page is the same either way).
        auto build = [](bool tracked) {
            StoryParts p;
            p.body = para(run("body text of the page"));
            p.header = tracked ? para(run("head ") + inserted(33, "in ") + deleted(34, "out")) : para(run("head in out"));
            p.footer = tracked ? para(inserted(37, "foot ")) : para(run("foot "));
            return makeDocxWithStories(p);
        };
        int pages[2] = {0, 0};
        for (int tracked = 0; tracked < 2; ++tracked) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(900, 700);
            w.show();
            auto doc = open(build(tracked));
            QVERIFY(doc);
            int announced = 0;
            QObject::connect(doc.get(), &WriteDoc::headerFooterChanged, &w, [&](QTextDocument *) { ++announced; });
            w.setDocument(std::move(doc), QString());
            QVERIFY(w.document());
            QVERIFY(!w.document()->isModified());
            QVERIFY(!w.document()->canUndo());
            if (tracked) {
                // (A header that has changes is made in its editing form as it is read, and nothing is told or laid out again for it.)
                QCOMPARE(announced, 0);
            }
            QTRY_VERIFY(w.view()->pageCount() > 0);
            pages[tracked] = w.view()->pageCount();
        }
        QCOMPARE(pages[1], pages[0]);
    }

    void theFigureAfterAcceptAllIsWhatThePaneListedAndAMoveIsOne()
    {
        const QByteArray markFrom = "<w:rPr><w:moveFrom" + rev(20) + "/></w:rPr>", markTo = "<w:rPr><w:moveTo" + rev(21) + "/></w:rPr>";
        const QByteArray body = para(moveFromOf("move1", 1, "moved text"), markFrom) + para(run("keep")) + para(moveToOf("move1", 5, "moved text"), markTo) + para(inserted(40, "new"));
        // The tables' kept cells are told apart from what was done.
        const QByteArray table = tableOf({{QByteArray(), {cellOf("<w:vMerge w:val=\"restart\"/>" + revTag("cellDel", 50), para(run("m1"))), cellOf({}, para(run("x")))}},
                                          {QByteArray(), {cellOf("<w:vMerge/>", para(run("m2"))), cellOf({}, para(run("y")))}}}, 2);
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(makeDocx(body + table)), QString());
        write::WriteDoc *doc = w.document();
        QVERIFY(doc);
        w.act(QStringLiteral("review.reviewingPane"))->trigger();
        ReviewPane *pane = w.reviewPane();
        QVERIFY(pane);
        pane->showPage(ReviewPane::Changes);
        pane->refresh();
        // The move is one line (the paragraph marks and the second half go with the first), then the insertion, then the cell.
        QCOMPARE(pane->changeList()->topLevelItemCount(), 3);
        int listedMoves = 0;
        for (const StoryRevision &sr : documentRevisions(*doc))
            if (!sr.revision.partner && (sr.revision.kind == Revision::MovedFrom || sr.revision.kind == Revision::MovedTo)) ++listedMoves;
        QCOMPARE(listedMoves, 1);
        w.act(QStringLiteral("review.acceptAll"))->trigger();
        const QString said = w.statusBar()->currentMessage();
        QVERIFY2(said.startsWith(QStringLiteral("2 changes accepted.")), qPrintable(said));
        QVERIFY2(said.contains(QStringLiteral("kept as written")), qPrintable(said));
        QCOMPARE(documentRevisionCount(*doc), 0);
        // The same from the core: the figure to tell is what was done less the second halves.
        auto again = open(makeDocx(body));
        int kept = -1, partners = -1;
        QCOMPARE(acceptAll(*again, &kept, &partners), 5);   // (the move's two halves and two marks, and the insertion)
        QCOMPARE(partners, 3);
        QCOMPARE(kept, 0);
    }

    void changesInsideTextBoxesAreCountedForThePaneAndDoneByAcceptAll()
    {
        const QByteArray box = "<w:r><w:pict xmlns:v=\"urn:schemas-microsoft-com:vml\"><v:shape style=\"width:100pt;height:40pt\"><v:textbox><w:txbxContent><w:p>" + inserted(300, "in ") + deleted(301, "out") +
                               "</w:p></w:txbxContent></v:textbox></v:shape></w:pict></w:r>";
        {
            auto doc = open(makeDocx(para(run("a") + box + inserted(302, "b"))));
            QVERIFY(doc);
            QCOMPARE(revisionCount(doc->story()), 1);
            QCOMPARE(textBoxChangeCount(*doc), 2);
            QCOMPARE(acceptAll(*doc), 3);   // (the one in the text and the two in the box)
            QCOMPARE(textBoxChangeCount(*doc), 0);
            QVERIFY(!documentHasRevisions(*doc));
        }
        // A document whose only changes are in a text box has its commands on, and the pane says how many.
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(makeDocx(para(run("a") + box))), QString());
        write::WriteDoc *doc = w.document();
        QVERIFY(doc);
        QVERIFY(w.act(QStringLiteral("review.acceptAll"))->isEnabled());
        w.act(QStringLiteral("review.reviewingPane"))->trigger();
        ReviewPane *pane = w.reviewPane();
        QVERIFY(pane);
        pane->showPage(ReviewPane::Changes);
        pane->refresh();
        QCOMPARE(pane->changeList()->topLevelItemCount(), 0);
        QLabel *line = pane->findChild<QLabel *>(QStringLiteral("textBoxLine"));
        QVERIFY(line);
        QVERIFY(!line->isHidden());
        QVERIFY2(line->text().contains(QStringLiteral("2")) && line->text().contains(QStringLiteral("text boxes")), qPrintable(line->text()));
        QVERIFY(pane->findChild<QPushButton *>(QStringLiteral("acceptAllButton"))->isEnabled());
        w.act(QStringLiteral("review.acceptAll"))->trigger();
        pane->refresh();
        QVERIFY(line->isHidden());
        QCOMPARE(textBoxChangeCount(*doc), 0);
    }

    // A table past the reader's cell limit is shown as a stand-in, and its changes are kept as written: the Reviewing pane says how many tables there are, and the line goes with none.
    void aTablePastTheCellLimitSaysItsChangesAreNotListed()
    {
        for (const bool tooLarge : {true, false}) {
            QVector<TableRow> rows;
            for (int i = 0; i < (tooLarge ? 25001 : 2); ++i) rows.push_back({QByteArray(), {cellOf({}, para(run("c"))), cellOf({}, para(run("d")))}});
            const QByteArray tblPr = "<w:tblW w:w=\"5000\" w:type=\"dxa\"/><w:tblPrChange" + rev(100) + "><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr></w:tblPrChange>";
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(900, 700);
            w.show();
            w.setDocument(open(makeDocx(tableOf(rows, 2, tblPr) + para(run("after")))), QString());
            WriteDoc *doc = w.document();
            QVERIFY(doc);
            QCOMPARE(standInTableChangeCount(*doc), tooLarge ? 1 : 0);
            w.act(QStringLiteral("review.reviewingPane"))->trigger();
            ReviewPane *pane = w.reviewPane();
            QVERIFY(pane);
            pane->showPage(ReviewPane::Changes);
            pane->refresh();
            QLabel *line = pane->findChild<QLabel *>(QStringLiteral("tableStandInLine"));
            QVERIFY(line);
            QCOMPARE(line->isHidden(), !tooLarge);
            if (tooLarge) QVERIFY2(line->text().contains(QStringLiteral("1 table")) && line->text().contains(QStringLiteral("not listed")), qPrintable(line->text()));
            QCOMPARE(pane->changeList()->topLevelItemCount(), tooLarge ? 0 : 1);
        }
    }

    void changesInATextBoxAreListedOneByOneAndReachedByNextAndPrevious()
    {
        const QByteArray body = para(run("a ") + inserted(300, "first ") + boxOf(para(run("x") + inserted(301, "in ") + deleted(302, "out"))) + run(" b") + inserted(303, "last"));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        write::WriteDoc *doc = w.document();
        QVERIFY(doc);
        // The text's two, then the box's two (the way the spelling pane goes through them), each listed with the box's container.
        const QVector<StoryRevision> all = documentRevisions(*doc);
        QCOMPARE(all.size(), 4);
        QStringList containers;
        for (const StoryRevision &sr : all) containers << sr.container;
        QVERIFY2(containers[0] == QStringLiteral("body") && containers[1] == QStringLiteral("body") && containers[2].startsWith(QStringLiteral("box:")) && containers[3] == containers[2], qPrintable(containers.join(QLatin1Char(' '))));
        QCOMPARE(textBoxChangeCount(*doc), 0);   // (none is left to the line that counts what is not listed)
        w.act(QStringLiteral("review.reviewingPane"))->trigger();
        ReviewPane *pane = w.reviewPane();
        QVERIFY(pane);
        pane->showPage(ReviewPane::Changes);
        pane->refresh();
        QCOMPARE(pane->changeList()->topLevelItemCount(), 4);
        QLabel *line = pane->findChild<QLabel *>(QStringLiteral("textBoxLine"));
        QVERIFY(line && line->isHidden());
        // Next: the text, the text, then the box opened for typing with its first change selected, its second, and then none.
        w.act(QStringLiteral("review.nextChange"))->trigger();
        w.act(QStringLiteral("review.nextChange"))->trigger();
        QVERIFY(!w.view()->editingShapeText());
        w.act(QStringLiteral("review.nextChange"))->trigger();
        QVERIFY(w.view()->editingShapeText());
        QCOMPARE(plainSelection(w.view()->shapeEditor()->textCursor()), QStringLiteral("in "));
        w.act(QStringLiteral("review.nextChange"))->trigger();
        QVERIFY(w.view()->editingShapeText());
        QCOMPARE(plainSelection(w.view()->shapeEditor()->textCursor()), QStringLiteral("out"));
        w.act(QStringLiteral("review.nextChange"))->trigger();
        QVERIFY2(w.statusBar()->currentMessage().contains(QStringLiteral("no more")), qPrintable(w.statusBar()->currentMessage()));
        // Previous goes back the same way, out of the box into the text.
        w.act(QStringLiteral("review.previousChange"))->trigger();
        QCOMPARE(plainSelection(w.view()->shapeEditor()->textCursor()), QStringLiteral("in "));
        w.act(QStringLiteral("review.previousChange"))->trigger();
        QVERIFY(!w.view()->editingShapeText());
        QCOMPARE(plainSelection(w.view()->cursor()), QStringLiteral("last"));
    }

    void acceptingAndRejectingAChangeInATextBoxIsOneStepAndIsWrittenBack()
    {
        const QByteArray body = para(run("a") + boxOf(para(run("x") + inserted(301, "in ") + deleted(302, "out"))));
        for (const bool accept : {true, false}) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(900, 700);
            w.show();
            w.setDocument(open(makeDocx(body)), QString());
            write::WriteDoc *doc = w.document();
            QVERIFY(doc);
            QCOMPARE(savedBox(*doc).count("<w:ins "), 1);
            w.act(QStringLiteral("review.nextChange"))->trigger();   // the insertion
            QVERIFY(w.view()->editingShapeText());
            w.act(QString::fromLatin1(accept ? "review.accept" : "review.reject"))->trigger();
            // The insertion is settled in the saved file; the deletion beside it is as it was, and is the change the box shows now.
            QByteArray box = savedBox(*doc);
            QVERIFY2(!box.contains("<w:ins ") && box.contains("<w:del "), box.constData());
            QCOMPARE(box.contains("xin "), accept);
            QVERIFY(w.view()->editingShapeText());
            QCOMPARE(plainSelection(w.view()->shapeEditor()->textCursor()), QStringLiteral("out"));
            // One step of the history brings it back.
            w.view()->endShapeTextEdit(true);
            QVERIFY(doc->undo());
            box = savedBox(*doc);
            QVERIFY2(box.contains("<w:ins ") && box.contains("<w:del "), box.constData());
            QVERIFY(doc->redo());
            QVERIFY(!savedBox(*doc).contains("<w:ins "));
            // The deletion next: accepting it takes the words out, rejecting keeps them.
            w.act(QStringLiteral("review.nextChange"))->trigger();
            QVERIFY2(w.view()->editingShapeText(), qPrintable(w.statusBar()->currentMessage() + QStringLiteral(" / ") + QString::number(documentRevisions(*doc).size())));
            w.act(QString::fromLatin1(accept ? "review.accept" : "review.reject"))->trigger();
            box = savedBox(*doc);
            QVERIFY2(!box.contains("<w:ins ") && !box.contains("<w:del "), box.constData());
            QCOMPARE(box.contains("out"), !accept);
            QCOMPARE(documentRevisionCount(*doc), 0);
        }
    }

    void changesInATextBoxAreDoneByAcceptAllShownAndAGroupedBoxIsOnlyCounted()
    {
        const QByteArray body = para(run("a") + boxOf(para(inserted(301, "one"))) + boxOf(para(inserted(310, "two") + deleted(311, "gone")), true));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        write::WriteDoc *doc = w.document();
        QVERIFY(doc);
        // The box in a group can't be taken as words: its two changes are the ones the line counts, and the plain box's one is listed.
        QCOMPARE(documentRevisions(*doc).size(), 1);
        QCOMPARE(textBoxChangeCount(*doc), 2);
        w.act(QStringLiteral("review.acceptShown"))->trigger();
        QVERIFY2(w.statusBar()->currentMessage().startsWith(QStringLiteral("1 change accepted.")), qPrintable(w.statusBar()->currentMessage()));
        QCOMPARE(documentRevisions(*doc).size(), 0);
        QCOMPARE(textBoxChangeCount(*doc), 2);
        const QByteArray x = documentXml(doc->toDocx());
        QCOMPARE(x.count("<w:ins "), 1);   // (the grouped box's, which only Accept All does)
        w.act(QStringLiteral("review.acceptAll"))->trigger();
        QCOMPARE(textBoxChangeCount(*doc), 0);
        QVERIFY(!documentXml(doc->toDocx()).contains("<w:ins "));
    }

    void aListChangedWhileTrackedIsGivenBackWithItsListWhenRejected()
    {
        // Each paragraph is as it is now, with the numbering it had before in the record of the change of its properties.
        auto changed = [](int id, const QByteArray &now, const QByteArray &before) {
            return para(run("x"), now + "<w:pPrChange" + rev(id) + "><w:pPr>" + before + "</w:pPr></w:pPrChange>");
        };
        const QByteArray body = changed(1, numPr(2, 0), numPr(1, 0)) +                   // another list
                                changed(2, numPr(1, 1), numPr(1, 0)) +                   // another level
                                changed(3, QByteArray(), numPr(1, 2)) +                  // the list was taken away
                                changed(4, numPr(1, 0), QByteArray()) +                  // the list was added
                                changed(5, numPr(2, 0, "<w:ins" + rev(15) + "/>"), numPr(1, 1));   // both a tracked numbering and a change of properties: the old one is what it was
        {
            auto doc = open(makeDocxNumbered(body));
            QVERIFY(doc);
            QCOMPARE(documentRevisionCount(*doc), 6);   // (the five changes of properties, and the tracked numbering of the last)
            QCOMPARE(rejectAll(*doc), 6);
            const QStringList paragraphs = savedParagraphs(*doc);
            QCOMPARE(paragraphs.size(), 5);
            QCOMPARE(listOf(paragraphs[0]), QStringLiteral("1/0"));
            QCOMPARE(listOf(paragraphs[1]), QStringLiteral("1/0"));
            QCOMPARE(listOf(paragraphs[2]), QStringLiteral("1/2"));
            QCOMPARE(listOf(paragraphs[3]), QStringLiteral("-"));
            QCOMPARE(listOf(paragraphs[4]), QStringLiteral("1/1"));
            const QByteArray x = documentXml(doc->toDocx());
            QVERIFY2(!x.contains("pPrChange") && !x.contains("<w:ins "), x.constData());
            // The list is the document's own: the paragraphs that went back into one are items of a list, and the one taken out is not.
            QVERIFY(doc->story()->begin().textList());
            QVERIFY(doc->story()->begin().next().next().textList());
            QVERIFY(!doc->story()->begin().next().next().next().textList());
            // No paragraph names a list the numbering part does not define.
            const QByteArray numbering = [&] { office::Package p; p.read(doc->toDocx()); return p.part(QStringLiteral("/word/numbering.xml")); }();
            for (const QString &para_ : paragraphs) {
                const QString l = listOf(para_);
                if (l != QStringLiteral("-")) QVERIFY2(numbering.contains("<w:num w:numId=\"" + l.section(QLatin1Char('/'), 0, 0).toLatin1() + "\""), qPrintable(l));
            }
            // One step of the history brings every change back.
            QVERIFY(doc->undo());
            QCOMPARE(documentRevisionCount(*doc), 6);
            QCOMPARE(listOf(savedParagraphs(*doc)[0]), QStringLiteral("2/0"));
        }
        auto doc = open(makeDocxNumbered(body));
        QCOMPARE(acceptAll(*doc), 6);
        const QStringList paragraphs = savedParagraphs(*doc);
        QCOMPARE(listOf(paragraphs[0]), QStringLiteral("2/0"));
        QCOMPARE(listOf(paragraphs[1]), QStringLiteral("1/1"));
        QCOMPARE(listOf(paragraphs[2]), QStringLiteral("-"));
        QCOMPARE(listOf(paragraphs[3]), QStringLiteral("1/0"));
        QCOMPARE(listOf(paragraphs[4]), QStringLiteral("2/0"));
        QVERIFY(!documentXml(doc->toDocx()).contains("pPrChange"));
    }

    void aTrackedNumberingIsListedAndSettledAndAnOldNumberingThatNamesNoListIsKept()
    {
        const QByteArray body = para(run("a"), numPr(1, 0, "<w:ins" + rev(21) + "/>")) +                                                                      // added: rejecting takes the list away
                                para(run("b"), numPr(1, 0, "<w:numberingChange" + rev(22) + " w:original=\"\"/>")) +                                       // it had none
                                para(run("c"), numPr(1, 0, "<w:numberingChange" + rev(23) + " w:original=\"%1:1:0:.\"/>"));                               // an old list, as a label
        {
            auto doc = open(makeDocxNumbered(body));
            QVERIFY(doc);
            const QVector<Revision> list = revisionsIn(doc->story());
            QCOMPARE(list.size(), 3);
            QCOMPARE(list[0].kind, Revision::NumberingInserted);
            QCOMPARE(list[1].kind, Revision::NumberingChanged);
            QCOMPARE(list[0].id, QStringLiteral("21"));
            QCOMPARE(list[0].author, QStringLiteral("Ann"));
            QVERIFY(list[0].isFormatting());
            int kept = 0;
            QCOMPARE(rejectAll(*doc, &kept), 2);
            QCOMPARE(kept, 1);
            const QStringList paragraphs = savedParagraphs(*doc);
            QCOMPARE(listOf(paragraphs[0]), QStringLiteral("-"));
            QCOMPARE(listOf(paragraphs[1]), QStringLiteral("-"));
            QCOMPARE(listOf(paragraphs[2]), QStringLiteral("1/0"));
            const QByteArray x = documentXml(doc->toDocx());
            QVERIFY2(x.contains("w:id=\"23\"") && !x.contains("w:id=\"21\"") && !x.contains("w:id=\"22\""), x.constData());
            QCOMPARE(documentRevisionCount(*doc), 1);   // (the kept one is still listed)
        }
        {
            auto doc = open(makeDocxNumbered(body));
            QCOMPARE(acceptAll(*doc), 3);
            const QStringList paragraphs = savedParagraphs(*doc);
            for (const QString &p : paragraphs) QCOMPARE(listOf(p), QStringLiteral("1/0"));
            QVERIFY(!documentXml(doc->toDocx()).contains("numberingChange"));
        }
        // The window lists them, says what it kept, and Next reaches them.
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(makeDocxNumbered(body)), QString());
        w.act(QStringLiteral("review.reviewingPane"))->trigger();
        ReviewPane *pane = w.reviewPane();
        QVERIFY(pane);
        pane->showPage(ReviewPane::Changes);
        pane->refresh();
        QCOMPARE(pane->changeList()->topLevelItemCount(), 3);
        QVERIFY2(pane->changeList()->topLevelItem(0)->text(0).startsWith(QStringLiteral("Numbered")), qPrintable(pane->changeList()->topLevelItem(0)->text(0)));
        QVERIFY2(pane->changeList()->topLevelItem(2)->text(0).startsWith(QStringLiteral("Numbering changed")), qPrintable(pane->changeList()->topLevelItem(2)->text(0)));
        // (The caret is at the start of the first paragraph, where its change begins: the first Next is that change.)
        w.act(QStringLiteral("review.nextChange"))->trigger();
        QCOMPARE(w.view()->cursor().block().text(), QStringLiteral("a"));
        w.act(QStringLiteral("review.nextChange"))->trigger();
        QCOMPARE(w.view()->cursor().block().text(), QStringLiteral("b"));
        w.act(QStringLiteral("review.nextChange"))->trigger();
        QCOMPARE(w.view()->cursor().block().text(), QStringLiteral("c"));
        w.act(QStringLiteral("review.previousChange"))->trigger();
        QCOMPARE(w.view()->cursor().block().text(), QStringLiteral("b"));
        w.act(QStringLiteral("review.rejectAll"))->trigger();
        const QString said = w.statusBar()->currentMessage();
        QVERIFY2(said.startsWith(QStringLiteral("2 changes rejected.")) && said.contains(QStringLiteral("kept as written")), qPrintable(said));
    }

    void aChangeOfASectionsPropertiesIsListedAndSettledAndThePageLayoutFollows()
    {
        // Two sections: the first is portrait with two columns now and was landscape in one, the last is A4 now and was Letter; each also has its grid changed.
        const QByteArray first = "<w:p><w:pPr><w:sectPr><w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" w:left=\"1800\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/>"
                                 "<w:cols w:num=\"2\" w:space=\"360\"/><w:docGrid w:linePitch=\"360\"/><w:sectPrChange" + rev(1) + "><w:sectPr><w:pgSz w:w=\"15840\" w:h=\"12240\" w:orient=\"landscape\"/>"
                                 "<w:pgMar w:top=\"720\" w:right=\"720\" w:bottom=\"720\" w:left=\"720\" w:header=\"360\" w:footer=\"360\" w:gutter=\"0\"/><w:docGrid w:linePitch=\"300\"/></w:sectPr></w:sectPrChange>"
                                 "</w:sectPr></w:pPr>" + run("one") + "</w:p>";
        const QByteArray last = para(run("two")) + "<w:sectPr><w:pgSz w:w=\"11906\" w:h=\"16838\"/><w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" w:left=\"1440\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/>"
                                "<w:sectPrChange" + rev(2) + "><w:sectPr><w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"1440\" w:right=\"1440\" w:bottom=\"1440\" w:left=\"1440\" w:header=\"720\" w:footer=\"720\" w:gutter=\"0\"/></w:sectPr></w:sectPrChange></w:sectPr>";
        auto doc = open(makeDocx(first + last));
        QVERIFY(doc);
        QCOMPARE(doc->sectionCount(), 2);
        const QVector<Revision> list = revisionsIn(doc->story());
        QCOMPARE(list.size(), 2);
        QCOMPARE(list[0].kind, Revision::SectionFormat);
        QCOMPARE(list[1].kind, Revision::SectionFormat);
        QCOMPARE(list[0].id, QStringLiteral("1"));
        QCOMPARE(list[1].id, QStringLiteral("2"));
        QCOMPARE(list[0].author, QStringLiteral("Ann"));
        QVERIFY(list[0].isFormatting());
        QVERIFY(list[0].from < list[1].from);
        // Rejecting the first: its old page, margins, columns, and grid are the section's again, and the layout has them.
        const std::optional<StoryRevision> one = findRevision(*doc, QStringLiteral("body"), int(Revision::SectionFormat), QStringLiteral("1"), list[0].from);
        QVERIFY(one);
        QCOMPARE(resolveDocumentRevisions(*doc, {*one}, false), 1);
        QCOMPARE(doc->sectionProps(0).pageW, 15840);
        QCOMPARE(doc->sectionProps(0).left, 720);
        QCOMPARE(doc->sectionProps(0).cols, 1);
        QCOMPARE(doc->sectionProps(0).orient, QStringLiteral("landscape"));
        QCOMPARE(doc->sectionProps(1).pageW, 11906);   // (the other section is as it was)
        QCOMPARE(doc->flow().sections[0].pageSize().width(), 15840 / 20.0);
        QCOMPARE(documentRevisionCount(*doc), 1);
        QVERIFY(doc->undo());
        QCOMPARE(doc->sectionProps(0).pageW, 12240);
        QCOMPARE(documentRevisionCount(*doc), 2);
        // Reject All: both, in one step, and nothing is left behind.
        QCOMPARE(rejectAll(*doc), 2);
        QByteArray x = documentXml(doc->toDocx());
        QVERIFY2(!x.contains("sectPrChange"), x.constData());
        QCOMPARE(x.count("<w:sectPr"), 2);
        QVERIFY2(x.contains("w:w=\"15840\" w:h=\"12240\"") && x.contains("w:orient=\"landscape\"") && x.contains("w:linePitch=\"300\"") && !x.contains("w:linePitch=\"360\"") && !x.contains("w:num=\"2\""), x.constData());
        QVERIFY2(x.contains("w:w=\"12240\" w:h=\"15840\"") && !x.contains("11906"), x.constData());
        QCOMPARE(doc->sectionCount(), 2);
        QVERIFY(doc->undo());
        QCOMPARE(documentRevisionCount(*doc), 2);
        // Accept All keeps the new ones, and drops the records.
        QCOMPARE(acceptAll(*doc), 2);
        x = documentXml(doc->toDocx());
        QVERIFY2(!x.contains("sectPrChange") && x.contains("11906") && x.contains("w:num=\"2\"") && x.contains("w:linePitch=\"360\"") && !x.contains("w:linePitch=\"300\""), x.constData());
        QCOMPARE(doc->sectionProps(1).pageW, 11906);
    }

    void aSectionChangeIsReachedByNextAndDoneFromThePane()
    {
        const QByteArray body = para(run("one")) + "<w:sectPr><w:pgSz w:w=\"11906\" w:h=\"16838\"/><w:sectPrChange" + rev(2) + "><w:sectPr><w:pgSz w:w=\"12240\" w:h=\"15840\"/></w:sectPr></w:sectPrChange></w:sectPr>";
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        write::WriteDoc *doc = w.document();
        QVERIFY(doc);
        QVERIFY(w.act(QStringLiteral("review.acceptAll"))->isEnabled());
        w.act(QStringLiteral("review.reviewingPane"))->trigger();
        ReviewPane *pane = w.reviewPane();
        QVERIFY(pane);
        pane->showPage(ReviewPane::Changes);
        pane->refresh();
        QCOMPARE(pane->changeList()->topLevelItemCount(), 1);
        QVERIFY2(pane->changeList()->topLevelItem(0)->text(0).startsWith(QStringLiteral("Formatted section")), qPrintable(pane->changeList()->topLevelItem(0)->text(0)));
        pane->changeList()->topLevelItem(0)->setSelected(true);
        pane->findChild<QPushButton *>(QStringLiteral("rejectButton"))->click();
        QCOMPARE(doc->sectionProps(0).pageW, 12240);
        QCOMPARE(documentRevisionCount(*doc), 0);
        QVERIFY(doc->undo());
        QCOMPARE(doc->sectionProps(0).pageW, 11906);
        QCOMPARE(documentRevisionCount(*doc), 1);
    }

    void sectionChangesAreSettledWhereTheyAreWhenTheSameBatchTakesASectionBreakOut()
    {
        // Three sections: the first break's paragraph mark is tracked (inserted, then deleted), and the second and last sections each have a change of their properties. Settling the mark takes the
        // first break out, so the sections after it are not where they were when the batch began.
        for (const bool accept : {false, true}) {
            const QByteArray mark = accept ? "<w:rPr><w:del" + rev(1) + "/></w:rPr>" : "<w:rPr><w:ins" + rev(1) + "/></w:rPr>";
            const QByteArray body = para(run("one"), mark + sectionProps(12240, 15840)) + para(run("two"), sectionProps(11906, 16838, sectionChange(2, 15840, 12240))) +
                                    para(run("three")) + sectionProps(12240, 15840, sectionChange(3, 11906, 16838));
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(900, 700);
            w.show();
            w.setDocument(open(makeDocx(body)), QString());
            QCOMPARE(w.document()->sectionCount(), 3);
            QCOMPARE(documentRevisionCount(*w.document()), 3);
            w.act(QString::fromLatin1(accept ? "review.acceptAll" : "review.rejectAll"))->trigger();
            QCOMPARE(documentRevisionCount(*w.document()), 0);
            const QByteArray x = documentXml(savedByWindow(w));
            QVERIFY2(!x.contains("sectPrChange") && !x.contains("<w:ins ") && !x.contains("<w:del "), x.constData());
            // The break is gone, and each section left has its own properties as the choice made them: the second section's (its old page, or the new) and the last's.
            const QStringList expected = accept ? QStringList{QStringLiteral("11906x16838"), QStringLiteral("12240x15840")} : QStringList{QStringLiteral("15840x12240"), QStringLiteral("11906x16838")};
            QCOMPARE(pageSizes(x), expected);
            QCOMPARE(w.document()->sectionCount(), 2);
        }
    }

    void aSectionChangeWhoseOldPropertiesAreWrittenWithAnotherPrefixIsRejectedAndOneThatCantBeReadIsKept()
    {
        const QByteArray body = para(run("one")) + sectionProps(11906, 16838, sectionChange(2, 15840, 12240));
        {
            // The same file with its elements under the prefix x: the old page comes back, not a default one.
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(900, 700);
            w.show();
            w.setDocument(open(makeDocxPrefixed(body)), QString());
            QCOMPARE(documentRevisionCount(*w.document()), 1);
            w.act(QStringLiteral("review.rejectAll"))->trigger();
            QVERIFY2(w.statusBar()->currentMessage().startsWith(QStringLiteral("1 change rejected.")), qPrintable(w.statusBar()->currentMessage()));
            const QByteArray x = documentXml(savedByWindow(w));
            QCOMPARE(pageSizes(x), QStringList{QStringLiteral("15840x12240")});
            QVERIFY2(!x.contains("sectPrChange"), x.constData());
        }
        // A record that holds no section properties: rejecting it changes nothing and keeps the change, which is said; accepting it settles it, as it needs nothing of the old.
        const QByteArray damaged = para(run("one")) + "<w:sectPr><w:pgSz w:w=\"11906\" w:h=\"16838\"/><w:sectPrChange" + rev(2) + "><w:pgSz w:w=\"15840\" w:h=\"12240\"/></w:sectPrChange></w:sectPr>";
        for (const bool accept : {false, true}) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(900, 700);
            w.show();
            w.setDocument(open(makeDocx(damaged)), QString());
            QCOMPARE(documentRevisionCount(*w.document()), 1);
            w.act(QString::fromLatin1(accept ? "review.acceptAll" : "review.rejectAll"))->trigger();
            const QString said = w.statusBar()->currentMessage();
            const QByteArray x = documentXml(savedByWindow(w));
            QCOMPARE(pageSizes(x).first(), QStringLiteral("11906x16838"));
            if (accept) {
                QVERIFY2(said.startsWith(QStringLiteral("1 change accepted.")), qPrintable(said));
                QVERIFY2(!x.contains("sectPrChange"), x.constData());
                QCOMPARE(documentRevisionCount(*w.document()), 0);
            } else {
                QVERIFY2(said.startsWith(QStringLiteral("0 changes rejected. 1 change")) && said.contains(QStringLiteral("kept as written because settling")) && said.contains(QStringLiteral("would damage the document.")), qPrintable(said));
                QVERIFY2(x.contains("sectPrChange"), x.constData());
                QCOMPARE(documentRevisionCount(*w.document()), 1);   // (the row is still there)
            }
        }
    }

    void rejectingAChangeWhoseOldListIsGoneChangesNothingAndKeepsTheRow()
    {
        auto changed = [](int id, const QByteArray &now, const QByteArray &before) {
            return para(run("x"), now + "<w:pPrChange" + rev(id) + "><w:pPr>" + before + "</w:pPr></w:pPrChange>");
        };
        // The first was in a list the numbering part no longer has (and was indented, and left-aligned); the second was in list 1.
        const QByteArray body = changed(1, "<w:jc w:val=\"center\"/>", numPr(9, 0) + "<w:ind w:left=\"1440\" w:hanging=\"360\"/><w:jc w:val=\"left\"/>") + changed(2, QByteArray(), numPr(1, 0));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(makeDocxNumbered(body)), QString());
        QCOMPARE(documentRevisionCount(*w.document()), 2);
        w.act(QStringLiteral("review.rejectAll"))->trigger();
        const QString said = w.statusBar()->currentMessage();
        QVERIFY2(said.startsWith(QStringLiteral("1 change rejected. 1 change")) && said.contains(QStringLiteral("kept as written because settling")) && said.contains(QStringLiteral("would damage the document.")), qPrintable(said));
        QCOMPARE(documentRevisionCount(*w.document()), 1);   // (the kept row is still listed)
        const QByteArray bytes = savedByWindow(w);
        const QStringList paragraphs = savedParagraphs(*w.document());
        QCOMPARE(paragraphs.size(), 2);
        QVERIFY2(paragraphs[0].contains(QStringLiteral("pPrChange")) && paragraphs[0].contains(QStringLiteral("w:val=\"center\"")) && !paragraphs[0].contains(QStringLiteral("w:left=\"1440\"<")), qPrintable(paragraphs[0]));
        const QString kept = QString::fromUtf8(documentXml(bytes));
        QVERIFY2(kept.count(QStringLiteral("<w:pPrChange")) == 1 && !kept.contains(QStringLiteral("<w:ind w:left=\"1440\" w:hanging=\"360\"/><w:jc w:val=\"center\"")), qPrintable(kept));
        QCOMPARE(listOf(paragraphs[1]), QStringLiteral("1/0"));
    }

    void rejectingANumberingGoesBackToWhatTheStyleGivesAndNoneOnlyWhereTheOldStateSaysSo()
    {
        const QByteArray styles = "<w:style w:type=\"paragraph\" w:default=\"1\" w:styleId=\"Normal\"><w:name w:val=\"Normal\"/></w:style>"
                                  "<w:style w:type=\"paragraph\" w:styleId=\"Heading1\"><w:name w:val=\"heading 1\"/><w:basedOn w:val=\"Normal\"/><w:pPr>" + numPr(1, 0) + "</w:pPr></w:style>";
        const QByteArray heading = "<w:pStyle w:val=\"Heading1\"/>";
        const QByteArray body = para(run("a"), heading + numPr(1, 0, "<w:ins" + rev(31) + "/>")) +                                                    // a heading whose own numbering was inserted: the style's stays
                                para(run("b"), numPr(1, 0, "<w:ins" + rev(32) + "/>")) +                                                            // a plain paragraph: none
                                para(run("c"), heading + numPr(1, 0, "<w:numberingChange" + rev(33) + " w:original=\"\"/>"));                        // a heading that had none (the style's was turned off)
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(makeDocxNumbered(body, styles)), QString());
        QCOMPARE(documentRevisionCount(*w.document()), 3);
        w.act(QStringLiteral("review.rejectAll"))->trigger();
        QCOMPARE(documentRevisionCount(*w.document()), 0);
        // What the window saves, read again: the first paragraph is in the style's list, the plain one in none, the third in none by a "no numbering" of its own.
        auto again = open(savedByWindow(w));
        QVERIFY(again);
        QTextBlock a = again->story()->begin(), b = a.next(), c = b.next();
        QVERIFY(a.textList() && a.blockFormat().intProperty(prop::NumId) == 1);
        QVERIFY(!b.textList() && !b.blockFormat().hasProperty(prop::NumId));
        QVERIFY(!c.textList() && !c.blockFormat().hasProperty(prop::NumId));
        QCOMPARE(a.blockFormat().stringProperty(tp::StyleName), QStringLiteral("Heading1"));
        // The same in the open document, before it is saved.
        QTextBlock a2 = w.document()->story()->begin();
        QVERIFY(a2.textList() && a2.blockFormat().intProperty(prop::NumId) == 1);
        QVERIFY(!a2.next().textList());
        QVERIFY(!a2.next().next().textList());
    }

    void aTextBoxWithAFallbackCopyIsSettledInBothCopiesAndCountedOnce()
    {
        const QByteArray in = para(run("x") + inserted(301, "in "));
        // A plain box: its words are listed from the drawing, and settling one by one writes the drawing back, as every edit of a box does, so the fallback copy goes with it and no copy keeps the change.
        {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(900, 700);
            w.show();
            w.setDocument(open(makeDocx(para(run("a") + boxWithFallback(in, in)))), QString());
            write::WriteDoc *doc = w.document();
            QCOMPARE(documentRevisions(*doc).size(), 1);
            QCOMPARE(textBoxChangeCount(*doc), 0);
            QVERIFY(documentXml(savedByWindow(w)).contains("Fallback"));
            w.act(QStringLiteral("review.nextChange"))->trigger();
            QVERIFY(w.view()->editingShapeText());
            w.act(QStringLiteral("review.accept"))->trigger();
            const QByteArray x = documentXml(savedByWindow(w));
            QVERIFY2(!x.contains("<w:ins ") && x.contains("xin "), x.constData());
            QVERIFY2(!x.contains("Fallback"), x.constData());   // (the established behavior: an edited box has no fallback copy)
        }
        // Typing in a box that has one drops it as well (the behavior the settling above follows).
        {
            auto doc = open(makeDocx(para(run("a") + boxWithFallback(para(run("x")), para(run("x"))))));
            const int at = doc->story()->toPlainText().indexOf(QChar::ObjectReplacementCharacter);
            QVERIFY(at >= 0);
            QVERIFY(setTextBoxText(*doc, at, QStringList{QStringLiteral("typed")}));
            const QByteArray x = documentXml(doc->toDocx());
            QVERIFY2(x.contains("typed") && !x.contains("Fallback"), x.constData());
        }
        // Accept All does the box by its XML, both copies together, and says one change for what is one change; a grouped box is only counted, once.
        for (const bool group : {false, true}) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(900, 700);
            w.show();
            w.setDocument(open(makeDocx(para(run("a") + boxWithFallback(in, in, group)))), QString());
            write::WriteDoc *doc = w.document();
            QCOMPARE(textBoxChangeCount(*doc), group ? 1 : 0);
            QCOMPARE(documentRevisionCount(*doc), group ? 0 : 1);
            w.act(QStringLiteral("review.acceptAll"))->trigger();
            QVERIFY2(w.statusBar()->currentMessage().startsWith(QStringLiteral("1 change accepted.")), qPrintable(w.statusBar()->currentMessage()));
            const QByteArray x = documentXml(savedByWindow(w));
            QVERIFY2(!x.contains("<w:ins "), x.constData());
            QCOMPARE(textBoxChangeCount(*doc), 0);
        }
    }

    // Replace All in text boxes: a box where a match is replaced keeps its other paragraphs as the file wrote them (a bookmark, a revision attribute) and, when it had one, loses the older-programs copy
    // that would still show the old words; a box too large to read is counted and said, never reported as "not found"; all the boxes are one step; at most kMostBoxesChanged boxes change in one run.
    void replaceAllInTextBoxesKeepsUntouchedParagraphsCountsTheTooLargeAndStopsAtTheLimit()
    {
        const QByteArray keep = "<w:p w:rsidR=\"00AB12\"><w:bookmarkStart w:id=\"9\" w:name=\"keepme\"/><w:r><w:t>plain words</w:t></w:r><w:bookmarkEnd w:id=\"9\"/></w:p>";
        const QByteArray control = "<w:p><w:sdt><w:sdtPr><w:alias w:val=\"Nm\"/><w:tag w:val=\"t1\"/></w:sdtPr><w:sdtContent><w:r w:rsidRPr=\"00CD34\"><w:rPr><w:lang w:val=\"fr-FR\"/></w:rPr><w:t>control text</w:t></w:r></w:sdtContent></w:sdt>"
                                   "<w:proofErr w:type=\"spellStart\"/><w:r><w:t> checked</w:t></w:r><w:proofErr w:type=\"spellEnd\"/></w:p>";
        const QByteArray inner = keep + control + para(run("the cat sat"));
        QByteArray huge;
        for (int i = 0; i < 2001; ++i) huge += para(run(i == 0 ? "cat" : "x"));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(makeDocx(para(run("a cat") + boxWithFallback(inner, inner) + boxOf(huge)))), QString());
        w.showFindPane();
        WriteFindPane *pane = w.findPane();
        pane->findBox()->setText(QStringLiteral("cat"));
        pane->replaceBox()->setText(QStringLiteral("dog"));
        pane->replaceAll();
        const QByteArray x = documentXml(savedByWindow(w));
        QVERIFY2(x.contains("the dog sat") && x.contains("a dog"), x.constData());
        QVERIFY2(x.contains("<w:bookmarkStart w:id=\"9\" w:name=\"keepme\"/>") && x.contains("w:rsidR=\"00AB12\""), x.constData());
        QVERIFY2(x.contains("<w:alias w:val=\"Nm\"/>") && x.contains("w:rsidRPr=\"00CD34\"") && x.contains("<w:proofErr w:type=\"spellStart\"/>"), x.constData());
        QVERIFY2(!x.contains("Fallback") && !x.contains("the cat sat"), x.constData());
        QVERIFY2(pane->status().contains(QStringLiteral("1 text box was too large to change")), qPrintable(pane->status()));
        QVERIFY(!pane->status().contains(QStringLiteral("was not found")));
        // One Undo takes back the swaps in the text and in the boxes together.
        QVERIFY(w.document()->undo());
        {
            const QByteArray back = documentXml(savedByWindow(w));
            QVERIFY2(back.contains("the cat sat") && back.contains("a cat") && !back.contains("dog"), back.constData());
        }
        // Only the box too large to read, and a word that is only there: nothing is changed, and it is not "not found".
        WriteWindow v;
        v.setNotifier([](const QString &, const QString &) {});
        v.resize(900, 700);
        v.show();
        v.setDocument(open(makeDocx(para(run("a") + boxOf(huge)))), QString());
        v.showFindPane();
        v.findPane()->findBox()->setText(QStringLiteral("cat"));
        v.findPane()->replaceBox()->setText(QStringLiteral("dog"));
        v.findPane()->replaceAll();
        QVERIFY2(v.findPane()->status().contains(QStringLiteral("made no replacements")) && v.findPane()->status().contains(QStringLiteral("1 text box was too large")), qPrintable(v.findPane()->status()));
        QVERIFY(!v.findPane()->status().contains(QStringLiteral("was not found")));
        // The limit: one more box than one run changes; the run says so, the rest is changed by running it again, and each run is one step.
        const int more = WriteFindPane::kMostBoxesChanged + 20;
        QByteArray boxes;
        for (int i = 0; i < more; ++i) boxes += boxOf(para(run("cat")));
        WriteWindow m;
        m.setNotifier([](const QString &, const QString &) {});
        m.resize(900, 700);
        m.show();
        m.setDocument(open(makeDocx(para(run("a") + boxes))), QString());
        m.showFindPane();
        m.findPane()->findBox()->setText(QStringLiteral("cat"));
        m.findPane()->replaceBox()->setText(QStringLiteral("dog"));
        m.findPane()->replaceAll();
        QVERIFY2(m.findPane()->status().contains(QString::number(WriteFindPane::kMostBoxesChanged) + QStringLiteral(" text boxes")), qPrintable(m.findPane()->status()));
        QCOMPARE(documentXml(savedByWindow(m)).count("dog"), WriteFindPane::kMostBoxesChanged);
        m.findPane()->replaceAll();
        QCOMPARE(documentXml(savedByWindow(m)).count("dog"), more);
        // Each run is one step: one Undo takes back the second run's boxes, and one more the first run's.
        QVERIFY(m.document()->undo());
        QCOMPARE(documentXml(savedByWindow(m)).count("dog"), WriteFindPane::kMostBoxesChanged);
        QVERIFY(m.document()->undo());
        QCOMPARE(documentXml(savedByWindow(m)).count("dog"), 0);
    }

    // Word Count counts the words of text boxes when asked (Include text boxes, on at first), for the whole document; a selection counts what is selected.
    void wordCountIncludesTheWordsOfTextBoxesWhenAsked()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(makeDocx(para(run("two words")) + para(run("a") + boxOf(para(run("box has four words")) + para(run("and ") + QByteArray("<w:r><w:rPr><w:vanish/></w:rPr><w:t>hidden</w:t></w:r>")))))), QString());
        QTextCursor none(w.document()->story());
        QCOMPARE(countWords(*w.document(), none, false).words, 3);
        QCOMPARE(countWords(*w.document(), none, false, true).words, 3 + 4 + 1);   // (hidden words are not counted in a box either)
        QCOMPARE(countWords(*w.document(), none, false, true).paragraphs, 2 + 2);
        QTextCursor sel(w.document()->story());
        sel.setPosition(0);
        sel.setPosition(3, QTextCursor::KeepAnchor);
        QCOMPARE(countWords(*w.document(), sel, false, true).words, 1);
        // The box in Review > Proofing > Word Count: on at first, and the numbers follow it.
        withDialog([&] { w.act(QStringLiteral("review.wordCount"))->trigger(); }, QStringLiteral("wordCountDialog"), [](QDialog *d) {
            auto *boxes = d->findChild<QCheckBox *>(QStringLiteral("countBoxes"));
            auto *words = d->findChild<QLabel *>(QStringLiteral("count1"));
            QVERIFY(boxes && words);
            QVERIFY(boxes->isChecked());
            QCOMPARE(words->text(), QStringLiteral("8"));
            boxes->setChecked(false);
            QCOMPARE(words->text(), QStringLiteral("3"));
        });
        // Many boxes: no more than kMostCountedBoxes of them are read.
        QByteArray many;
        for (int i = 0; i < kMostCountedBoxes + 5; ++i) many += boxOf(para(run("w")));
        WriteWindow v;
        v.setNotifier([](const QString &, const QString &) {});
        v.show();
        v.setDocument(open(makeDocx(para(run("x") + many))), QString());
        QTextCursor all(v.document()->story());
        QCOMPARE(countWords(*v.document(), all, false, true).words, 1 + kMostCountedBoxes);
    }

    // With Track Changes on, Replace All records its replacements as tracked changes, in the text and in the words of text boxes: the old words are kept as deleted, the new ones inserted,
    // so a reviewer sees what was changed (ECMA-376 Part 1 sections 17.13.5.14 and 17.13.5.18); with it off, the words are simply replaced.
    void replaceAllRecordsTrackedChangesInTheTextAndInTextBoxes()
    {
        for (const bool track : {true, false}) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(900, 700);
            w.show();
            auto doc = open(makeDocx(para(run("a cat") + boxOf(para(run("the cat sat"))))));
            doc->setTrackChanges(track);
            w.setDocument(std::move(doc), QString());
            w.showFindPane();
            w.findPane()->findBox()->setText(QStringLiteral("cat"));
            w.findPane()->replaceBox()->setText(QStringLiteral("dog"));
            w.findPane()->replaceAll();
            const QByteArray x = documentXml(savedByWindow(w));
            const qsizetype boxAt = x.indexOf("<w:txbxContent");
            QVERIFY(boxAt > 0);
            if (track) {
                QVERIFY2(x.left(boxAt).contains("<w:del ") && x.left(boxAt).contains("<w:ins "), x.constData());
                QVERIFY2(x.mid(boxAt).contains("<w:del ") && x.mid(boxAt).contains("<w:ins "), x.constData());
                QVERIFY2(x.contains("<w:delText") && x.contains("cat") && x.contains("dog"), x.constData());
            } else {
                QVERIFY2(!x.contains("<w:del ") && !x.contains("<w:ins ") && !x.contains("cat"), x.constData());
            }
        }
    }

    // Replace All by regular expression goes the same way as a plain one: tracked with Track Changes on (in the text and in the words of text boxes), and in the headers, footers, and notes.
    void regexReplaceAllRecordsTrackedChangesAndReachesHeadersAndNotes()
    {
        for (const bool track : {true, false}) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(900, 700);
            w.show();
            auto doc = open(makeDocx(para(run("a cat") + boxOf(para(run("the cat sat"))))));
            doc->setTrackChanges(track);
            w.setDocument(std::move(doc), QString());
            w.showFindPane();
            w.findPane()->useRegex()->setChecked(true);
            w.findPane()->findBox()->setText(QStringLiteral("c(a)t"));
            w.findPane()->replaceBox()->setText(QStringLiteral("d$1g"));
            w.findPane()->replaceAll();
            const QByteArray x = documentXml(savedByWindow(w));
            const qsizetype boxAt = x.indexOf("<w:txbxContent");
            QVERIFY(boxAt > 0);
            if (track) {
                QVERIFY2(x.left(boxAt).contains("<w:del ") && x.left(boxAt).contains("<w:ins ") && x.mid(boxAt).contains("<w:del ") && x.mid(boxAt).contains("<w:ins "), x.constData());
                QVERIFY2(x.contains("<w:delText") && x.contains("cat") && x.contains("dag"), x.constData());
            } else {
                QVERIFY2(!x.contains("<w:del ") && !x.contains("<w:ins ") && !x.contains("cat") && x.count("dag") == 2, x.constData());
            }
        }
        StoryParts p;
        p.body = para(run("cat one"));
        p.header = para(run("cat head"));
        p.footnote = para(run("cat note"));
        WriteWindow v;
        v.setNotifier([](const QString &, const QString &) {});
        v.resize(900, 700);
        v.show();
        v.setDocument(open(makeDocxWithStories(p)), QString());
        v.showFindPane();
        v.findPane()->useRegex()->setChecked(true);
        v.findPane()->findBox()->setText(QStringLiteral("^cat (\\w+)"));
        v.findPane()->replaceBox()->setText(QStringLiteral("dog $1"));
        v.findPane()->replaceAll();
        QVERIFY2(v.findPane()->status().contains(QStringLiteral("3")), qPrintable(v.findPane()->status()));
        const QByteArray x = documentXml(savedByWindow(v));
        QVERIFY2(x.contains("dog one") && !x.contains("cat one"), x.constData());
        QVERIFY(v.document()->undo());
        QVERIFY2(documentXml(savedByWindow(v)).contains("cat one"), "one undo takes back every story");
    }

    // A match of no characters ("^") replaced with Track Changes on is kept as an insertion; and a Replace All that is cancelled while it looks through a header changes nothing in the text, though
    // the text had matches (the search of every story is finished before the first swap).
    void regexReplaceAllOfAnEmptyMatchIsTrackedAndACancelInALaterStoryChangesNothing()
    {
        {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(900, 700);
            w.show();
            auto doc = open(makeDocx(para(run("one"))));
            doc->setTrackChanges(true);
            w.setDocument(std::move(doc), QString());
            w.showFindPane();
            w.findPane()->useRegex()->setChecked(true);
            w.findPane()->findBox()->setText(QStringLiteral("^"));
            w.findPane()->replaceBox()->setText(QStringLiteral("> "));
            w.findPane()->replaceAll();
            const QByteArray x = documentXml(savedByWindow(w));
            QVERIFY2(x.contains("<w:ins ") && x.contains("&gt; "), x.constData());
        }
        StoryParts p;
        QByteArray many;
        for (int i = 0; i < 1000; ++i) many += para(run("cat one"));
        p.body = many;
        p.header = many;
        WriteWindow v;
        v.setNotifier([](const QString &, const QString &) {});
        v.resize(900, 700);
        v.show();
        v.setDocument(open(makeDocxWithStories(p)), QString());
        v.showFindPane();
        WriteFindPane *pane = v.findPane();
        pane->useRegex()->setChecked(true);
        pane->findBox()->setText(QStringLiteral("^cat"));
        pane->replaceBox()->setText(QStringLiteral("dog"));
        QTRY_VERIFY(!pane->searchRunning());
        const QString before = v.document()->story()->toPlainText();
        // Every paragraph of the text is searched (1,000 asks), and the header's search is cancelled part of the way: matches exist, and nothing is changed.
        pane->hide();   // (a pane that is shown searches the header too, to put a band on each match: that search is kept, and would answer this one, so the pattern is made another)
        pane->findBox()->setText(QStringLiteral("^ca(t)"));
        std::atomic<int> asked{0};
        pane->setScanHook([&](int) { return ++asked < 1300; });
        pane->replaceAll();
        QTRY_VERIFY(asked.load() >= 1300 && !pane->searchRunning());
        QVERIFY(asked.load() >= 1300);   // (the paragraphs of the text, then the header's, and the search ends where it was told to)
        QVERIFY2(v.document()->story()->toPlainText() == before, qPrintable(QStringLiteral("%1 asked %2 %3").arg(pane->status()).arg(asked.load()).arg(v.document()->story()->toPlainText().left(30))));
        pane->setScanHook({});
        pane->show();
        pane->replaceAll();
        QTRY_VERIFY(!v.document()->story()->toPlainText().contains(QStringLiteral("cat")) && v.document()->story()->toPlainText().startsWith(QStringLiteral("dog one")));
    }

    void aChangeInATextBoxInAnEndnoteIsCountedAndDoneAndEveryKindOfChangeInABoxIsFound()
    {
        {
            StoryParts p;
            p.body = para(run("plain"));
            p.endnote = para(run("n") + boxOf(para(run("x") + inserted(301, "in "))));
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(900, 700);
            w.show();
            w.setDocument(open(makeDocxWithStories(p)), QString());
            write::WriteDoc *doc = w.document();
            QCOMPARE(textBoxChangeCount(*doc), 1);
            QVERIFY(documentHasRevisions(*doc));
            w.act(QStringLiteral("review.acceptAll"))->trigger();
            QVERIFY2(w.statusBar()->currentMessage().startsWith(QStringLiteral("1 change accepted.")), qPrintable(w.statusBar()->currentMessage()));
            QCOMPARE(textBoxChangeCount(*doc), 0);
            QVERIFY2(!partOf(savedByWindow(w), "/word/endnotes.xml").contains("<w:ins "), "the endnote's box still holds the change");
        }
        // A box whose only change is the record of a numbering change: listed from a plain box, counted for a grouped one, and done by Accept All in both.
        const QByteArray numbered = para(run("x"), numPr(1, 0, "<w:numberingChange" + rev(41) + " w:original=\"\"/>"));
        {
            auto doc = open(makeDocxNumbered(para(run("a") + boxOf(numbered))));
            const QVector<StoryRevision> all = documentRevisions(*doc);
            QCOMPARE(all.size(), 1);
            QCOMPARE(all[0].revision.kind, Revision::NumberingChanged);
            QVERIFY(all[0].container.startsWith(QStringLiteral("box:")));
        }
        for (const bool accept : {true, false}) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(900, 700);
            w.show();
            w.setDocument(open(makeDocxNumbered(para(run("a") + boxOf(numbered, true)))), QString());
            write::WriteDoc *doc = w.document();
            QCOMPARE(textBoxChangeCount(*doc), 1);
            QVERIFY(w.act(QStringLiteral("review.acceptAll"))->isEnabled());
            w.act(QString::fromLatin1(accept ? "review.acceptAll" : "review.rejectAll"))->trigger();
            QVERIFY2(w.statusBar()->currentMessage().startsWith(accept ? QStringLiteral("1 change accepted.") : QStringLiteral("1 change rejected.")), qPrintable(w.statusBar()->currentMessage()));
            QVERIFY2(!documentXml(savedByWindow(w)).contains("numberingChange"), "the record is still in the box");
            QCOMPARE(textBoxChangeCount(*doc), 0);
        }
        // A box inside a box is counted, and the line of the pane says it is reached by Accept All and Reject All.
        {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(900, 700);
            w.show();
            w.setDocument(open(makeDocx(para(run("a") + boxOf(para(run("o") + boxOf(para(inserted(301, "deep")))))))), QString());
            write::WriteDoc *doc = w.document();
            QCOMPARE(textBoxChangeCount(*doc), 1);
            w.act(QStringLiteral("review.reviewingPane"))->trigger();
            ReviewPane *pane = w.reviewPane();
            QVERIFY(pane);
            pane->showPage(ReviewPane::Changes);
            pane->refresh();
            QLabel *line = pane->findChild<QLabel *>(QStringLiteral("textBoxLine"));
            QVERIFY(line && !line->isHidden());
            QVERIFY2(line->text().contains(QStringLiteral("Accept All")) && line->text().contains(QStringLiteral("Reject All")), qPrintable(line->text()));
            w.act(QStringLiteral("review.acceptAll"))->trigger();
            QVERIFY2(w.statusBar()->currentMessage().startsWith(QStringLiteral("1 change accepted.")), qPrintable(w.statusBar()->currentMessage()));
            QVERIFY(!documentXml(savedByWindow(w)).contains("<w:ins "));
        }
    }

    void nextAndPreviousInAnOpenTextBoxGoOnFromTheCaretAndNotFromTheChangeLastVisited()
    {
        const QByteArray body = para(run("a") + boxOf(para(run("x") + inserted(301, "aa") + run("y") + inserted(302, "bb") + run("z") + inserted(303, "cc"))));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        QCOMPARE(documentRevisions(*w.document()).size(), 3);
        w.act(QStringLiteral("review.nextChange"))->trigger();
        QVERIFY(w.view()->editingShapeText());
        QCOMPARE(plainSelection(w.view()->shapeEditor()->textCursor()), QStringLiteral("aa"));
        w.act(QStringLiteral("review.nextChange"))->trigger();
        QCOMPARE(plainSelection(w.view()->shapeEditor()->textCursor()), QStringLiteral("bb"));
        // The caret moved to the start of the words: Next is the first change, not the one after "bb".
        QTextCursor c(w.view()->shapeEditor()->document());
        c.setPosition(0);
        w.view()->shapeEditor()->setTextCursor(c);
        w.act(QStringLiteral("review.nextChange"))->trigger();
        QVERIFY(w.view()->editingShapeText());
        QCOMPARE(plainSelection(w.view()->shapeEditor()->textCursor()), QStringLiteral("aa"));
        // With the caret left where the last visit put it, Next goes on to the next one.
        w.act(QStringLiteral("review.nextChange"))->trigger();
        QCOMPARE(plainSelection(w.view()->shapeEditor()->textCursor()), QStringLiteral("bb"));
        // Moved to the end of the words, Previous is the last change.
        c.movePosition(QTextCursor::End);
        w.view()->shapeEditor()->setTextCursor(c);
        w.act(QStringLiteral("review.previousChange"))->trigger();
        QCOMPARE(plainSelection(w.view()->shapeEditor()->textCursor()), QStringLiteral("cc"));
    }

    void theFirstNextFromTheVeryStartOfAStoryDoesNotSkipAChangeThatBeginsThere()
    {
        StoryParts p;
        p.body = para(inserted(1, "first ") + run("then ") + inserted(2, "second"));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(makeDocxWithStories(p)), QString());
        QTextCursor start(w.document()->story());
        start.setPosition(0);
        w.view()->setCursor(start);
        w.act(QStringLiteral("review.nextChange"))->trigger();
        QCOMPARE(plainSelection(w.view()->cursor()), QStringLiteral("first "));
        w.act(QStringLiteral("review.nextChange"))->trigger();
        QCOMPARE(plainSelection(w.view()->cursor()), QStringLiteral("second"));
    }

    void theFirstNextFromTheVeryStartOfAHeaderDoesNotSkipAChangeThatBeginsThere()
    {
        StoryParts p;
        p.body = para(run("plain"));
        p.header = para(inserted(33, "hd ") + run("mid ") + inserted(34, "hx"));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(makeDocxWithStories(p)), QString());
        QVERIFY(w.view()->enterHeaderFooter(0, false));
        QTextCursor top(w.view()->cursor());
        top.setPosition(0);
        w.view()->setCursor(top);
        QVERIFY(w.view()->inHeaderFooter());
        w.act(QStringLiteral("review.nextChange"))->trigger();
        QVERIFY(w.view()->inHeaderFooter());
        QCOMPARE(plainSelection(w.view()->cursor()), QStringLiteral("hd "));
    }

    void thePagesDrawTheFormattingMarkForNumberingAndSectionChangesAndNoInsertionBar()
    {
        const MarkupGuard guard;
        tp::revisionMarkup().bars = tp::RevisionMarkup::BarsLeft;
        ++tp::revisionMarkup().generation;
        const QByteArray body = para(run("numbered"), numPr(1, 0, "<w:ins" + rev(51) + "/>")) + para(run("tail")) + sectionProps(11906, 16838, sectionChange(52, 12240, 15840));
        for (const int what : {0, 1, 2}) {
            auto doc = open(makeDocxNumbered(what == 1 ? para(run("numbered"), numPr(1, 0, "<w:ins" + rev(51) + "/>")) : what == 2 ? para(run("tail")) + sectionProps(11906, 16838, sectionChange(52, 12240, 15840)) : body));
            QVERIFY(doc);
            doc->pager().paginate(0);
            const auto page = doc->pager().materialize(0);
            QVERIFY(page);
            QImage image(612, 792, QImage::Format_RGB32);
            image.fill(Qt::white);
            QPainter painter(&image);
            LayoutCache cache;
            // Formatting bars only: the numbering and the section change are formatting, so they have the bar.
            write::MarkupMarks formatOnly;
            formatOnly.formatBars = true;
            const write::MarkupCounts f = write::paintMarkupMarks(&painter, *page, &cache, *doc, formatOnly);
            QVERIFY2(f.bars > 0, qPrintable(QStringLiteral("what %1: %2 bars").arg(what).arg(f.bars)));
            // Insertion bars only: they are not insertions, so there is none.
            write::MarkupMarks insertionsOnly;
            insertionsOnly.changeBars = true;
            QCOMPARE(write::paintMarkupMarks(&painter, *page, &cache, *doc, insertionsOnly).bars, 0);
            painter.end();
        }
    }

    void textBoxStoriesAreNotMadeAgainForEveryEditOfTheTextAndAreCapped()
    {
        {
            const QByteArray box = boxOf(para(run("x") + inserted(301, "in ")));
            auto doc = open(makeDocx(para(run("a") + box + run(" b") + box + run(" c") + box)));
            QVERIFY(doc);
            QStringList before;
            for (const StoryRevision &sr : documentRevisions(*doc)) before << sr.container;
            QCOMPARE(before.size(), 3);
            const qint64 built = boxStoriesBuiltForTest();
            // Typing in the text before the boxes moves them: the stories of boxes whose drawings are as they were are kept, and found at their new places.
            for (int i = 0; i < 5; ++i) {
                QTextCursor c(doc->story());
                c.setPosition(0);
                c.insertText(QStringLiteral("zz"));
                QStringList now;
                for (const StoryRevision &sr : documentRevisions(*doc)) now << sr.container;
                QCOMPARE(now.size(), 3);
                QCOMPARE(now[0].mid(4).toInt(), before[0].mid(4).toInt() + 2 * (i + 1));
            }
            QCOMPARE(boxStoriesBuiltForTest(), built);
        }
        // No more than kMostBoxStories boxes are listed as words; the rest are counted, and Accept All does all of them.
        const int total = kMostBoxStories + 3;
        QByteArray body;
        for (int i = 0; i < total; ++i) body += para(run("p") + boxOf(para(run("x") + inserted(1000 + i, "in "))));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        write::WriteDoc *doc = w.document();
        QVERIFY(doc);
        QCOMPARE(documentRevisions(*doc).size(), kMostBoxStories);
        QCOMPARE(textBoxChangeCount(*doc), 3);
        w.act(QStringLiteral("review.acceptAll"))->trigger();
        QVERIFY2(w.statusBar()->currentMessage().startsWith(QString::number(total) + QStringLiteral(" changes accepted.")), qPrintable(w.statusBar()->currentMessage()));
        QVERIFY(!documentXml(savedByWindow(w)).contains("<w:ins "));
    }

    void changesNestedPastTheReadersCapAreKeptAsTheyWereAndTheRestResolved()
    {
        // The reader follows 24 levels of containers (kMaxContainerDepth in wmlread.cpp); what is nested deeper is kept as the XML it is.
        const int depth = 70, cap = 24;
        QByteArray open_, close_;
        for (int i = 0; i < depth; ++i) {
            open_ += "<w:ins" + rev(i + 1) + ">";
            close_ += "</w:ins>";
        }
        auto doc = open(makeDocx(para(run("a") + open_ + run("deep") + close_ + run("b"))));
        QVERIFY(doc);
        const int found = revisionCount(doc->story());
        QCOMPARE(found, cap);
        // Every level is in the saved file.
        QCOMPARE(documentXml(doc->toDocx()).count("<w:ins "), depth);
        QCOMPARE(textWithDeletions(*doc), QStringLiteral("ab"));
        QCOMPARE(acceptAll(*doc), cap);
        QCOMPARE(revisionCount(doc->story()), 0);
        QByteArray x = documentXml(doc->toDocx());
        QCOMPARE(x.count("<w:ins "), depth - cap);   // (the levels past the cap stay as they were)
        QVERIFY(x.contains("deep"));
        QVERIFY(doc->undo());
        QCOMPARE(revisionCount(doc->story()), cap);
        QCOMPARE(rejectAll(*doc), cap);
        x = documentXml(doc->toDocx());
        QVERIFY2(!x.contains("<w:ins ") && !x.contains("deep"), "rejecting the outermost insertion takes what is inside it, the piece too");
    }

    // Reject in the words of a text box on a change of look whose earlier look the file did not keep says so at once (as it does in the text), and leaves no count to show at a later Reject.
    void rejectingInATextBoxTellsThePersonAtOnceAndLeavesNoCountBehind()
    {
        const QByteArray unknown = "<w:r><w:rPr><w:b/><w:rPrChange xmlns:jol=\"https://www.jeffoffice.com/ns/old-look\"" + rev(310) + " jol:unknown=\"1\"><w:rPr><w:b/></w:rPr></w:rPrChange></w:rPr><w:t>boxed</w:t></w:r>";
        const QByteArray body = para(run("a") + boxOf(para(unknown + inserted(311, " added"))) + run(" b") + inserted(312, " late"));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        write::WriteDoc *doc = w.document();
        QVERIFY(w.act(QStringLiteral("review.reject")));
        int formatInBox = 0;
        for (const StoryRevision &r : documentRevisions(*doc))
            if (r.container.startsWith(QStringLiteral("box:")) && r.revision.kind == Revision::Format) ++formatInBox;
        QCOMPARE(formatInBox, 1);
        // The change in the box is the one visited (the first of the box's, by place), then Reject.
        w.act(QStringLiteral("review.nextChange"))->trigger();
        w.act(QStringLiteral("review.nextChange"))->trigger();
        w.statusBar()->clearMessage();
        w.act(QStringLiteral("review.reject"))->trigger();
        QVERIFY2(w.statusBar()->currentMessage().contains(QStringLiteral("did not keep how some of the text looked before")), qPrintable(w.statusBar()->currentMessage()));
        QCOMPARE(takeRejectedWithoutEarlierLook(*doc), 0);
    }

    void changesNestedPastTheWritersCapInATextBoxAreKeptAndTheRestResolved()
    {
        // A text box is resolved on its XML, which is followed 64 levels deep (kMostDepth in reviewxml.cpp): the box (a pict, a shape, a textbox, the content, a paragraph) takes 4 of them,
        // so the insertions of the first 60 levels are accepted and the 10 inside the 61st stay as they were.
        const int depth = 70;
        QByteArray open_, close_;
        for (int i = 0; i < depth; ++i) {
            open_ += "<w:ins" + rev(i + 1) + ">";
            close_ += "</w:ins>";
        }
        const QByteArray pict = "<w:r><w:pict xmlns:v=\"urn:schemas-microsoft-com:vml\"><v:shape style=\"width:100pt;height:40pt\"><v:textbox><w:txbxContent><w:p>" + open_ + "<w:r><w:t>deep</w:t></w:r>" + close_ + "</w:p></w:txbxContent></v:textbox></v:shape></w:pict></w:r>";
        const QByteArray resolved = resolveChangesInXml(pict.mid(pict.indexOf("<w:pict"), pict.lastIndexOf("</w:pict>") + 9 - pict.indexOf("<w:pict")), true);
        QCOMPARE(resolved.count("<w:ins "), 10);
        QVERIFY(resolved.contains("deep"));
        const QByteArray rejected = resolveChangesInXml(pict.mid(pict.indexOf("<w:pict"), pict.lastIndexOf("</w:pict>") + 9 - pict.indexOf("<w:pict")), false);
        QVERIFY2(!rejected.contains("<w:ins ") && !rejected.contains("deep"), "rejecting the outermost insertion takes what is inside it");
        // The same through Accept All of a document: the box is made again from the XML that was resolved.
        auto doc = open(makeDocx(para(run("a") + pict + run("b"))));
        QVERIFY(doc);
        QCOMPARE(documentXml(doc->toDocx()).count("<w:ins "), depth);
        acceptAll(*doc);
        const QByteArray x = documentXml(doc->toDocx());
        QCOMPARE(x.count("<w:ins "), 10);
        QVERIFY(x.contains("deep"));
    }

    // ---------------------------------------------------------------- hostile files
    void manyChangesInOneParagraphAreResolvedWithoutTrouble()
    {
        QByteArray content;
        const int n = 20000;
        for (int i = 0; i < n; ++i) content += i % 2 ? deleted(2 * i, "d") : inserted(2 * i, "i");
        auto doc = open(makeDocx(para(content)));
        QVERIFY(doc);
        QCOMPARE(revisionCount(doc->story()), n);
        QCOMPARE(rejectAll(*doc), n);
        QCOMPARE(textWithDeletions(*doc).size(), n / 2);
        QVERIFY(doc->undo());
        QCOMPARE(revisionCount(doc->story()), n);
        QCOMPARE(acceptAll(*doc), n);
        QCOMPARE(textWithDeletions(*doc).size(), n / 2);
    }

    // ---------------------------------------------------------------- Compare: moves and formatting

    void compareFindsAMovedParagraphAsOneMovePairBothWays()
    {
        const QByteArray one = para(run("Intro")) + para(run(kMoveText)) + para(run("Middle one")) + para(run("Middle two")) + para(run("Closing"));
        const QByteArray two = para(run("Intro")) + para(run("Middle one")) + para(run("Middle two")) + para(run(kMoveText)) + para(run("Closing"));
        for (const bool forward : {true, false}) {
            const QByteArray a = forward ? one : two, b = forward ? two : one;
            auto result = compared(a, b);
            QVERIFY(result);
            const QByteArray saved = documentXml(result->toDocx());
            QCOMPARE(countOf(saved, "</w:moveFrom>"), 1);
            QCOMPARE(countOf(saved, "</w:moveTo>"), 1);
            QCOMPARE(countOf(saved, "<w:moveFromRangeStart"), 1);
            QCOMPARE(countOf(saved, "<w:moveToRangeStart"), 1);
            QCOMPARE(countOf(saved, "<w:ins "), 0);
            QCOMPARE(countOf(saved, "<w:del "), 0);
            const auto nameOf = [&](const char *tag) {
                const int at = saved.indexOf(tag);
                const int n = saved.indexOf("w:name=\"", at);
                return saved.mid(n, saved.indexOf('"', n + 8) - n);
            };
            QVERIFY(!nameOf("<w:moveFromRangeStart").isEmpty());
            QCOMPARE(nameOf("<w:moveFromRangeStart"), nameOf("<w:moveToRangeStart"));
            QVector<Revision::Kind> kinds;
            for (const Revision &r : revisionsIn(result->story())) kinds << r.kind;
            QVERIFY(kinds.contains(Revision::MovedFrom) && kinds.contains(Revision::MovedTo));
            verifyAcceptsAndRejects(a, b);
        }
    }

    void aMovedParagraphWithOneWordChangedIsStillAMove()
    {
        const QByteArray one = para(run("Intro")) + para(run("alpha bravo charlie delta echo foxtrot golf hotel india juliet kilo lima mike")) + para(run("Middle one")) + para(run("Closing"));
        const QByteArray two = para(run("Intro")) + para(run("Middle one")) + para(run("alpha bravo charlie delta echo foxtrot golf hotel india juliet kilo lima november")) + para(run("Closing"));
        auto result = compared(one, two);
        QVERIFY(result);
        const QByteArray saved = documentXml(result->toDocx());
        QCOMPARE(countOf(saved, "</w:moveFrom>"), 1);
        QCOMPARE(countOf(saved, "</w:moveTo>"), 1);
        verifyAcceptsAndRejects(one, two);
    }

    void aMoveShorterThanTheLimitOrTooUnlikeIsAnInsertionAndADeletion()
    {
        // eleven words moved
        const char *eleven = "alpha bravo charlie delta echo foxtrot golf hotel india juliet kilo";
        QByteArray one = para(run("Intro")) + para(run(eleven)) + para(run("Middle one")) + para(run("Closing"));
        QByteArray two = para(run("Intro")) + para(run("Middle one")) + para(run(eleven)) + para(run("Closing"));
        auto shortOne = compared(one, two);
        QVERIFY(shortOne);
        QByteArray saved = documentXml(shortOne->toDocx());
        QCOMPARE(countOf(saved, "</w:moveFrom>"), 0);
        QVERIFY(saved.contains("<w:ins ") && saved.contains("<w:del "));
        verifyAcceptsAndRejects(one, two);
        // twelve words, three of them different (75% the same)
        one = para(run("Intro")) + para(run(kMoveText)) + para(run("Middle one")) + para(run("Closing"));
        two = para(run("Intro")) + para(run("Middle one")) + para(run("alpha bravo charlie delta echo foxtrot golf hotel x1 x2 x3 lima")) + para(run("Closing"));
        auto unlike = compared(one, two);
        QVERIFY(unlike);
        saved = documentXml(unlike->toDocx());
        QCOMPARE(countOf(saved, "</w:moveFrom>"), 0);
        QVERIFY(saved.contains("<w:ins ") && saved.contains("<w:del "));
        verifyAcceptsAndRejects(one, two);
        // the option off: a move that would be found is not
        const QByteArray m1 = para(run("Intro")) + para(run(kMoveText)) + para(run("Middle one")) + para(run("Closing"));
        const QByteArray m2 = para(run("Intro")) + para(run("Middle one")) + para(run(kMoveText)) + para(run("Closing"));
        CompareOptions off;
        off.detectMoves = false;
        saved = documentXml(compared(m1, m2, off)->toDocx());
        QCOMPARE(countOf(saved, "</w:moveFrom>"), 0);
        QVERIFY(saved.contains("<w:ins "));
        QCOMPARE(countOf(documentXml(compared(m1, m2)->toDocx()), "</w:moveFrom>"), 1);
    }

    void aWordMadeBoldIsOneChangeOfFormattingThatRejectsToTheOldLook()
    {
        const QByteArray one = para(run("The quick brown fox jumps."));
        const QByteArray two = para(run("The ") + boldRun("quick") + run(" brown fox jumps."));
        int changes = 0;
        auto result = compared(one, two, CompareOptions(), nullptr, &changes);
        QVERIFY(result);
        QCOMPARE(changes, 1);
        const QByteArray saved = documentXml(result->toDocx());
        QCOMPARE(countOf(saved, "<w:rPrChange"), 1);
        QCOMPARE(countOf(saved, "<w:ins "), 0);
        QCOMPARE(countOf(saved, "<w:del "), 0);
        QVector<Revision> format;
        for (const Revision &r : revisionsIn(result->story()))
            if (r.kind == Revision::Format) format << r;
        QCOMPARE(format.size(), 1);
        auto boldOf = [](WriteDoc &d) {
            for (QTextBlock::iterator it = d.story()->begin().begin(); !it.atEnd(); ++it)
                if (it.fragment().text().contains(QLatin1String("quick"))) return it.fragment().charFormat().fontWeight() >= QFont::DemiBold;
            return false;
        };
        QVERIFY(boldOf(*result));
        auto rejected = open(result->toDocx());
        rejectAll(*rejected);
        QCOMPARE(bodyTexts(*rejected), bodyTexts(*open(makeDocx(one))));
        auto accepted = open(result->toDocx());
        acceptAll(*accepted);
        QVERIFY(boldOf(*accepted));
        QCOMPARE(revisionCount(accepted->story()), 0);
        // the option off: no change at all
        CompareOptions off;
        off.compareFormatting = false;
        int offChanges = -1;
        auto none = compared(one, two, off, nullptr, &offChanges);
        QCOMPARE(offChanges, 0);
        QCOMPARE(revisionCount(none->story()), 0);
    }

    void sameTextInTheSameLookIsNoChangeAndAParagraphSettingChangeIsOne()
    {
        int changes = -1;
        const QByteArray same = para(run("Plain ") + boldRun("bold")) + para(run("Second"), "<w:jc w:val=\"left\"/>");
        auto r = compared(same, same, CompareOptions(), nullptr, &changes);
        QCOMPARE(changes, 0);
        QCOMPARE(revisionCount(r->story()), 0);
        const QByteArray one = para(run("Plain ") + boldRun("bold")) + para(run("Second"));
        const QByteArray two = para(run("Plain ") + boldRun("bold")) + para(run("Second"), "<w:jc w:val=\"center\"/><w:ind w:left=\"720\"/>");
        auto result = compared(one, two, CompareOptions(), nullptr, &changes);
        QCOMPARE(changes, 1);
        const QByteArray saved = documentXml(result->toDocx());
        QCOMPARE(countOf(saved, "<w:pPrChange"), 1);
        QCOMPARE(countOf(saved, "<w:rPrChange"), 0);
        auto rejected = open(result->toDocx());
        rejectAll(*rejected);
        QCOMPARE(rejected->story()->findBlockByNumber(1).blockFormat().leftMargin(), 0.0);
        QVERIFY(rejected->story()->findBlockByNumber(1).blockFormat().alignment() != Qt::AlignHCenter);
        auto accepted = open(result->toDocx());
        acceptAll(*accepted);
        QCOMPARE(accepted->story()->findBlockByNumber(1).blockFormat().alignment(), Qt::AlignHCenter);
        QVERIFY(accepted->story()->findBlockByNumber(1).blockFormat().leftMargin() > 0);
    }

    void formattingOfWordsThatStayIsComparedAlongsideChangedWords()
    {
        const QByteArray one = para(run("The quick brown fox jumps."));
        const QByteArray two = para(run("The ") + boldRun("quick") + run(" red fox jumps."));
        auto result = compared(one, two);
        const QByteArray saved = documentXml(result->toDocx());
        QCOMPARE(countOf(saved, "<w:rPrChange"), 1);
        QVERIFY(saved.contains("<w:ins ") && saved.contains("<w:del "));
        auto accepted = open(result->toDocx());
        acceptAll(*accepted);
        QCOMPARE(bodyTexts(*accepted), (QStringList{"The quick red fox jumps."}));
    }

    void theCompareDialogHasChecksForMovesAndFormattingThatSetTheOptions()
    {
        CompareOptions o;
        QString path;
        bool accepted = false;
        withDialog([&] { accepted = compareDialog(nullptr, &path, &o); }, QStringLiteral("compareDialog"), [](QDialog *d) {
            auto *moves = d->findChild<QCheckBox *>(QStringLiteral("compareDetectMoves"));
            auto *looks = d->findChild<QCheckBox *>(QStringLiteral("compareFormatting"));
            QVERIFY(moves && looks);
            QVERIFY(moves->isChecked() && looks->isChecked());   // (both on by default)
            moves->setChecked(false);
            looks->setChecked(false);
            d->findChild<QLineEdit *>(QStringLiteral("revisedPath"))->setText(QStringLiteral("revised.docx"));
        });
        QVERIFY(accepted);
        QVERIFY(!o.detectMoves && !o.compareFormatting);
        QCOMPARE(path, QStringLiteral("revised.docx"));
    }

    // With JO_SHOT_DIR set: a picture of a compared document that has a move and a change of formatting; skipped otherwise.
    void pictureOfAComparedDocumentWithAMoveAndAChangeOfFormatting()
    {
        const QString dir = qEnvironmentVariable("JO_SHOT_DIR");
        if (dir.isEmpty()) QSKIP("JO_SHOT_DIR is not set");
        jp::applyUiTheme(1);
        MarkupGuard guard;
        tp::revisionMarkup().formatting = tp::RevisionMarkup::FmtColorOnly;   // (so that a run whose look changed is drawn in the person's color)
        ++tp::revisionMarkup().generation;
        const QByteArray one = para(run("Quarterly summary")) + para(run("The garden committee met in March to plan the spring planting.")) +
                               para(run("Volunteers are asked to bring gloves, a trowel, and a water bottle to every work day, and to sign in at the shed.")) + para(run("Seeds will be shared at the April meeting."));
        const QByteArray two = para(run("Quarterly summary")) + para(run("The garden committee met in ") + boldRun("March") + run(" to plan the spring planting.")) +
                               para(run("Seeds will be shared at the April meeting.")) +
                               para(run("Volunteers are asked to bring gloves, a trowel, and a water bottle to every work day, and to sign in at the shed."));
        auto result = compared(one, two);
        QVERIFY(result);
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(1100, 640);
        w.show();
        w.setDocument(std::move(result), QString());
        w.act(QStringLiteral("review.view.all"))->trigger();
        if (!w.act(QStringLiteral("review.show.formatting"))->isChecked()) w.act(QStringLiteral("review.show.formatting"))->trigger();
        QCoreApplication::processEvents();
        w.grab().save(dir + QStringLiteral("/compare-move-and-format.png"));
    }

    void aComparedDocumentWithAMoveAndAFormattingChangeSurvivesSavingAsOdt()
    {
        const QByteArray one = para(run("Intro")) + para(run(kMoveText)) + para(run("Middle one")) + para(run("The quick brown fox.")) + para(run("Closing"));
        const QByteArray two = para(run("Intro")) + para(run("Middle one")) + para(run(kMoveText)) + para(run("The ") + boldRun("quick") + run(" brown fox.")) + para(run("Closing"));
        auto result = compared(one, two);
        QVERIFY(result);
        QString err;
        const QByteArray odt = result->toOdt(&err);
        QVERIFY2(!odt.isEmpty(), qPrintable(err));
        auto original = open(makeDocx(one)), revised = open(makeDocx(two));
        auto back = WriteDoc::fromOdt(odt, &err);
        QVERIFY2(back, qPrintable(err));
        QVERIFY(revisionCount(back->story()) > 0);
        auto boldOf = [](const WriteDoc &d) {
            for (QTextBlock b = d.story()->begin(); b.isValid(); b = b.next())
                for (QTextBlock::iterator it = b.begin(); !it.atEnd(); ++it)
                    if (it.fragment().text().contains(QLatin1String("quick"))) return it.fragment().charFormat().fontWeight() >= QFont::DemiBold;
            return false;
        };
        // (What .odt keeps of a moved paragraph's other half is one paragraph with nothing in it, where it was taken from or put in, as for any insertion or deletion; it keeps no record of the old look.
        // So each text is exactly the expected one with that one empty paragraph, and the moved words are in it once.)
        auto withEmpty = [](QStringList texts, int at) {
            texts.insert(at, QString());
            return texts;
        };
        QVERIFY(boldOf(*back));   // (the new look is kept)
        auto rejected = WriteDoc::fromOdt(odt, &err);
        rejectAll(*rejected);
        QCOMPARE(bodyTexts(*rejected), withEmpty(bodyTexts(*original), 3));
        QCOMPARE(bodyTexts(*rejected).count(QString::fromLatin1(kMoveText)), 1);
        acceptAll(*back);
        QCOMPARE(bodyTexts(*back), withEmpty(bodyTexts(*revised), 1));
        QCOMPARE(bodyTexts(*back).count(QString::fromLatin1(kMoveText)), 1);
        QVERIFY(boldOf(*back));
        QCOMPARE(revisionCount(back->story()), 0);
    }

    // A move that goes past a paragraph whose words change: the words' places are those of the paragraph as it was, so the changes are made from the last place to the first.
    void aParagraphMovedPastOneWithChangedWordsIsAMoveAndAcceptsAndRejectsRight()
    {
        const QByteArray fox = para(run("The quick brown fox jumps over the dog"));
        const QByteArray one = para(run("Intro")) + para(run(kMoveText)) + fox + para(run("Closing"));
        const QByteArray two = para(run("Intro")) + para(run("The quick red fox jumps over the dog")) + para(run("Closing")) + para(run(kMoveText));
        auto result = compared(one, two);
        QVERIFY(result);
        QCOMPARE(countOf(documentXml(result->toDocx()), "</w:moveFrom>"), 1);
        verifyAcceptsAndRejects(one, two);
        // with the look of a word changed as well
        const QByteArray bold = para(run("The ") + boldRun("quick") + run(" red fox jumps over the dog"));
        const QByteArray three = para(run("Intro")) + bold + para(run("Closing")) + para(run(kMoveText));
        auto withLook = compared(one, three);
        QVERIFY(withLook);
        const QByteArray saved = documentXml(withLook->toDocx());
        QCOMPARE(countOf(saved, "</w:moveFrom>"), 1);
        QCOMPARE(countOf(saved, "<w:rPrChange"), 1);
        verifyAcceptsAndRejects(one, three);
    }

    void aMoveNextToAnInsertedParagraphInTheSameGapAcceptsAndRejectsRight()
    {
        const QByteArray one = para(run("Intro")) + para(run(kMoveText)) + para(run("The quick brown fox jumps over the dog")) + para(run("Closing"));
        const QByteArray two = para(run("Intro")) + para(run("The quick red fox jumps over the dog")) + para(run("Closing")) + para(run("A paragraph that is new")) + para(run(kMoveText));
        auto result = compared(one, two);
        QVERIFY(result);
        const QByteArray saved = documentXml(result->toDocx());
        QCOMPARE(countOf(saved, "</w:moveFrom>"), 1);
        QVERIFY(saved.contains("<w:ins "));
        verifyAcceptsAndRejects(one, two);
        const QByteArray three = para(run("Intro")) + para(run("The quick red fox jumps over the dog")) + para(run("Closing")) + para(run(kMoveText)) + para(run("A paragraph that is new"));
        verifyAcceptsAndRejects(one, three);
    }

    void aParagraphMovedToTheVeryStartIsAMoveAndAcceptsAndRejectsRight()
    {
        const QByteArray one = para(run("Intro")) + para(run("Middle one")) + para(run(kMoveText)) + para(run("Closing"));
        const QByteArray two = para(run(kMoveText)) + para(run("Intro")) + para(run("Middle one")) + para(run("Closing"));
        auto result = compared(one, two);
        QVERIFY(result);
        const QByteArray saved = documentXml(result->toDocx());
        QCOMPARE(countOf(saved, "</w:moveFrom>"), 1);
        QCOMPARE(countOf(saved, "</w:moveTo>"), 1);
        verifyAcceptsAndRejects(one, two);
    }

    void aParagraphWithTheSameWordsInAnotherOrderIsNotAMove()
    {
        // "dog bites man" for "man bites dog", with nine words the same, in twelve: the words are the same, but 83% of them in order
        const QByteArray one = para(run("Intro")) + para(run("dog bites man p1 p2 p3 p4 p5 p6 p7 p8 p9")) + para(run("Middle one")) + para(run("Closing"));
        const QByteArray two = para(run("Intro")) + para(run("Middle one")) + para(run("man bites dog p1 p2 p3 p4 p5 p6 p7 p8 p9")) + para(run("Closing"));
        auto result = compared(one, two);
        QVERIFY(result);
        const QByteArray saved = documentXml(result->toDocx());
        QCOMPARE(countOf(saved, "</w:moveFrom>"), 0);
        QVERIFY(saved.contains("<w:ins ") && saved.contains("<w:del "));
        verifyAcceptsAndRejects(one, two);
        // all twelve words in the reverse order
        QStringList w;
        for (int i = 0; i < 12; ++i) w << QStringLiteral("w%1").arg(i);
        QStringList r = w;
        std::reverse(r.begin(), r.end());
        const QByteArray three = para(run("Intro")) + para(run(qPrintable(w.join(QLatin1Char(' '))))) + para(run("Middle one")) + para(run("Closing"));
        const QByteArray four = para(run("Intro")) + para(run("Middle one")) + para(run(qPrintable(r.join(QLatin1Char(' '))))) + para(run("Closing"));
        QCOMPARE(countOf(documentXml(compared(three, four)->toDocx()), "</w:moveFrom>"), 0);
        verifyAcceptsAndRejects(three, four);
        QVERIFY(testContext().work.moveCells > 0);   // (the order was looked at: the words are the same)
        // the order is looked at only for what passed the words: twelve words of each, none the same, are not
        QStringList other;
        for (int i = 0; i < 12; ++i) other << QStringLiteral("x%1").arg(i);
        const QByteArray five = para(run("Intro")) + para(run("Middle one")) + para(run(qPrintable(other.join(QLatin1Char(' '))))) + para(run("Closing"));
        compared(three, five);
        QVERIFY(testContext().work.moveComparisons > 0);
        QCOMPARE(testContext().work.moveCells, qint64(0));
    }

    void theWordsToTellTheOrderOfAreCounted()
    {
        CompareLimitsGuard guard;
        const QByteArray one = para(run("Intro")) + para(run("alpha bravo charlie delta echo foxtrot golf hotel india juliet kilo lima mike")) + para(run("Middle one")) + para(run("Closing"));
        const QByteArray two = para(run("Intro")) + para(run("Middle one")) + para(run("alpha bravo charlie delta echo foxtrot golf hotel india juliet kilo lima november")) + para(run("Closing"));
        QString note;
        auto found = compared(one, two, CompareOptions(), &note);
        QVERIFY(note.isEmpty());
        QCOMPARE(testContext().work.moves, qint64(1));
        QVERIFY(testContext().work.moveCells > 0);
        testContext().limits.moveCells = 1;
        auto cut = compared(one, two, CompareOptions(), &note);
        QVERIFY(note.contains(QStringLiteral("Too many changes")));
        QCOMPARE(testContext().work.moves, qint64(0));
        QCOMPARE(testContext().work.moveCells, qint64(0));
        verifyAcceptsAndRejects(one, two);
    }

    // The words that differ in a moved paragraph are changes inside the move.
    void aMovedParagraphWithWordsChangedShowsThemAsChangesInsideTheMove()
    {
        const QByteArray one = para(run("Intro")) + para(run("alpha bravo charlie delta echo foxtrot golf hotel india juliet kilo lima mike")) + para(run("Middle one")) + para(run("Closing"));
        const QByteArray two = para(run("Intro")) + para(run("Middle one")) + para(run("alpha bravo charlie delta echo foxtrot golf hotel india juliet kilo lima november")) + para(run("Closing"));
        auto result = compared(one, two);
        QVERIFY(result);
        QStringList inserted, deleted;
        bool moveTo = false;
        for (const Revision &r : revisionsIn(result->story())) {
            if (r.kind == Revision::Insertion) inserted << revisionText(result->story(), r);
            if (r.kind == Revision::Deletion) deleted << revisionText(result->story(), r);
            moveTo = moveTo || r.kind == Revision::MovedTo;
        }
        QVERIFY(moveTo);
        QCOMPARE(inserted, (QStringList{"november"}));
        QCOMPARE(deleted, (QStringList{"mike"}));
        verifyAcceptsAndRejects(one, two);
        // and kept through saving: the same changes after the file is read again
        auto again = open(result->toDocx());
        QVERIFY(again);
        QCOMPARE(revisionCount(again->story()), revisionCount(result->story()));
        auto rejected = open(result->toDocx());
        rejectAll(*rejected);
        QCOMPARE(bodyTexts(*rejected), bodyTexts(*open(makeDocx(one))));
        auto accepted = open(result->toDocx());
        acceptAll(*accepted);
        QCOMPARE(bodyTexts(*accepted), bodyTexts(*open(makeDocx(two))));
        // several places in one moved paragraph, one of them at its start and one at its end
        const QByteArray three = para(run("Intro")) + para(run("zero alpha bravo charlie delta echo foxtrot golf hotel india juliet kilo lima mike november oscar papa quebec romeo sierra tango")) +
                                 para(run("Middle one")) + para(run("Closing"));
        const QByteArray four = para(run("Intro")) + para(run("Middle one")) + para(run("one alpha bravo charlie delta echo foxtrot golf hotel india juliet kilo lima mike november oscar papa quebec romeo sierra uniform")) +
                                para(run("Closing"));
        auto many = compared(three, four);
        QCOMPARE(countOf(documentXml(many->toDocx()), "</w:moveFrom>"), 1);
        verifyAcceptsAndRejects(three, four);
    }

    void aMovedParagraphWhoseCaseOrSpacesChangedShowsThatWhenTheyAreIgnored()
    {
        const QByteArray lower = para(run("Intro")) + para(run(kMoveText)) + para(run("Middle one")) + para(run("Closing"));
        const QByteArray upper = para(run("Intro")) + para(run("Middle one")) + para(run("Alpha Bravo charlie delta echo foxtrot golf hotel india juliet kilo lima")) + para(run("Closing"));
        CompareOptions o;
        o.ignoreCase = true;
        auto result = compared(lower, upper, o);
        QVERIFY(result);
        QCOMPARE(countOf(documentXml(result->toDocx()), "</w:moveFrom>"), 1);
        QStringList inserted, deleted;
        for (const Revision &r : revisionsIn(result->story())) {
            if (r.kind == Revision::Insertion) inserted << revisionText(result->story(), r);
            if (r.kind == Revision::Deletion) deleted << revisionText(result->story(), r);
        }
        QVERIFY2(inserted.join(QLatin1Char('|')).contains(QStringLiteral("Alpha")), qPrintable(inserted.join(QLatin1Char('|'))));
        QVERIFY(deleted.join(QLatin1Char('|')).contains(QStringLiteral("alpha")));
        verifyAcceptsAndRejects(lower, upper, o);
        // spaces
        const QByteArray spaced = para(run("Intro")) + para(run("Middle one")) + para(run("alpha  bravo charlie delta echo foxtrot golf hotel india juliet kilo lima")) + para(run("Closing"));
        CompareOptions w;
        w.ignoreWhiteSpace = true;
        auto spacedResult = compared(lower, spaced, w);
        QVERIFY(spacedResult);
        QCOMPARE(countOf(documentXml(spacedResult->toDocx()), "</w:moveFrom>"), 1);
        QVERIFY(revisionCount(spacedResult->story()) > 4);   // (the two halves, their marks, and the spaces)
        bool anyInside = false;
        for (const Revision &r : revisionsIn(spacedResult->story())) anyInside = anyInside || r.kind == Revision::Insertion || r.kind == Revision::Deletion;
        QVERIFY(anyInside);
        verifyAcceptsAndRejects(lower, spaced, w);
        // the same paragraph in the same case and spaces: a move and nothing else
        auto plain = compared(lower, lower, o);
        QCOMPARE(revisionCount(plain->story()), 0);
        const QByteArray moved = para(run("Intro")) + para(run("Middle one")) + para(run(kMoveText)) + para(run("Closing"));
        auto pure = compared(lower, moved, o);
        for (const Revision &r : revisionsIn(pure->story())) QVERIFY(r.kind != Revision::Insertion && r.kind != Revision::Deletion);
    }

    void theLimitsAndTheWorkOfOneCompareAreItsOwn()
    {
        const QByteArray one = para(run("Intro")) + para(run(kMoveText)) + para(run("Middle one")) + para(run("Closing"));
        const QByteArray two = para(run("Intro")) + para(run("Middle one")) + para(run(kMoveText)) + para(run("Closing"));
        auto a1 = open(makeDocx(one)), b1 = open(makeDocx(two)), a2 = open(makeDocx(one)), b2 = open(makeDocx(two));
        CompareContext small, large;
        small.limits.moveBytes = 100;
        CompareOptions o;
        o.author = QStringLiteral("Reviewer");
        QString noteSmall, noteLarge;
        auto cut = compareDocumentsWith(small, *a1, *b1, o, nullptr, nullptr, {}, &noteSmall);
        auto kept = compareDocumentsWith(large, *a2, *b2, o, nullptr, nullptr, {}, &noteLarge);
        QVERIFY(cut && kept);
        QCOMPARE(small.work.moves, qint64(0));
        QCOMPARE(large.work.moves, qint64(1));
        QVERIFY(!noteSmall.isEmpty() && noteLarge.isEmpty());
        // (and the compare that has no context of its own is not held by either)
        auto plain = compareDocuments(*a2, *b2, o);
        QVERIFY(plain);
        QCOMPARE(countOf(documentXml(plain->toDocx()), "</w:moveFrom>"), 1);
    }

    void everyParagraphOfALongDocumentEditedIsStillToldApartWordByWord()
    {
        // 2000 paragraphs of 200 words, each with one word replaced in the middle: about 300 million cells of tables of lengths in all, which no total of a few tens of millions allows
        QByteArray one, two;
        for (int i = 0; i < 2000; ++i) {
            QStringList w;
            for (int k = 0; k < 200; ++k) w << QStringLiteral("p%1w%2").arg(i).arg(k);
            const QString before = w.join(QLatin1Char(' '));
            w[100] = QStringLiteral("CHANGED%1").arg(i);
            one += para(run(qPrintable(before)));
            two += para(run(qPrintable(w.join(QLatin1Char(' ')))));
        }
        QString note;
        auto result = compared(one, two, CompareOptions(), &note);
        QVERIFY(result);
        QVERIFY2(note.isEmpty(), qPrintable(note));
        QVERIFY2(testContext().work.diffCells > 60000000, qPrintable(QString::number(testContext().work.diffCells)));
        const QTextBlock last = result->story()->findBlockByNumber(1999);
        QString deleted, inserted;
        for (const Revision &r : revisionsIn(result->story(), last.position(), last.position() + last.length())) {
            if (r.kind == Revision::Deletion) deleted += revisionText(result->story(), r);
            if (r.kind == Revision::Insertion) inserted += revisionText(result->story(), r);
        }
        QCOMPARE(deleted, QStringLiteral("p1999w100"));
        QCOMPARE(inserted, QStringLiteral("CHANGED1999"));
    }

    void aChangedLookIsKeptByTheFileWithTheOldOneAndRejectsToItAfterReading()
    {
        const QByteArray plain = para(run("The quick brown fox."));
        const QByteArray bold = para(run("The ") + boldRun("quick") + run(" brown fox."));
        for (const bool toBold : {true, false}) {
            const QByteArray one = toBold ? plain : bold, two = toBold ? bold : plain;
            auto result = compared(one, two);
            QVERIFY(result);
            const QByteArray saved = documentXml(result->toDocx());
            QCOMPARE(countOf(saved, "<w:rPrChange"), 1);
            const int at = saved.indexOf("<w:rPrChange");
            const QByteArray record = saved.mid(at, saved.indexOf("</w:rPrChange>", at) - at);
            QCOMPARE(record.contains("<w:b/>"), !toBold);   // (the old properties: bold only when it was bold)
            const int runStart = saved.lastIndexOf("<w:r>", at);
            QCOMPARE(saved.mid(runStart, at - runStart).contains("<w:b/>"), toBold);   // (and the run's own: the new ones)
            // read again from the saved file
            auto again = open(result->toDocx());
            QVERIFY(again);
            QCOMPARE(revisionCount(again->story()), 1);
            auto boldOf = [](WriteDoc &d) {
                for (QTextBlock::iterator it = d.story()->begin().begin(); !it.atEnd(); ++it)
                    if (it.fragment().text().contains(QLatin1String("quick"))) return it.fragment().charFormat().fontWeight() >= QFont::DemiBold;
                return false;
            };
            QCOMPARE(boldOf(*again), toBold);
            rejectAll(*again);
            QCOMPARE(boldOf(*again), !toBold);
            QCOMPARE(bodyTexts(*again), bodyTexts(*open(makeDocx(one))));
            auto accepted = open(result->toDocx());
            acceptAll(*accepted);
            QCOMPARE(boldOf(*accepted), toBold);
        }
    }

    void changesOfAParagraphsSettingsAreCountedInTheFormattingLimit()
    {
        CompareLimitsGuard guard;
        testContext().limits.formatChanges = 2;
        QByteArray one, two;
        for (int i = 0; i < 4; ++i) {
            one += para(run(qPrintable(QStringLiteral("paragraph number %1").arg(i))));
            two += para(run(qPrintable(QStringLiteral("paragraph number %1").arg(i))), "<w:jc w:val=\"center\"/>");
        }
        QString note;
        auto result = compared(one, two, CompareOptions(), &note);
        QVERIFY(result);
        QVERIFY(note.contains(QStringLiteral("Too many changes")));
        QCOMPARE(testContext().work.formatChanges, qint64(2));
        QCOMPARE(countOf(documentXml(result->toDocx()), "<w:pPrChange"), 2);
        testContext().limits.formatChanges = 20000;
        auto all = compared(one, two, CompareOptions(), &note);
        QVERIFY(note.isEmpty());
        QCOMPARE(testContext().work.formatChanges, qint64(4));
        QCOMPARE(countOf(documentXml(all->toDocx()), "<w:pPrChange"), 4);
    }

    void aLookThatTheCompareCannotGiveIsNotCountedAsAChange()
    {
        // (a difference of the kind of underline that the Compare does not copy leaves the look as it was: no change is made, and none is counted)
        const QByteArray one = para("<w:r><w:rPr><w:u w:val=\"single\"/></w:rPr><w:t>underlined words</w:t></w:r>");
        const QByteArray two = para("<w:r><w:rPr><w:u w:val=\"double\"/></w:rPr><w:t>underlined words</w:t></w:r>");
        int changes = -1;
        auto result = compared(one, two, CompareOptions(), nullptr, &changes);
        QVERIFY(result);
        QCOMPARE(countOf(documentXml(result->toDocx()), "<w:rPrChange"), 0);
        QCOMPARE(testContext().work.formatChanges, qint64(0));
        QCOMPARE(changes, 0);
    }

    void thePiecesOfTextOfOneLookHeldToCompareLooksAreCapped()
    {
        CompareLimitsGuard guard;
        testContext().limits.formatFragments = 4;
        const QByteArray one = para(run("a b c d e f g h i j"));
        const QByteArray two = para(boldRun("a") + run(" b ") + boldRun("c") + run(" d ") + boldRun("e") + run(" f ") + boldRun("g") + run(" h i j"));
        QString note;
        auto result = compared(one, two, CompareOptions(), &note);
        QVERIFY(result);
        QVERIFY(note.contains(QStringLiteral("Too many changes")));
        QCOMPARE(testContext().work.formatFragments, qint64(4));   // (one of the first text and three of the second, and no more held)
        QCOMPARE(countOf(documentXml(result->toDocx()), "<w:rPrChange"), 0);
        verifyAcceptsAndRejects(one, two);
        testContext().limits.formatFragments = 500000;
        auto all = compared(one, two, CompareOptions(), &note);
        QVERIFY(note.isEmpty());
        QCOMPARE(testContext().work.formatFragments, qint64(9));
        QCOMPARE(countOf(documentXml(all->toDocx()), "<w:rPrChange"), 4);
    }

    // ---- Compare everywhere: stories, tables, and what can't be marked yet
    static QByteArray headerText(const QByteArray &zip, const char *part)
    {
        QByteArray x = partOf(zip, part);
        x.replace("</w:t>", " ").replace("</w:p>", "\n");
        QByteArray out;
        bool tag = false;
        for (const char c : std::as_const(x)) {
            if (c == '<') tag = true;
            else if (c == '>') tag = false;
            else if (!tag) out += c;
        }
        return out.simplified();
    }

    void compareMarksTheChangesOfHeadersFootersAndFootnotesAndTheyAcceptAndRejectToTheTwoVersions()
    {
        StoryParts a, b;
        a.body = b.body = para(run("same"));
        a.header = para(run("head one"));
        b.header = para(run("head two"));
        a.footer = b.footer = para(run("foot"));
        a.footnote = para(run("note one"));
        b.footnote = para(run("note two"));
        auto original = open(makeDocxWithStories(a)), revised = open(makeDocxWithStories(b));
        CompareContext context;
        CompareOptions o;
        o.author = QStringLiteral("Rev");
        int changes = 0;
        QString note;
        auto result = compareDocumentsWith(context, *original, *revised, o, &changes, nullptr, {}, &note);
        QVERIFY(result);
        QCOMPARE(context.work.stories, qint64(4));   // (the text, the footnote, the header, and the footer)
        QCOMPARE(context.work.notMarked, qint64(0));
        QVERIFY(note.isEmpty());
        QCOMPARE(changes, 2);   // (one replaced word in each of two stories)
        // Saved and opened again (the file's own path), the marks are in the header's and the note's parts, by the person, and nowhere else.
        const QByteArray saved = result->toDocx();
        for (const char *part : {"/word/header1.xml", "/word/footnotes.xml"}) {
            const QByteArray x = partOf(saved, part);
            QVERIFY2(x.contains("<w:ins ") && x.contains("<w:del ") && x.contains("w:author=\"Rev\""), part);
        }
        QVERIFY(!xmlHasChanges(partOf(saved, "/word/footer1.xml")));
        for (const bool accept : {true, false}) {
            auto again = open(saved);
            QVERIFY(again);
            if (accept) acceptAll(*again); else rejectAll(*again);
            const QByteArray out = again->toDocx();
            QCOMPARE(headerText(out, "/word/header1.xml"), QByteArray(accept ? "head two" : "head one"));
            QCOMPARE(headerText(out, "/word/footnotes.xml"), QByteArray(accept ? "note two" : "note one"));
        }
    }

    void theStoriesThatAreToldApartAreBoundedAndTheRestIsSaid()
    {
        StoryParts a, b;
        a.body = b.body = para(run("same"));
        a.header = para(run("head one"));
        b.header = para(run("head two"));
        a.footnote = para(run("note one"));
        b.footnote = para(run("note two"));
        auto original = open(makeDocxWithStories(a)), revised = open(makeDocxWithStories(b));
        CompareOptions o;
        o.author = QStringLiteral("Rev");
        QString note;
        int changes = 0;
        CompareContext limited;
        limited.limits.stories = 1;   // (the footnote only)
        auto result = compareDocumentsWith(limited, *original, *revised, o, &changes, nullptr, {}, &note);
        QVERIFY(result);
        QCOMPARE(limited.work.stories, qint64(2));
        QVERIFY(note.contains(QStringLiteral("Too many notes, headers, and footers")));
        QCOMPARE(changes, 1);
        QVERIFY(!xmlHasChanges(partOf(result->toDocx(), "/word/header1.xml")));
        QVERIFY(xmlHasChanges(partOf(result->toDocx(), "/word/footnotes.xml")));
        // (and with room for all, nothing is left out)
        CompareContext roomy;
        auto all = compareDocumentsWith(roomy, *original, *revised, o, &changes, nullptr, {}, &note);
        QVERIFY(all && note.isEmpty());
        QCOMPARE(changes, 2);
    }

    void aHeaderThatOnlyOneVersionHasIsCountedAsNotMarked()
    {
        StoryParts a, b;
        a.body = b.body = para(run("same"));
        b.header = para(run("new header"));
        CompareContext context;
        CompareOptions o;
        o.author = QStringLiteral("Rev");
        QString note;
        auto original = open(makeDocxWithStories(a)), revised = open(makeDocxWithStories(b));
        QVERIFY(compareDocumentsWith(context, *original, *revised, o, nullptr, nullptr, {}, &note));
        QCOMPARE(context.work.notMarked, qint64(1));
        QVERIFY(note.contains(QStringLiteral("can't mark yet")));
    }

    void aTableThatGotAColumnIsNotFlattenedAndTheDifferenceIsCounted()
    {
        const QByteArray cellsA[] = {para(run("a1")), para(run("a2")), para(run("b1")), para(run("b2"))};
        const QByteArray one = tableOf({{{}, {cellOf({}, cellsA[0]), cellOf({}, cellsA[1])}}, {{}, {cellOf({}, cellsA[2]), cellOf({}, cellsA[3])}}}, 2);
        const QByteArray two = tableOf({{{}, {cellOf({}, para(run("a1"))), cellOf({}, para(run("a2"))), cellOf({}, para(run("a3")))}},
                                        {{}, {cellOf({}, para(run("b1"))), cellOf({}, para(run("b2"))), cellOf({}, para(run("b3")))}}}, 3);
        QString note;
        int changes = 0;
        auto result = compared(one, two, CompareOptions(), &note, &changes);
        QVERIFY(result);
        QCOMPARE(testContext().work.notMarked, qint64(1));
        QVERIFY(note.contains(QStringLiteral("can't mark yet")));
        QCOMPARE(changes, 0);
        // The table is as the original had it: two rows of two cells, one paragraph in each, and nothing tracked.
        const QByteArray saved = documentXml(result->toDocx());
        const QVector<SavedTable> tables = savedTables(saved);
        QCOMPARE(tables.size(), 1);
        QCOMPARE(tables[0].rows, (QVector<QStringList>{{"a1", "a2"}, {"b1", "b2"}}));
        QCOMPARE(countOf(saved, "<w:ins "), 0);
        // The words around it are compared as they were.
        auto around = compared(para(run("before")) + one, para(run("before changed")) + two);
        QVERIFY(countOf(documentXml(around->toDocx()), "<w:ins ") >= 1);
        auto rejected = open(around->toDocx()), accepted = open(around->toDocx());
        rejectAll(*rejected);
        acceptAll(*accepted);
        QCOMPARE(bodyTexts(*rejected).value(0), QStringLiteral("before"));
        QCOMPARE(bodyTexts(*accepted).value(0), QStringLiteral("before changed"));
        QCOMPARE(savedTables(documentXml(accepted->toDocx())).value(0).rows.size(), 2);   // (still the original's two rows)
        QCOMPARE(savedTables(documentXml(accepted->toDocx())).value(0).columns, 2);       // (and columns)
    }

    void aTableOfTheSameShapeIsStillComparedCellByCell()
    {
        const QByteArray one = tableOf({{{}, {cellOf({}, para(run("a1"))), cellOf({}, para(run("a2")))}}, {{}, {cellOf({}, para(run("b1"))), cellOf({}, para(run("b2")))}}}, 2);
        const QByteArray two = tableOf({{{}, {cellOf({}, para(run("a1"))), cellOf({}, para(run("a2")))}}, {{}, {cellOf({}, para(run("b1 more"))), cellOf({}, para(run("b2")))}}}, 2);
        QString note;
        int changes = 0;
        auto result = compared(one, two, CompareOptions(), &note, &changes);
        QVERIFY(result);
        QCOMPARE(testContext().work.notMarked, qint64(0));
        QVERIFY(note.isEmpty());
        QCOMPARE(changes, 1);
        verifyAcceptsAndRejects(one, two);
        // (a table that is in one version only is a tracked table put in, not counted)
        auto lone = compared(para(run("x")), para(run("x")) + one);
        QVERIFY(lone);
        QCOMPARE(testContext().work.notMarked, qint64(0));
        QCOMPARE(testContext().work.tablesPut, qint64(1));
        QCOMPARE(savedTables(documentXml(lone->toDocx())).size(), 1);
    }

    void anEndnoteThatDiffersIsCountedAndNotDropped()
    {
        StoryParts a, b;
        a.body = b.body = para(run("same"));
        a.endnote = para(run("end one"));
        b.endnote = para(run("end two"));
        CompareContext context;
        CompareOptions o;
        o.author = QStringLiteral("Rev");
        QString note;
        auto original = open(makeDocxWithStories(a)), revised = open(makeDocxWithStories(b));
        auto result = compareDocumentsWith(context, *original, *revised, o, nullptr, nullptr, {}, &note);
        QVERIFY(result);
        QCOMPARE(context.work.notMarked, qint64(1));
        QVERIFY(note.contains(QStringLiteral("can't mark yet")));
        // (the same endnotes are no difference)
        CompareContext same;
        auto original2 = open(makeDocxWithStories(a)), revised2 = open(makeDocxWithStories(a));
        QVERIFY(compareDocumentsWith(same, *original2, *revised2, o, nullptr, nullptr, {}, &note));
        QCOMPARE(same.work.notMarked, qint64(0));
        QVERIFY(note.isEmpty());
    }

    void aTextBoxWhoseWordsDifferAreCountedAndTheNumberOfBoxesReadIsBounded()
    {
        auto box = [](const char *words) {
            return para(QByteArray("<w:r><w:drawing><wp:anchor xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
                                   "xmlns:wps=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\" distT=\"0\" distB=\"0\" distL=\"0\" distR=\"0\" simplePos=\"0\" relativeHeight=\"1\" behindDoc=\"0\" locked=\"0\" layoutInCell=\"1\" allowOverlap=\"1\">"
                                   "<wp:simplePos x=\"0\" y=\"0\"/><wp:positionH relativeFrom=\"page\"><wp:posOffset>100000</wp:posOffset></wp:positionH><wp:positionV relativeFrom=\"page\"><wp:posOffset>100000</wp:posOffset></wp:positionV>"
                                   "<wp:extent cx=\"1270000\" cy=\"635000\"/><wp:wrapNone/><wp:docPr id=\"1\" name=\"Object\"/><wp:cNvGraphicFramePr/>"
                                   "<a:graphic><a:graphicData uri=\"http://schemas.microsoft.com/office/word/2010/wordprocessingShape\"><wps:wsp><wps:cNvSpPr txBox=\"1\"/><wps:spPr><a:xfrm><a:off x=\"0\" y=\"0\"/>"
                                   "<a:ext cx=\"1270000\" cy=\"635000\"/></a:xfrm><a:prstGeom prst=\"rect\"><a:avLst/></a:prstGeom></wps:spPr><wps:txbx><w:txbxContent><w:p><w:r><w:t>") + words +
                        "</w:t></w:r></w:p></w:txbxContent></wps:txbx><wps:bodyPr/></wps:wsp></a:graphicData></a:graphic></wp:anchor></w:drawing></w:r>");
        };
        StoryParts a, b;
        a.body = box("box one") + box("box same");
        b.body = box("box two") + box("box same");
        CompareOptions o;
        o.author = QStringLiteral("Rev");
        QString note;
        {
            CompareContext context;
            auto original = open(makeDocxWithStories(a)), revised = open(makeDocxWithStories(b));
            QVERIFY(compareDocumentsWith(context, *original, *revised, o, nullptr, nullptr, {}, &note));
            QCOMPARE(context.work.notMarked, qint64(1));
            QVERIFY(note.contains(QStringLiteral("can't mark yet")));
        }
        {
            CompareContext context;
            context.limits.boxes = 1;   // (only the first box of each is read: it differs, and the note says the rest were not)
            auto original = open(makeDocxWithStories(a)), revised = open(makeDocxWithStories(b));
            QVERIFY(compareDocumentsWith(context, *original, *revised, o, nullptr, nullptr, {}, &note));
            QCOMPARE(context.work.notMarked, qint64(1));
            QVERIFY(note.contains(QStringLiteral("Too many text boxes")));
        }
        {
            CompareContext context;
            auto original = open(makeDocxWithStories(a)), revised = open(makeDocxWithStories(a));
            QVERIFY(compareDocumentsWith(context, *original, *revised, o, nullptr, nullptr, {}, &note));
            QCOMPARE(context.work.notMarked, qint64(0));
            QVERIFY(note.isEmpty());
        }
    }

    void theCompareCommandSaysWhatItCouldNotMarkAndItsResultSavesAndOpensWithTheHeaderChanges()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        StoryParts a, b;
        a.body = b.body = para(run("same"));
        a.header = para(run("head one"));
        b.header = para(run("head two"));
        QFile f(dir.filePath(QStringLiteral("revised.docx")));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(makeDocxWithStories(b));
        f.close();
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocxWithStories(a)), QString());
        CompareOptions o;
        o.author = QStringLiteral("Me");
        QCOMPARE(w.compareWith(dir.filePath(QStringLiteral("revised.docx")), o), 1);
        WriteWindow *made = nullptr;
        for (QWidget *top : QApplication::topLevelWidgets())
            if (auto *ww = qobject_cast<WriteWindow *>(top); ww && ww != &w && ww->isVisible()) made = ww;
        QVERIFY(made);
        const QString path = dir.filePath(QStringLiteral("compared.docx"));
        QVERIFY(made->saveTo(path));
        QFile saved(path);
        QVERIFY(saved.open(QIODevice::ReadOnly));
        const QByteArray bytes = saved.readAll();
        saved.close();
        auto again = open(bytes);
        QVERIFY(again);
        QCOMPARE(documentRevisionCount(*again), 2);
        QCOMPARE(w.document()->story()->toPlainText(), QStringLiteral("same"));   // (the original is as it was)
        QVERIFY(!xmlHasChanges(partOf(w.document()->toDocx(), "/word/header1.xml")));
        made->document()->setModified(false);
        made->close();
    }

    void aNoteTakenOutOrPutInShiftsNoOtherNoteAndIsCounted()
    {
        NoteDoc one, two;
        one.notes = {"first note", "second note", "third note", "fourth note", "fifth note"};
        one.body = markedWords({2, 3, 4, 5, 6});
        // A note taken out of the middle: the notes after it are still paired with their own words.
        two.notes = {"first note", "second note", "fourth note", "fifth note"};
        two.body = markedWords({2, 3, 0, 4, 5});
        const QByteArray fileOne = noteDocx(one);
        AppCompared r = compareInApp(fileOne, noteDocx(two));
        QVERIFY(!r.saved.isEmpty());
        QVERIFY2(r.status.contains(QStringLiteral("(footnotes)")), qPrintable(r.status));
        QVERIFY(!xmlHasChanges(partOf(r.saved, "/word/footnotes.xml")));   // (no note was told apart from another one's words)
        auto original = open(fileOne);
        const QStringList wasOne = storyTexts(*original);
        for (const bool accept : {true, false}) {
            const Resolved done = resolved(r.saved, accept);
            QVERIFY(!done.tracked);
            QCOMPARE(done.texts, wasOne);   // (the note that was taken out is the one difference left, and is counted)
        }
        // A note put in: the same.
        NoteDoc three;
        three.notes = {"first note", "brand new note", "second note", "third note", "fourth note", "fifth note"};
        three.body = markedWords({2, -3, 4, 5, 6, 7});
        r = compareInApp(fileOne, noteDocx(three));
        QVERIFY2(r.status.contains(QStringLiteral("(footnotes)")), qPrintable(r.status));
        QVERIFY(!xmlHasChanges(partOf(r.saved, "/word/footnotes.xml")));
        QCOMPARE(resolved(r.saved, true).texts, wasOne);
        QCOMPARE(resolved(r.saved, false).texts, wasOne);
        // A note changed and another taken out: the changed one is marked, the others are as they were.
        NoteDoc four;
        four.notes = {"first note", "second note, edited", "fourth note", "fifth note"};
        four.body = markedWords({2, 3, 0, 4, 5});
        r = compareInApp(fileOne, noteDocx(four));
        QVERIFY2(r.status.contains(QStringLiteral("(footnotes)")), qPrintable(r.status));
        QVERIFY(xmlHasChanges(partOf(r.saved, "/word/footnotes.xml")));
        const Resolved accepted = resolved(r.saved, true), rejected = resolved(r.saved, false);
        QVERIFY(!accepted.tracked && !rejected.tracked);
        QCOMPARE(accepted.texts.value(2), QStringLiteral("fn: second note, edited"));
        QCOMPARE(accepted.texts.value(4), QStringLiteral("fn: fourth note"));
        QCOMPARE(accepted.texts.value(5), QStringLiteral("fn: fifth note"));
        QCOMPARE(rejected.texts, wasOne);
    }

    void aNoteMarkThatIsInAnotherPlaceIsCountedAndNeverZeroDifferences()
    {
        NoteDoc one, two;
        one.notes = two.notes = {"first note", "second note", "third note", "fourth note"};
        // The mark of the second note moves to the next paragraph: the words are the same.
        one.body = para(run("one ") + fnRef(2) + run("two ") + fnRef(3)) + para(run("three ") + fnRef(4) + run("four ") + fnRef(5));
        two.body = para(run("one ") + fnRef(2) + run("two ")) + para(fnRef(3) + run("three ") + fnRef(4) + run("four ") + fnRef(5));
        const QByteArray fileOne = noteDocx(one);
        AppCompared r = compareInApp(fileOne, noteDocx(two));
        QCOMPARE(r.changes, 0);
        QVERIFY2(r.status.contains(QStringLiteral("(footnotes)")), qPrintable(r.status));
        QVERIFY2(r.status.contains(QStringLiteral("can't mark yet")), qPrintable(r.status));
        auto original = open(fileOne);
        QCOMPARE(resolved(r.saved, false).texts, storyTexts(*original));
        // The same, in a paragraph that is the same: the mark moves along the words.
        NoteDoc three;
        three.notes = one.notes;
        three.body = para(run("one ") + fnRef(2) + run("two ") + fnRef(3) + run("three ") + fnRef(4) + run("four ") + fnRef(5));
        NoteDoc four = three;
        four.body = para(run("one ") + fnRef(2) + run("two three ") + fnRef(3) + fnRef(4) + run("four ") + fnRef(5));
        r = compareInApp(noteDocx(three), noteDocx(four));
        QVERIFY2(r.status.contains(QStringLiteral("(footnotes)")), qPrintable(r.status));
        // The same marks in the same places are no difference at all.
        r = compareInApp(noteDocx(three), noteDocx(three));
        QCOMPARE(r.changes, 0);
        QVERIFY2(!r.status.contains(QStringLiteral("can't mark yet")), qPrintable(r.status));
        // Words changed round a mark that stays in its place are no difference of the mark.
        NoteDoc five = three;
        five.body = para(run("one ") + fnRef(2) + run("two ") + fnRef(3) + run("three and more ") + fnRef(4) + run("four ") + fnRef(5));
        r = compareInApp(noteDocx(three), noteDocx(five));
        QCOMPARE(r.changes, 1);
        QVERIFY2(!r.status.contains(QStringLiteral("can't mark yet")), qPrintable(r.status));
    }

    void aParagraphPutInRightAfterATableIsAfterTheTableAndNotInItsLastCell()
    {
        const QByteArray table = twoByTwo("a1", "a2", "b1", "b2");
        const int cut = int(table.indexOf("</w:tbl>")) + 8;
        const QByteArray one = para(run("intro")) + table;
        const QByteArray two = para(run("intro")) + table.left(cut) + para(run("put in")) + table.mid(cut);
        AppCompared r = compareInApp(makeDocx(one), makeDocx(two));
        QCOMPARE(r.changes, 1);
        auto original = open(makeDocx(one)), revised = open(makeDocx(two));
        const Resolved accepted = resolved(r.saved, true), rejected = resolved(r.saved, false);
        QVERIFY(!accepted.tracked && !rejected.tracked);
        QCOMPARE(accepted.texts, storyTexts(*revised));
        QCOMPARE(rejected.texts, storyTexts(*original));
        QCOMPARE(accepted.tables.size(), 1);
        QCOMPARE(accepted.tables[0].rows, (QVector<QStringList>{{"a1", "a2"}, {"b1", "b2"}}));   // (the table is as it was: the paragraph is not in a cell)
        // Put in before a table that starts the text: no place that is not in the table, so it is counted and the text is left as it was.
        r = compareInApp(makeDocx(table), makeDocx(para(run("put in first")) + table));
        QVERIFY2(r.status.contains(QStringLiteral("(tables)")), qPrintable(r.status));
        auto lone = open(makeDocx(table));
        const Resolved kept = resolved(r.saved, true);
        QVERIFY(!kept.tracked);
        QCOMPARE(kept.texts, storyTexts(*lone));
        QCOMPARE(kept.tables.value(0).rows, (QVector<QStringList>{{"a1", "a2"}, {"b1", "b2"}}));
    }

    // The controls (each `<w:sdt>` up to its end) of a saved file's body.
    static QStringList controlsOf(const QByteArray &xml)
    {
        QStringList out;
        for (int at = xml.indexOf("<w:sdt>"); at >= 0; at = xml.indexOf("<w:sdt>", at + 1)) out << QString::fromUtf8(xml.mid(at, xml.indexOf("</w:sdt>", at) + 8 - at));
        return out;
    }
    static QByteArray lockedControl(const char *lock, const char *word)
    {
        return QByteArray("<w:sdt><w:sdtPr><w:alias w:val=\"held\"/><w:lock w:val=\"") + lock + "\"/></w:sdtPr><w:sdtContent>" + para(run(word)) + "</w:sdtContent></w:sdt>";
    }
    void aNewRowWithALockedContentControlIsCountedAndLeftOutAndTheTableIsAsItWas()
    {
        for (const char *lock : {"sdtContentLocked", "sdtLocked", "contentLocked"}) {
            auto table = [&](bool extra) {
                QVector<TableRow> rows;
                rows.push_back({{}, {cellOf({}, para(run("a1"))), cellOf({}, para(run("a2")))}});
                if (extra) rows.push_back({{}, {cellOf({}, lockedControl(lock, "inControl")), cellOf({}, para(run("x")))}});
                rows.push_back({{}, {cellOf({}, para(run("b1"))), cellOf({}, para(run("b2")))}});
                return tableOf(rows, 2);
            };
            const AppCompared r = compareInApp(makeDocx(table(false)), makeDocx(table(true)));
            QVERIFY2(r.status.contains(QStringLiteral("(tables)")), lock);
            const QByteArray yes = documentXml(open(r.saved)->toDocx());
            QVERIFY2(!yes.contains("inControl") && !documentXml(r.saved).contains("<w:trPr><w:ins "), lock);
            QCOMPARE(resolved(r.saved, true).tables.value(0).rows.size(), 2);
            QCOMPARE(resolved(r.saved, false).tables.value(0).rows.size(), 2);
        }
    }
    // A table of `rows` rows with `extra` more in the middle, `cell` the first cell of the first row.
    static QByteArray tableWithCell(const QByteArray &cell, int extra, int base = 8)
    {
        QVector<TableRow> rows;
        rows.push_back({{}, {cellOf({}, cell), cellOf({}, para(run("a2")))}});
        for (int i = 0; i < base; ++i) rows.push_back({{}, {cellOf({}, para(run(qPrintable(QStringLiteral("k%1").arg(i))))), cellOf({}, para(run(qPrintable(QStringLiteral("l%1").arg(i)))))}});   // (the rows that stay, many more than are put in: the tables are told apart by row)
        for (int i = 0; i < extra; ++i) rows.push_back({{}, {cellOf({}, para(run(qPrintable(QStringLiteral("n%1").arg(i))))), cellOf({}, para(run("y")))}});
        rows.push_back({{}, {cellOf({}, para(run("b1"))), cellOf({}, para(run("b2")))}});
        return tableOf(rows, 2);
    }
    void aLockedControlInTheBodyOfTheOriginalIsKeptByteForByteWhileRowsAreAddedAndEachEditStillLooksForIt()
    {
        const QByteArray bodyControl = lockedControl("sdtContentLocked", "bodyWords");
        const QByteArray one = bodyControl + para(run("p")) + tableWithCell(para(run("a1")), 0), two = bodyControl + para(run("p")) + tableWithCell(para(run("a1")), 3);
        const QStringList kept = controlsOf(documentXml(open(makeDocx(one))->toDocx()));
        QCOMPARE(kept.size(), 1);
        const qint64 scans = lockedRangeScansForTest();
        const AppCompared r = compareInApp(makeDocx(one), makeDocx(two));
        for (const bool accept : {true, false}) {
            auto d = open(r.saved);
            if (accept) acceptAll(*d);
            else rejectAll(*d);
            const Resolved res = resolved(r.saved, accept);
            QVERIFY2(res.tables.value(0).rows.size() == (accept ? 13 : 10) && !res.tracked, qPrintable(QStringLiteral("accept=%1 rows=%2 %3").arg(accept).arg(res.tables.value(0).rows.size()).arg(r.status)));
            QCOMPARE(controlsOf(documentXml(d->toDocx())), kept);
        }
        QVERIFY2(lockedRangeScansForTest() - scans > 10, qPrintable(QStringLiteral("the guard was held with a locked control in the text: %1 scans, %2").arg(lockedRangeScansForTest() - scans).arg(r.status)));   // (the guard is not taken: the edits look as they did)
    }
    void aLockedControlInACellOfTheOriginalIsKeptByteForByteWhileRowsAreAddedToItsTable()
    {
        const QByteArray cellControl = lockedControl("sdtLocked", "cellWords");
        const QByteArray one = para(run("p")) + tableWithCell(cellControl, 0), two = para(run("p")) + tableWithCell(cellControl, 3);
        const QStringList kept = controlsOf(documentXml(open(makeDocx(one))->toDocx()));
        QCOMPARE(kept.size(), 1);
        const AppCompared r = compareInApp(makeDocx(one), makeDocx(two));
        for (const bool accept : {true, false}) {
            auto d = open(r.saved);
            if (accept) acceptAll(*d);
            else rejectAll(*d);
            QCOMPARE(controlsOf(documentXml(d->toDocx())), kept);
            const Resolved res = resolved(r.saved, accept);
            QVERIFY2(res.tables.value(0).rows.size() == (accept ? 13 : 10) && !res.tracked, qPrintable(QStringLiteral("accept=%1 rows=%2 %3").arg(accept).arg(res.tables.value(0).rows.size()).arg(r.status)));
        }
    }
    void aTableTakenOutBesideOneThatCannotBePutInIsCountedAndNotMarkedSoAcceptAllNeverLosesIt()
    {
        // (The revised table holds a control, which a table put in can't; the original's table must not be taken out alone.)
        const QByteArray cellControl = lockedControl("sdtLocked", "cellWords");
        const QByteArray one = para(run("p")) + tableWithCell(cellControl, 0, 0), two = para(run("p")) + tableWithCell(cellControl, 3, 0);
        const QStringList kept = controlsOf(documentXml(open(makeDocx(one))->toDocx()));
        const AppCompared r = compareInApp(makeDocx(one), makeDocx(two));
        QVERIFY2(r.status.contains(QStringLiteral("(tables)")), qPrintable(r.status));
        QVERIFY2(!documentXml(r.saved).contains("<w:del "), "a table was marked as taken out");
        for (const bool accept : {true, false}) {
            auto d = open(r.saved);
            if (accept) acceptAll(*d);
            else rejectAll(*d);
            QCOMPARE(controlsOf(documentXml(d->toDocx())), kept);
            QCOMPARE(resolved(r.saved, accept).tables.value(0).rows.size(), 2);
        }
    }
    void aRowBatchHoldsNoLockForAControlOnlyWhenNoneIsLockedAndNeverPutsOneIn()
    {
        // A control that is inside a cell of a row that is put in (a run of it, in a paragraph): the words go in, the control does not, and the batch makes no control of its own.
        const QByteArray inline_ = "<w:sdt><w:sdtPr><w:lock w:val=\"sdtContentLocked\"/></w:sdtPr><w:sdtContent><w:r><w:t>inner</w:t></w:r></w:sdtContent></w:sdt>";
        auto table = [&](bool extra) {
            QVector<TableRow> rows;
            rows.push_back({{}, {cellOf({}, para(run("a1"))), cellOf({}, para(run("a2")))}});
            if (extra) rows.push_back({{}, {cellOf({}, para(run("x") + inline_)), cellOf({}, para(run("y")))}});
            rows.push_back({{}, {cellOf({}, para(run("b1"))), cellOf({}, para(run("b2")))}});
            return tableOf(rows, 2);
        };
        const AppCompared r = compareInApp(makeDocx(table(false)), makeDocx(table(true)));
        QVERIFY2(controlsOf(documentXml(open(r.saved)->toDocx())).isEmpty(), "a control was made");
        QVERIFY(!resolved(r.saved, true).tracked && !resolved(r.saved, false).tracked);
        QCOMPARE(resolved(r.saved, false).tables.value(0).rows.size(), 2);
    }
    void theRowsOfACompareAndTheirWordsAreOneStepOfHistory()
    {
        QVector<QStringList> one, two;
        for (int i = 0; i < 6; ++i) {
            one.push_back({QStringLiteral("a%1").arg(i), QStringLiteral("b%1").arg(i)});
            two.push_back(one.last());
            if (i % 2) two.push_back({QStringLiteral("r%1").arg(i), QStringLiteral("s%1").arg(i)});
        }
        auto original = open(makeDocx(gridOfRows(one))), revised = open(makeDocx(gridOfRows(two)));
        CompareOptions o;
        o.author = QStringLiteral("Me");
        CompareContext context;
        auto result = compareDocumentsWith(context, *original, *revised, o);
        QVERIFY(result);
        QCOMPARE(context.work.rowRunBatches, qint64(1));
        result->undo();
        QCOMPARE(result->story()->toPlainText(), open(makeDocx(gridOfRows(one)))->story()->toPlainText());   // (one Undo takes back every row, and their words)
    }

    // The work (layouts of the table's index and views of it) one Compare of a table with `n` new rows in the middle makes, through the window's own command; the saved result is checked too.
    static QVector<qint64> workOfRowsPut(int n, bool check)
    {
        QVector<QStringList> one, two;   // (twice as many rows stay as are put in, so that the tables are told apart by row)
        for (int i = 0; i < 2 * n; ++i) one.push_back({QStringLiteral("a%1").arg(i), QStringLiteral("b%1").arg(i)});
        two = one;
        for (int i = 0; i < n; ++i) two.insert(n + i, {QStringLiteral("r%1").arg(i), QStringLiteral("s%1").arg(i)});
        const qint64 rebuilds = tableIndexRebuildsForTest(), views = tableViewsBuiltForTest(), scans = lockedRangeScansForTest();
        const AppCompared r = compareInApp(makeDocx(gridOfRows(one)), makeDocx(gridOfRows(two)));
        const QVector<qint64> work{r.changes, tableIndexRebuildsForTest() - rebuilds, tableViewsBuiltForTest() - views, lockedRangeScansForTest() - scans};
        if (check) {
            const Resolved accepted = resolved(r.saved, true), rejected = resolved(r.saved, false);
            if (accepted.tracked || rejected.tracked || accepted.tables.value(0).rows.size() != 3 * n || rejected.tables.value(0).rows.size() != 2 * n)
                return {};
        }
        return work;
    }
    void rowsPutInByCompareAreMadeWithOneLayoutPerRunAndNotOnePerRow()
    {
        const QVector<qint64> w100 = workOfRowsPut(100, true), w400 = workOfRowsPut(400, false);
        QVERIFY(!w100.isEmpty() && !w400.isEmpty());
        QCOMPARE(w100.at(0), qint64(100));
        QCOMPARE(w400.at(0), qint64(400));
        // (Four times the rows is not four times the layouts, let alone sixteen: a run of rows is one command.)
        QVERIFY2(w400.at(1) <= w100.at(1) + 4 && w400.at(2) <= w100.at(2) + 4, qPrintable(QStringLiteral("%1/%2 against %3/%4").arg(w100.at(1)).arg(w100.at(2)).arg(w400.at(1)).arg(w400.at(2))));
        // (Nor is it a look through the whole text for locked content controls for each edit of each row: that is made once for the table.)
        QVERIFY2(w100.at(3) <= 4 && w400.at(3) <= 4, qPrintable(QStringLiteral("%1 and %2 looks for locked content").arg(w100.at(3)).arg(w400.at(3))));
    }

    // The work one Compare of a table with `n` new rows, each in a place of its own (one new row after every eighth), makes, through the window's own command; the saved result is checked too.
    static QVector<qint64> workOfRowsScattered(int n, bool check)
    {
        QVector<QStringList> one, two;
        for (int i = 0; i < 8 * n; ++i) {
            one.push_back({QStringLiteral("a%1").arg(i), QStringLiteral("b%1").arg(i)});
            two.push_back(one.last());
            if (i % 8 == 7) two.push_back({QStringLiteral("r%1").arg(i), QStringLiteral("s%1").arg(i)});
        }
        two.push_front({QStringLiteral("first"), QStringLiteral("row")});   // (and one above the first row, one below the last)
        two.push_back({QStringLiteral("last"), QStringLiteral("row")});
        const qint64 rebuilds = tableIndexRebuildsForTest(), views = tableViewsBuiltForTest(), scans = lockedRangeScansForTest();
        const AppCompared r = compareInApp(makeDocx(gridOfRows(one)), makeDocx(gridOfRows(two)));
        const QVector<qint64> work{r.changes, tableIndexRebuildsForTest() - rebuilds, tableViewsBuiltForTest() - views, lockedRangeScansForTest() - scans};
        if (check) {
            const Resolved accepted = resolved(r.saved, true), rejected = resolved(r.saved, false);
            if (accepted.tracked || rejected.tracked || accepted.tables.value(0).rows != two || rejected.tables.value(0).rows != one) return {};
        }
        return work;
    }
    void rowsPutInManyPlacesOfOneTableAreOneBatchWithOneLayoutAndTheirWordsAreRight()
    {
        const QVector<qint64> w20 = workOfRowsScattered(20, true), w80 = workOfRowsScattered(80, false);
        QVERIFY2(!w20.isEmpty() && !w80.isEmpty(), "a table accepts and rejects to the two tables");
        QCOMPARE(w20.at(0), qint64(22));
        QCOMPARE(w80.at(0), qint64(82));
        // (Four times the rows in as many places is not four times the layouts, let alone sixteen: every run of the table is one command, and one look for locked content.)
        QVERIFY2(w80.at(1) <= w20.at(1) + 4 && w80.at(2) <= w20.at(2) + 4, qPrintable(QStringLiteral("%1/%2 against %3/%4").arg(w20.at(1)).arg(w20.at(2)).arg(w80.at(1)).arg(w80.at(2))));
        QVERIFY2(w20.at(3) <= 4 && w80.at(3) <= 4, qPrintable(QStringLiteral("%1 and %2 looks for locked content").arg(w20.at(3)).arg(w80.at(3))));
    }

    // A compare of `one` with `two` through the window; "" when Accept All gives the revised text (or, with the difference counted as "(tables)", the original) and Reject All gives the original, no change left.
    static QString acceptRejectProblem(const QByteArray &one, const QByteArray &two)
    {
        const AppCompared r = compareInApp(makeDocx(one), makeDocx(two));
        auto original = open(makeDocx(one)), revised = open(makeDocx(two));
        const Resolved accepted = resolved(r.saved, true), rejected = resolved(r.saved, false);
        const bool counted = r.status.contains(QStringLiteral("(tables)"));
        const Resolved &want = counted ? Resolved{storyTexts(*original), false, savedTables(documentXml(original->toDocx()))} : Resolved{storyTexts(*revised), false, savedTables(documentXml(revised->toDocx()))};
        QStringList bad;
        if (r.saved.isEmpty()) bad << QStringLiteral("no result");
        if (accepted.tracked || rejected.tracked) bad << QStringLiteral("a change is left");
        if (accepted.texts != want.texts || accepted.tables.size() != want.tables.size()) bad << QStringLiteral("accepted: %1 tables [%2]").arg(accepted.tables.size()).arg(accepted.texts.join(QLatin1Char('|')));
        if (rejected.texts != storyTexts(*original)) bad << QStringLiteral("rejected: [%1]").arg(rejected.texts.join(QLatin1Char('|')));
        return bad.join(QStringLiteral("; "));
    }
    void aTableTakenOutBesideAnotherTableOrAtTheStartAcceptsAsTheRevisedTextAndRejectsAsTheOriginal()
    {
        const QByteArray t1 = gridOfRows({{"a1", "a2"}, {"a3", "a4"}}), t2 = gridOfRows({{"b1", "b2"}, {"b3", "b4"}});
        const QByteArray s = para(run("S")), m = para(run("m")), z = para(run("z"));
        QStringList problems;
        const QVector<QPair<QByteArray, QByteArray>> cases{{s + t1 + m + t2, s + t2}, {t1 + m + t2, t2 + m + t1}, {t1 + t2, t2}, {t1 + m + t2 + z, m + t2 + z}, {s + t1 + t2, s + t2}, {s + t1 + m + t2, s + t2 + m + t1}, {t1 + t2 + z, t2 + z}};
        for (int i = 0; i < cases.size(); ++i)
            if (const QString p = acceptRejectProblem(cases.at(i).first, cases.at(i).second); !p.isEmpty()) problems << QStringLiteral("case %1: %2").arg(i).arg(p);
        QVERIFY2(problems.isEmpty(), qPrintable(problems.join(QLatin1Char('\n'))));
    }

    void aNoteMarkAndAPictureInNewTextAreCountedInTheSummaryAndNotDroppedSilently()
    {
        const QByteArray picture = "<w:r><w:drawing><wp:inline xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\"><wp:extent cx=\"100\" cy=\"100\"/></wp:inline></w:drawing></w:r>";
        NoteDoc one, two;
        one.body = para(run("intro"));
        two.body = para(run("intro")) + para(run("new ") + fnRef(2) + picture + run(" words"));
        two.notes = {"the note"};
        const AppCompared r = compareInApp(noteDocx(one), noteDocx(two));
        QVERIFY2(r.status.contains(QStringLiteral("of the new text could not be shown")), qPrintable(r.status));
        QVERIFY2(r.status.contains(QStringLiteral("footnote and endnote marks and pictures")), qPrintable(r.status));
        QVERIFY2(!resolved(r.saved, true).tracked && !resolved(r.saved, false).tracked, "a change is left");
        QVERIFY(resolved(r.saved, true).texts.join(QLatin1Char('|')).contains(QStringLiteral("new  words")));   // (the words are put in; the mark and the picture are not)
    }

    // The status of a compare through the window of two documents that both have `marked`'s paragraph (only the second does); with `whole`, 2,200 unrelated paragraphs each: too many for the compare to line up, so they are taken out and put in whole.
    QString droppedStatus(const QByteArray &marked, bool whole)
    {
        auto filler = [](const char *tag, int n) {
            QByteArray b;
            for (int i = 0; i < n; ++i) b += para(run(qPrintable(QStringLiteral("%1 filler %2 words").arg(QLatin1String(tag)).arg(i))));
            return b;
        };
        const QByteArray one = para(run("FIRST")) + (whole ? filler("A", 2200) : QByteArray()) + para(run("LAST"));
        const QByteArray two = para(run("FIRST")) + marked + (whole ? filler("B", 2200) : QByteArray()) + para(run("LAST"));
        const AppCompared r = compareInApp(makeDocx(one), makeDocx(two));
        return r.status;
    }
    static QByteArray lostKindsParagraph()
    {
        const QByteArray picture = "<w:r><w:drawing><wp:inline xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\"><wp:extent cx=\"100\" cy=\"100\"/></wp:inline></w:drawing></w:r>";
        const QByteArray field = "<w:fldSimple w:instr=\"PAGE\"><w:r><w:t>7</w:t></w:r></w:fldSimple>";
        const QByteArray link = "<w:hyperlink w:anchor=\"x\"><w:r><w:t>LNK</w:t></w:r></w:hyperlink>";
        return para(run("before ") + fnRef(2) + fnRef(2) + run(" mid ") + field + picture + picture + link + run(" after"));
    }
    void aStretchPutInWholeCountsTheMarksFieldsPicturesAndLinksOfTheNewText()
    {
        const QString status = droppedStatus(lostKindsParagraph(), true);
        QVERIFY2(status.contains(QStringLiteral("taken out and put in whole")), qPrintable(status));
        QVERIFY2(status.contains(QStringLiteral("6 part")), qPrintable(status));   // (two note marks, a field, two pictures, a link)
        for (const char *kind : {"footnote and endnote marks", "fields", "pictures", "links"}) QVERIFY2(status.contains(QLatin1String(kind)), qPrintable(status));
    }
    void aLoneLinkIsCountedAsALinkAndNotAField()
    {
        const QString status = droppedStatus(para(run("see ") + "<w:hyperlink w:anchor=\"x\"><w:r><w:t>LNK</w:t></w:r></w:hyperlink>"), false);
        QVERIFY2(status.contains(QStringLiteral("1 part of the new text could not be shown (links)")), qPrintable(status));
        QVERIFY2(!status.contains(QStringLiteral("fields")), qPrintable(status));
    }
    void everyLostPictureAndNoteMarkOfAParagraphIsCounted()
    {
        const QByteArray picture = "<w:r><w:drawing><wp:inline xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\"><wp:extent cx=\"100\" cy=\"100\"/></wp:inline></w:drawing></w:r>";
        const QByteArray two = para(picture + picture + fnRef(2) + fnRef(2));
        const QString status = droppedStatus(two, false);
        QVERIFY2(status.contains(QStringLiteral("4 part")), qPrintable(status));
    }

    void aContentControlInANewRowIsNeverDroppedSilentlyItIsMarkedWithItsControlOrCounted()
    {
        const QByteArray sdt = "<w:sdt><w:sdtPr><w:alias w:val=\"quarter\"/></w:sdtPr><w:sdtContent>" + para(run("inControl")) + "</w:sdtContent></w:sdt>";
        auto table = [&](bool extra) {
            QVector<TableRow> rows;
            rows.push_back({{}, {cellOf({}, para(run("a1"))), cellOf({}, para(run("a2")))}});
            if (extra) rows.push_back({{}, {cellOf({}, sdt), cellOf({}, para(run("x")))}});
            rows.push_back({{}, {cellOf({}, para(run("b1"))), cellOf({}, para(run("b2")))}});
            return tableOf(rows, 2);
        };
        const AppCompared r = compareInApp(makeDocx(table(false)), makeDocx(table(true)));
        auto accepted = open(r.saved), rejected = open(r.saved);
        QVERIFY(accepted && rejected);
        acceptAll(*accepted);
        rejectAll(*rejected);
        const QByteArray yes = documentXml(accepted->toDocx()), no = documentXml(rejected->toDocx());
        const bool withControl = yes.contains("w:alias w:val=\"quarter\"") && yes.contains("inControl");
        // Either the control comes in with its row, or the row is counted and left out: never the row without its control, and not a word of it in the original's text.
        QVERIFY2(withControl || (r.status.contains(QStringLiteral("(tables)")) && !yes.contains("inControl")), qPrintable(r.status + QLatin1Char(' ') + QString::fromUtf8(yes)));
        QVERIFY2(!no.contains("inControl") && !no.contains("<w:sdt>") && !yes.contains("<w:ins "), no.constData());
    }

    // ---- Compare, slice 2: tables by row and cell
    static QByteArray gridOfRows(const QVector<QStringList> &rows)
    {
        QVector<TableRow> t;
        for (const QStringList &r : rows) {
            TableRow row;
            for (const QString &c : r) row.cells << cellOf({}, para(run(c.toUtf8().constData())));
            t << row;
        }
        return tableOf(t, int(rows.value(0).size()));
    }
    static QVector<SavedTable> tablesOf(const QByteArray &body)
    {
        auto d = open(makeDocx(body));
        return d ? savedTables(documentXml(d->toDocx())) : QVector<SavedTable>();
    }
    static QStringList rowTexts(const SavedTable &t)
    {
        QStringList out;
        for (const QStringList &r : t.rows) out << r.join(QLatin1Char(','));
        return out;
    }
    // Compare run as a person runs it, saved and opened again: nothing is counted, nothing is left that Accept All or Reject All can't settle, Accept All gives the revised copy's tables and Reject All the
    // original's, table by table (their rows' words, and the grid), and the words of the text are the two copies'. Returns the saved result.
    QByteArray checkThroughTheWindow(const QByteArray &one, const QByteArray &two, const char *what)
    {
        const AppCompared r = compareInApp(makeDocx(one), makeDocx(two));
        [&] {
            QVERIFY2(!r.saved.isEmpty(), what);
            QVERIFY2(!r.status.contains(QStringLiteral("can't mark yet")), what);
            const Resolved accepted = resolved(r.saved, true), rejected = resolved(r.saved, false);
            QVERIFY2(!accepted.tracked && !rejected.tracked, what);
            const QVector<SavedTable> wantAccepted = tablesOf(two), wantRejected = tablesOf(one);
            QVERIFY2(accepted.tables.size() == wantAccepted.size() && rejected.tables.size() == wantRejected.size(), what);
            for (int i = 0; i < accepted.tables.size(); ++i) {
                QVERIFY2(rowTexts(accepted.tables[i]) == rowTexts(wantAccepted[i]) && accepted.tables[i].columns == wantAccepted[i].columns && accepted.tables[i].valid(), what);
            }
            for (int i = 0; i < rejected.tables.size(); ++i) {
                QVERIFY2(rowTexts(rejected.tables[i]) == rowTexts(wantRejected[i]) && rejected.tables[i].columns == wantRejected[i].columns && rejected.tables[i].valid(), what);
            }
            auto original = open(makeDocx(one)), revised = open(makeDocx(two));
            QVERIFY2(accepted.texts == storyTexts(*revised), what);
            QVERIFY2(rejected.texts == storyTexts(*original), what);
        }();
        return r.saved;
    }

    void rowsPutInAndTakenOutOfATableAreTrackedRowsThatAcceptAndRejectToTheTwoTables()
    {
        const QVector<QStringList> three = {{"a1", "a2"}, {"b1", "b2"}, {"c1", "c2"}};
        const QByteArray lead = para(run("p"));
        struct Case {
            const char *what;
            QVector<QStringList> from, to;
            int put, taken;     // the rows that are marked as put in and as taken out
        };
        const QVector<Case> cases = {
            {"a row put in the middle", three, {{"a1", "a2"}, {"x1", "x2"}, {"b1", "b2"}, {"c1", "c2"}}, 1, 0},
            {"a row taken out of the middle", three, {{"a1", "a2"}, {"c1", "c2"}}, 0, 1},
            {"a row put in at the top and at the end", three, {{"z1", "z2"}, {"a1", "a2"}, {"b1", "b2"}, {"c1", "c2"}, {"e1", "e2"}}, 2, 0},
            {"the first and the last row taken out", {{"a1", "a2"}, {"b1", "b2"}, {"c1", "c2"}, {"d1", "d2"}}, {{"b1", "b2"}, {"c1", "c2"}}, 0, 2},
            {"two rows in a row put in", three, {{"a1", "a2"}, {"x1", "x2"}, {"y1", "y2"}, {"b1", "b2"}, {"c1", "c2"}}, 2, 0},
            {"two rows in a row taken out", {{"a1", "a2"}, {"b1", "b2"}, {"c1", "c2"}, {"d1", "d2"}}, {{"a1", "a2"}, {"d1", "d2"}}, 0, 2},
            {"a row changed, one put in, and one taken out", {{"a1", "a2"}, {"b1", "b2"}, {"c1", "c2"}, {"d1", "d2"}}, {{"a1", "a2"}, {"b1", "B2"}, {"n1", "n2"}, {"d1", "d2"}}, 0, 0},
            {"a row put in at the end of a long table", {{"1", "a"}, {"2", "b"}, {"3", "c"}, {"4", "d"}, {"5", "e"}, {"6", "f"}}, {{"1", "a"}, {"2", "b"}, {"3", "c"}, {"4", "d"}, {"5", "e"}, {"6", "f"}, {"7", "g"}}, 1, 0},
        };
        for (const Case &c : cases) {
            const QByteArray saved = checkThroughTheWindow(lead + gridOfRows(c.from), lead + gridOfRows(c.to), c.what);
            const QByteArray xml = documentXml(saved);
            if (c.put || c.taken) {
                QVERIFY2(countOf(xml, "<w:trPr><w:ins ") == c.put, c.what);
                QVERIFY2(countOf(xml, "<w:trPr><w:del ") == c.taken, c.what);
            }
        }
        // A row of cells with several paragraphs is put in with all of them.
        QVector<TableRow> rows;
        rows.push_back({{}, {cellOf({}, para(run("h1"))), cellOf({}, para(run("h2")))}});
        const QByteArray plain = tableOf(rows, 2);
        rows.push_back({{}, {cellOf({}, para(run("m1")) + para(run("m2"))), cellOf({}, para(run("n1")))}});
        const QByteArray more = tableOf(rows, 2);
        const QByteArray saved = checkThroughTheWindow(plain, more, "a row of cells with two paragraphs");
        QCOMPARE(countOf(documentXml(saved), "<w:trPr><w:ins "), 1);
    }

    void aTableOnlyInOneCopyIsATrackedTablePutInOrTakenOutWhereverItIs()
    {
        const QByteArray t = gridOfRows({{"a1", "a2"}, {"b1", "b2"}, {"c1", "c2"}});
        const QByteArray lone = gridOfRows({{"n1", "n2"}});
        struct Case {
            const char *what;
            QByteArray from, to;
            int put, taken;     // the tables put in and taken out
            int rows;           // the rows of them
        };
        const QVector<Case> cases = {
            {"a table put in after a paragraph at the end", para(run("p")), para(run("p")) + t, 1, 0, 3},
            {"a table put in between two paragraphs", para(run("p")) + para(run("q")), para(run("p")) + t + para(run("q")), 1, 0, 3},
            {"a table taken out between two paragraphs", para(run("p")) + t + para(run("q")), para(run("p")) + para(run("q")), 0, 1, 3},
            {"a table taken out at the end", para(run("p")) + t, para(run("p")) + para(run("after")), 0, 1, 3},
            {"a table put in before another table", para(run("p")) + t, para(run("p")) + lone + para(run("m")) + t, 1, 0, 1},
            {"a table taken out after another table", para(run("p")) + t + para(run("m")) + lone, para(run("p")) + t + para(run("m")) + para(run("after")), 0, 1, 1},
            {"a table put in with words put in beside it", para(run("p")) + para(run("q")), para(run("p")) + para(run("w1")) + t + para(run("w2")) + para(run("q")), 1, 0, 3},
        };
        for (const Case &c : cases) {
            const QByteArray saved = checkThroughTheWindow(c.from, c.to, c.what);
            const QByteArray xml = documentXml(saved);
            QVERIFY2(countOf(xml, "<w:trPr><w:ins ") == (c.put ? c.rows : 0), c.what);
            QVERIFY2(countOf(xml, "<w:trPr><w:del ") == (c.taken ? c.rows : 0), c.what);
        }
        // The same through the compare itself, with its counts.
        auto result = compared(para(run("p")), para(run("p")) + t);
        QVERIFY(result);
        QCOMPARE(testContext().work.tablesPut, qint64(1));
        QCOMPARE(testContext().work.rowsPut, qint64(3));
        QCOMPARE(testContext().work.notMarked, qint64(0));
        result = compared(para(run("p")) + t, para(run("p")) + para(run("after")));
        QCOMPARE(testContext().work.tablesTaken, qint64(1));
        QCOMPARE(testContext().work.rowsTaken, qint64(3));
        QCOMPARE(testContext().work.notMarked, qint64(0));
    }

    void tablesArePairedByWhatIsInThemAndATableOfTheSameShapeThatIsPutInBeforeAnotherIsNotComparedWithIt()
    {
        const QByteArray t = gridOfRows({{"a1", "a2"}, {"b1", "b2"}});
        const QByteArray fresh = gridOfRows({{"n1", "n2"}, {"m1", "m2"}});
        // The revised copy has a new table of the same shape before the table the original has: the old table is not compared with the new one.
        const QByteArray saved = checkThroughTheWindow(para(run("p")) + t, para(run("p")) + fresh + para(run("mid")) + t, "a table of the same shape put in before");
        const QByteArray xml = documentXml(saved);
        QCOMPARE(countOf(xml, "<w:trPr><w:ins "), 2);   // (the two rows of the new table, and no cell of the old one)
        QCOMPARE(countOf(xml, "<w:trPr><w:del "), 0);
        QVERIFY(!xml.contains("<w:del "));
        // And the other way round: the new table is taken out.
        const QByteArray back = checkThroughTheWindow(para(run("p")) + fresh + para(run("mid")) + t, para(run("p")) + para(run("mid")) + t, "a table of the same shape taken out before");
        QCOMPARE(countOf(documentXml(back), "<w:trPr><w:del "), 2);
        // Two tables of the same shape that are the only two between the same paragraphs are the same table changed: told apart cell by cell.
        auto result = compared(para(run("p")) + t, para(run("p")) + gridOfRows({{"a1", "a2"}, {"b1", "changed"}}));
        QVERIFY(result);
        QCOMPARE(testContext().work.tablesPut + testContext().work.tablesTaken, qint64(0));
        QCOMPARE(testContext().work.rowsPut + testContext().work.rowsTaken, qint64(0));
        QCOMPARE(testContext().work.notMarked, qint64(0));
    }

    void tablesArePairedByHowAlikeTheyAreAtLeastAHalfOfTheCellsWithWords()
    {
        // The original has eight cells with words. A revised table that keeps four of them (each matched once) is the same table with changed rows; one that keeps three is another table.
        const QByteArray one = gridOfRows({{"k1", "v1"}, {"k2", "v2"}, {"k3", "v3"}, {"k4", "v4"}});
        const QByteArray half = gridOfRows({{"k1", "v1"}, {"x2", "y2"}, {"k4", "v4"}});
        const QByteArray less = gridOfRows({{"k1", "v1"}, {"x2", "y2"}, {"x4", "k4"}});
        {
            auto result = compared(para(run("p")) + one, para(run("p")) + half);
            QVERIFY(result);
            CompareWork w = testContext().work;
            QCOMPARE(w.tablesPut + w.tablesTaken, qint64(0));       // (the same table)
            QCOMPARE(w.rowsTaken, qint64(1));                      // (the row k3 is taken out, the row k2 is changed in its cells)
            QCOMPARE(w.rowsPut, qint64(0));
            QCOMPARE(w.notMarked, qint64(0));
            checkThroughTheWindow(para(run("p")) + one, para(run("p")) + half, "a table with changed rows");
        }
        {
            auto result = compared(para(run("p")) + one, para(run("p")) + less);
            QVERIFY(result);
            CompareWork w = testContext().work;
            QCOMPARE(w.tablesTaken, qint64(1));                    // (one table taken out and another put in)
            QCOMPARE(w.tablesPut, qint64(1));
            QCOMPARE(w.notMarked, qint64(0));
            checkThroughTheWindow(para(run("p")) + one, para(run("p")) + less, "one table taken out and another put in");
        }
    }

    void aChangedTableNextToAPutInParagraphIsCountedOnce()
    {
        auto counted = [](const AppCompared &r) {
            const QRegularExpressionMatch m = QRegularExpression(QStringLiteral("(\\d+) difference")).match(r.status);
            return m.hasMatch() ? m.captured(1).toInt() : 0;
        };
        const QByteArray one = gridOfRows({{"a1", "a2"}, {"b1", "b2"}});
        const QByteArray cols = gridOfRows({{"a1", "a2", "a3"}, {"b1", "b2", "b3"}});
        // (a column put in is a change that is counted, with a paragraph put in after the table, before it, or both)
        for (const char *where : {"after", "before", "both"}) {
            const QByteArray text = para(run("p"));
            const QByteArray extra = para(run("extra"));
            const QByteArray before = (where[0] == 'a') ? QByteArray() : extra, after = (where[0] == 'b' && where[1] == 'e') ? QByteArray() : extra;
            const AppCompared r = compareInApp(makeDocx(text + one), makeDocx(text + before + cols + after));
            QVERIFY2(r.changes > 0, where);
            QVERIFY2(counted(r) == 1, qPrintable(QStringLiteral("%1: %2").arg(QLatin1String(where), r.status)));
            const Resolved rejected = resolved(r.saved, false);
            QVERIFY2(rejected.tables.size() == 1 && rowTexts(rejected.tables[0]) == (QStringList{"a1,a2", "b1,b2"}) && rejected.tables[0].columns == 2, where);
            QVERIFY2(!rejected.tracked, where);
        }
    }

    void aParagraphPutInBeforeATableGoesBeforeItAndNotAfterTheWholeTable()
    {
        const QByteArray t = gridOfRows({{"a1", "a2"}, {"b1", "b2"}, {"c1", "c2"}});
        const QByteArray allNew = gridOfRows({{"q1", "q2"}, {"r1", "r2"}, {"s1", "s2"}});
        // (a table with every cell changed is told apart cell by cell; with its words put in before and after it, Accept All gives the revised order)
        checkThroughTheWindow(para(run("p")) + t, para(run("p")) + para(run("lead")) + allNew, "a paragraph before a table with every cell changed");
        checkThroughTheWindow(para(run("p")) + t + para(run("q")), para(run("p")) + para(run("lead")) + allNew + para(run("tail")) + para(run("q")), "words before and after a table with every cell changed");
        checkThroughTheWindow(para(run("p")) + t, para(run("p")) + para(run("lead")) + gridOfRows({{"a1", "a2"}, {"x1", "x2"}, {"b1", "b2"}, {"c1", "c2"}}), "a paragraph before a table with a row put in");
        // A table that starts the text has no place before it: the paragraph is counted, and so is the table that changed its columns (two differences, each once).
        auto counted = [](const AppCompared &r) {
            const QRegularExpressionMatch m = QRegularExpression(QStringLiteral("(\\d+) difference")).match(r.status);
            return m.hasMatch() ? m.captured(1).toInt() : 0;
        };
        const AppCompared r = compareInApp(makeDocx(t), makeDocx(para(run("lead")) + gridOfRows({{"a1", "a2", "a3"}, {"b1", "b2", "b3"}})));
        QCOMPARE(counted(r), 2);
        QVERIFY(!resolved(r.saved, false).tracked);
    }

    void aTableTakenOutWithTheParagraphAfterItIsCountedOnceAtTheEndOfTheText()
    {
        auto counted = [](const AppCompared &r) {
            const QRegularExpressionMatch m = QRegularExpression(QStringLiteral("(\\d+) difference")).match(r.status);
            return m.hasMatch() ? m.captured(1).toInt() : 0;
        };
        const QByteArray t1 = gridOfRows({{"a1", "a2"}, {"b1", "b2"}}), t2 = gridOfRows({{"x1", "x2"}, {"y1", "y2"}});
        // The last paragraph of the text, after a table that is taken out, is one a deletion can't take (its mark is a cell's): one difference in all, for the table and it together.
        const AppCompared r = compareInApp(makeDocx(para(run("p")) + t1 + para(run("m")) + t2), makeDocx(para(run("p")) + t1));
        QCOMPARE(counted(r), 1);
        const Resolved rejected = resolved(r.saved, false), accepted = resolved(r.saved, true);
        QVERIFY(!rejected.tracked && !accepted.tracked);
        QCOMPARE(rejected.tables.size(), 2);
        QCOMPARE(accepted.tables.size(), 1);
        QCOMPARE(rowTexts(accepted.tables[0]), (QStringList{"a1,a2", "b1,b2"}));
        auto original = open(makeDocx(para(run("p")) + t1 + para(run("m")) + t2));
        QCOMPARE(rejected.texts, storyTexts(*original));
    }

    void aTableThatCannotBeMarkedIsCountedAndLeftAsItWasNeverHalfMarked()
    {
        const QByteArray three = gridOfRows({{"a1", "a2"}, {"b1", "b2"}, {"c1", "c2"}});
        // A column put in, cells joined (a row that is one cell across the two), and a table put in a cell: each is one difference that is counted, and the table is as the original had it.
        QVector<TableRow> joined;
        joined.push_back({{}, {cellOf({}, para(run("a1"))), cellOf({}, para(run("a2")))}});
        joined.push_back({{}, {cellOf("<w:gridSpan w:val=\"2\"/>", para(run("b1 b2")))}});
        joined.push_back({{}, {cellOf({}, para(run("c1"))), cellOf({}, para(run("c2")))}});
        QVector<TableRow> nested;
        nested.push_back({{}, {cellOf({}, para(run("a1"))), cellOf({}, para(run("a2")))}});
        nested.push_back({{}, {cellOf({}, para(run("b1")) + gridOfRows({{"in1", "in2"}})), cellOf({}, para(run("b2")))}});
        nested.push_back({{}, {cellOf({}, para(run("c1"))), cellOf({}, para(run("c2")))}});
        QVector<TableRow> vmerged;
        vmerged.push_back({{}, {cellOf("<w:vMerge w:val=\"restart\"/>", para(run("a1"))), cellOf({}, para(run("a2")))}});
        vmerged.push_back({{}, {cellOf("<w:vMerge/>", para(run(""))), cellOf({}, para(run("b2")))}});
        vmerged.push_back({{}, {cellOf({}, para(run("c1"))), cellOf({}, para(run("c2")))}});
        const QVector<std::pair<const char *, QByteArray>> others = {
            {"a column put in", gridOfRows({{"a1", "a2", "a3"}, {"b1", "b2", "b3"}, {"c1", "c2", "c3"}})},
            {"cells joined", tableOf(joined, 2)},
            {"a table put in a cell", tableOf(nested, 2)},
            {"cells joined down", tableOf(vmerged, 2)},
        };
        for (const auto &o : others) {
            const AppCompared r = compareInApp(makeDocx(para(run("p")) + three), makeDocx(para(run("p")) + o.second));
            QVERIFY2(r.status.contains(QStringLiteral("(tables)")), o.first);
            QVERIFY2(r.changes == 0, o.first);
            const Resolved accepted = resolved(r.saved, true);
            QVERIFY2(!accepted.tracked, o.first);
            QVERIFY2(accepted.tables.size() == 1 && rowTexts(accepted.tables[0]) == (QStringList{"a1,a2", "b1,b2", "c1,c2"}) && accepted.tables[0].columns == 2, o.first);
            QVERIFY2(!documentXml(r.saved).contains("<w:trPr><w:ins ") && !documentXml(r.saved).contains("<w:trPr><w:del "), o.first);
        }
        // A row is not taken out of a table that has cells joined down (the model can't record that as a tracked row): counted, and the table is as the original had it.
        QVector<TableRow> merged4 = vmerged;
        merged4.push_back({{}, {cellOf({}, para(run("d1"))), cellOf({}, para(run("d2")))}});
        {
            const AppCompared m = compareInApp(makeDocx(para(run("p")) + tableOf(merged4, 2)), makeDocx(para(run("p")) + tableOf(vmerged, 2)));
            QVERIFY2(m.status.contains(QStringLiteral("(tables)")), qPrintable(m.status));
            QVERIFY(!documentXml(m.saved).contains("<w:trPr><w:del "));
            QCOMPARE(resolved(m.saved, true).tables.value(0).rows.size(), 4);
        }
        // A table that holds cells joined down is never taken out as tracked rows (the model can't record that): counted.
        AppCompared r = compareInApp(makeDocx(para(run("p")) + tableOf(vmerged, 2)), makeDocx(para(run("p"))));
        QVERIFY2(r.status.contains(QStringLiteral("(tables)")), qPrintable(r.status));
        QVERIFY(!documentXml(r.saved).contains("<w:trPr><w:del "));
        // A table in a header, a footer, or a note is told apart cell by cell only: a table put in is counted there.
        NoteDoc a, b;
        a.body = b.body = para(run("same"));
        a.header = para(run("h"));
        b.header = para(run("h")) + gridOfRows({{"x1", "x2"}});
        CompareContext context;
        auto original = open(noteDocx(a)), revised = open(noteDocx(b));
        QString note;
        QVERIFY(compareDocumentsWith(context, *original, *revised, CompareOptions(), nullptr, nullptr, {}, &note));
        QCOMPARE(context.work.tablesPut, qint64(0));
        QVERIFY(context.work.notMarked >= 1);
    }

    void theRowsAndTablesMarkedAreHeldToALimitAndAnHonestCountIsMadePastIt()
    {
        // A table of 300 rows against one with the same rows in another order: rows are put in and taken out as tracked rows only within the limit; past it the table is counted and left as it was.
        const int n = 300;
        QVector<QStringList> rows, shuffled;
        for (int i = 0; i < n; ++i) rows.push_back({QStringLiteral("k%1").arg(i), QStringLiteral("v%1").arg(i)});
        for (int i = 0; i < n; ++i) shuffled.push_back(rows[(i * 7 + 3) % n]);   // (7 and 300 have no factor in common: every row once)
        const QByteArray one = para(run("p")) + gridOfRows(rows), two = para(run("p")) + gridOfRows(shuffled);
        CompareLimitsGuard guard;
        testContext().limits.tableRows = 50;
        QString note;
        auto result = compared(one, two, CompareOptions(), &note);
        QVERIFY(result);
        const CompareWork w = testContext().work;
        QCOMPARE(w.rowsLined, qint64(4 * n));            // (the rows of both tables, lined up and likened: each counted once for each)
        QCOMPARE(w.rowsPut + w.rowsTaken, qint64(0));    // (and none was marked: the rows to mark are past the limit)
        QCOMPARE(w.tablesPut + w.tablesTaken, qint64(0));
        QCOMPARE(w.notMarked, qint64(1));
        QVERIFY2(note.contains(QStringLiteral("Too many rows and tables changed")), qPrintable(note));
        QCOMPARE(savedTables(documentXml(result->toDocx())).value(0).rows.size(), n);
        QVERIFY(!documentXml(result->toDocx()).contains("<w:trPr><w:ins "));
        // With room for them all the same rows are marked (and they accept and reject to the two tables).
        testContext().limits.tableRows = 100000;
        result = compared(one, two);
        QVERIFY(result);
        QVERIFY(testContext().work.rowsPut + testContext().work.rowsTaken > 50);
        QCOMPARE(testContext().work.notMarked, qint64(0));
        // Two 5,000-row tables, one with its rows in another order: the lining up is counted (10,000 rows), and the 9,000 and more rows to mark are past the limit, so the table is counted.
        testContext().limits = CompareLimits();
        QVector<QStringList> big, bigShuffled;
        for (int i = 0; i < 5000; ++i) big.push_back({QStringLiteral("k%1").arg(i), QStringLiteral("v%1").arg(i)});
        for (int i = 0; i < 5000; ++i) bigShuffled.push_back(big[(i * 7 + 3) % 5000]);
        result = compared(para(run("p")) + gridOfRows(big), para(run("p")) + gridOfRows(bigShuffled), CompareOptions(), &note);
        QVERIFY(result);
        QCOMPARE(testContext().work.rowsLined, qint64(20000));   // (the rows of both, lined up and likened)
        QCOMPARE(testContext().work.rowsPut + testContext().work.rowsTaken, qint64(0));
        QCOMPARE(testContext().work.notMarked, qint64(1));
        QVERIFY2(note.contains(QStringLiteral("Too many rows and tables changed")), qPrintable(note));
        // The rows looked at are held to their own limit too: with no room to tell how alike the two tables are, one is taken out and the other put in whole (and they still accept and reject to the two).
        testContext().limits = CompareLimits();
        testContext().limits.alignRows = 100;
        result = compared(one, two, CompareOptions(), &note);
        QVERIFY(result);
        QCOMPARE(testContext().work.rowsLined, qint64(0));
        QCOMPARE(testContext().work.tablesTaken + testContext().work.tablesPut, qint64(2));
        QCOMPARE(testContext().work.notMarked, qint64(0));
        QVERIFY2(note.contains(QStringLiteral("Too many rows and tables")), qPrintable(note));
    }

    void fiveHundredTablesAreAllToldApartWithinTheLimitsAndAHostileNestAddsNoWork()
    {
        // 500 tables with a paragraph between each, every one with a cell changed: told apart cell by cell, each once.
        QByteArray one, two;
        for (int i = 0; i < 500; ++i) {
            one += para(run(qPrintable(QStringLiteral("para %1").arg(i)))) + gridOfRows({{QStringLiteral("a%1").arg(i), "x"}, {"y", "z"}});
            two += para(run(qPrintable(QStringLiteral("para %1").arg(i)))) + gridOfRows({{QStringLiteral("a%1").arg(i), "x"}, {"y", QStringLiteral("z%1").arg(i)}});
        }
        int changes = 0;
        auto result = compared(one, two, CompareOptions(), nullptr, &changes);
        QVERIFY(result);
        QCOMPARE(changes, 500);
        QCOMPARE(testContext().work.notMarked, qint64(0));
        QCOMPARE(testContext().work.tablesPut + testContext().work.tablesTaken, qint64(0));
        QCOMPARE(testContext().work.alignBlocks, qint64(2 * 1500));   // (the body: 500 paragraphs, 500 tables, and 500 paragraphs after them, in each copy)
        // 500 tables, each replaced by one of another shape: all taken out and put in as tracked tables (2,000 rows in all, within the limit).
        QByteArray three;
        for (int i = 0; i < 500; ++i) three += para(run(qPrintable(QStringLiteral("para %1").arg(i)))) + gridOfRows({{QStringLiteral("q%1").arg(i), "r"}});
        result = compared(one, three);
        QVERIFY(result);
        QCOMPARE(testContext().work.tablesTaken, qint64(500));
        QCOMPARE(testContext().work.tablesPut, qint64(500));
        QCOMPARE(testContext().work.rowsTaken + testContext().work.rowsPut, qint64(1500));
        QCOMPARE(testContext().work.notMarked, qint64(0));
        // A table 30 deep (the file holds only as many as it reads as tables) is one difference that is counted, with no row lined up and no table marked.
        result = compared(nestedTables(30, "leaf one"), nestedTables(30, "leaf two"));
        QVERIFY(result);
        QCOMPARE(testContext().work.rowsLined, qint64(2));   // (the one row of each outer table, to tell how alike they are; no row of them is lined up)
        QCOMPARE(testContext().work.tablesPut + testContext().work.tablesTaken, qint64(0));
        QCOMPARE(testContext().work.notMarked, qint64(1));
    }

    void aStretchTheCompareHasNoRoomToLineUpIsTakenOutAndPutInWholeAndSaidSo()
    {
        auto bodyOf = [](const char *prefix, int n) {
            QByteArray body;
            for (int i = 0; i < n; ++i) body += para(run(qPrintable(QStringLiteral("%1%2 alpha beta gamma delta").arg(QLatin1String(prefix)).arg(i))));
            return body;
        };
        const QByteArray one = bodyOf("one", 60), two = bodyOf("two", 60);
        CompareLimitsGuard guard;
        // With the limit of cells of the lining up at 100, the 60 against 60 paragraphs (3,600 cells) are not lined up: all are taken out with one deletion and put in with one insertion.
        testContext().limits.matchCells = 100;
        QString note;
        int changes = 0;
        auto result = compared(one, two, CompareOptions(), &note, &changes);
        QVERIFY(result);
        QCOMPARE(changes, 2);
        QCOMPARE(testContext().work.matchLeft, qint64(120));
        QCOMPARE(testContext().work.diffCells, qint64(0));   // (no paragraph was told apart word by word)
        QVERIFY2(note.contains(QStringLiteral("taken out and put in whole")), qPrintable(note));
        verifyAcceptsAndRejects(one, two);
        // With the room, the same paragraphs are lined up (none is the same), paired in order and told apart word by word: many changes, and no word of the note.
        testContext().limits = CompareLimits();
        result = compared(one, two, CompareOptions(), &note, &changes);
        QVERIFY(result);
        QVERIFY(changes > 2);
        QCOMPARE(testContext().work.matchLeft, qint64(0));
        QVERIFY2(!note.contains(QStringLiteral("taken out and put in whole")), qPrintable(note));
        // Related documents are not changed by the limit: the same paragraphs with one changed are lined up as they were, whatever is left of the room.
        const QByteArray related = bodyOf("one", 60);
        QByteArray changed = bodyOf("one", 30) + para(run("a new paragraph")) + bodyOf("one", 60).mid(bodyOf("one", 30).size());
        testContext().limits.matchCells = 100000;
        result = compared(related, changed, CompareOptions(), &note, &changes);
        QVERIFY(result);
        QCOMPARE(changes, 1);
        QCOMPARE(testContext().work.matchLeft, qint64(0));
        // Two unrelated texts of 2,100 paragraphs (4,410,000 cells, more than a table of lengths is made of): taken out and put in whole at the limit of the table itself, in a counted amount of work.
        testContext().limits = CompareLimits();
        const QByteArray bigOne = bodyOf("big", 2100), bigTwo = bodyOf("other", 2100);
        result = compared(bigOne, bigTwo, CompareOptions(), &note, &changes);
        QVERIFY(result);
        QCOMPARE(changes, 2);
        QCOMPARE(testContext().work.matchLeft, qint64(4200));
        QCOMPARE(testContext().work.matchCells, qint64(0));
        QCOMPARE(testContext().work.diffCells, qint64(0));
        // 20,000 paragraphs each, as unrelated: the same, in a number of changes that does not grow with the text.
        result = compared(bodyOf("x", 20000), bodyOf("y", 20000), CompareOptions(), &note, &changes);
        QVERIFY(result);
        QCOMPARE(changes, 2);
        QCOMPARE(testContext().work.matchLeft, qint64(40000));
        QCOMPARE(testContext().work.diffCells, qint64(0));
    }

    void aDocumentComparedWithItselfReportsNothingInEveryKindOfStory()
    {
        const QByteArray file = noteDocx(everyKindOfStory());
        {
            auto original = open(file), revised = open(file);
            QVERIFY(original && revised);
            CompareContext context;
            CompareOptions o;
            o.author = QStringLiteral("Rev");
            int changes = -1;
            QString note;
            auto result = compareDocumentsWith(context, *original, *revised, o, &changes, nullptr, {}, &note);
            QVERIFY(result);
            QCOMPARE(changes, 0);
            QCOMPARE(context.work.notMarked, qint64(0));
            QVERIFY2(note.isEmpty(), qPrintable(note));
            QCOMPARE(context.work.boxesRead, qint64(2));   // (the text box of each, and no other thing read as one)
        }
        const AppCompared r = compareInApp(file, file);
        QCOMPARE(r.changes, 0);
        QVERIFY2(!r.status.contains(QStringLiteral("can't mark yet")), qPrintable(r.status));
        QVERIFY(!resolved(r.saved, true).tracked);
    }

    void onlyRealTextBoxesAreCountedAgainstTheLimitOfTextBoxes()
    {
        // Notes' marks are not text boxes: a limit of one text box is not reached by a document with four notes and none.
        NoteDoc one = everyKindOfStory(), two = everyKindOfStory();
        one.body = markedWords({2, 3, 4, 5});
        two.body = one.body;
        two.notes[1] = "second note, edited";
        {
            CompareContext context;
            context.limits.boxes = 1;
            context.limits.drawings = 1;
            auto original = open(noteDocx(one)), revised = open(noteDocx(two));
            QString note;
            QVERIFY(compareDocumentsWith(context, *original, *revised, CompareOptions(), nullptr, nullptr, {}, &note));
            QVERIFY2(!note.contains(QStringLiteral("text boxes")) && !note.contains(QStringLiteral("pictures and shapes")), qPrintable(note));
            QCOMPARE(context.work.drawings, qint64(0));
            QCOMPARE(context.work.boxesRead, qint64(0));
        }
        // Drawn objects are looked at within their own limit, and the note says so: two of each document are looked at, and the third of each is not.
        NoteDoc boxes;
        boxes.body = para(textBoxRun("one") + textBoxRun("two") + textBoxRun("three"));
        {
            CompareContext context;
            context.limits.drawings = 2;
            auto original = open(noteDocx(boxes)), revised = open(noteDocx(boxes));
            QString note;
            QVERIFY(compareDocumentsWith(context, *original, *revised, CompareOptions(), nullptr, nullptr, {}, &note));
            QVERIFY2(note.contains(QStringLiteral("Too many pictures and shapes")), qPrintable(note));
            QCOMPARE(context.work.drawings, qint64(4));
            QCOMPARE(context.work.boxesRead, qint64(4));
        }
    }

    void theStoriesOfNotesAreMadeOnlyWithinTheLimitOfStories()
    {
        NoteDoc many;
        many.notes = {"n1", "n2", "n3", "n4", "n5", "n6", "n7"};
        many.body = markedWords({2, 3, 4, 5, 6, 7, 8});
        auto original = open(noteDocx(many)), revised = open(noteDocx(many));
        CompareContext context;
        context.limits.stories = 2;
        resetNoteStoriesMadeForTest();
        QString note;
        QVERIFY(compareDocumentsWith(context, *original, *revised, CompareOptions(), nullptr, nullptr, {}, &note));
        QVERIFY2(note.contains(QStringLiteral("Too many notes")), qPrintable(note));
        QCOMPARE(context.work.stories, qint64(3));   // (the text, and two notes)
        QVERIFY2(noteStoriesMadeForTest() <= 4, qPrintable(QString::number(noteStoriesMadeForTest())));   // (two of each document, not all seven of each)
    }

    void theNoteOfTheCountNamesOnlyTheKindsItCounted()
    {
        auto noteOf = [](const NoteDoc &a, const NoteDoc &b, qint64 *count = nullptr) {
            CompareContext context;
            auto original = open(noteDocx(a)), revised = open(noteDocx(b));
            QString note;
            [&] { QVERIFY(compareDocumentsWith(context, *original, *revised, CompareOptions(), nullptr, nullptr, {}, &note)); }();
            if (count) *count = context.work.notMarked;
            return note;
        };
        NoteDoc one, two;
        one.body = two.body = twoByTwo("a1", "a2", "b1", "b2");
        two.body = tableOf({{{}, {cellOf({}, para(run("a1"))), cellOf({}, para(run("a2"))), cellOf({}, para(run("a3")))}}, {{}, {cellOf({}, para(run("b1"))), cellOf({}, para(run("b2"))), cellOf({}, para(run("b3")))}}}, 3);
        qint64 count = 0;
        QString note = noteOf(one, two, &count);
        QCOMPARE(count, qint64(1));
        QVERIFY2(note.contains(QStringLiteral("can't mark yet (tables)")), qPrintable(note));   // (a table, and nothing else is named)
        // A text box, an endnote, and a note put in: three kinds, in the fixed order.
        NoteDoc a, b;
        a.body = para(textBoxRun("box one") + run("x ") + enRef(2));
        b.body = para(textBoxRun("box two") + run("x ") + enRef(2)) + markedWords({2});
        a.endnote = para(run("end one"));
        b.endnote = para(run("end two"));
        b.notes = {"a note"};
        note = noteOf(a, b, &count);
        QCOMPARE(count, qint64(3));
        QVERIFY2(note.contains(QStringLiteral("(footnotes, endnotes, and text boxes)")), qPrintable(note));
        // Two kinds.
        b.notes.clear();
        b.body = para(textBoxRun("box two") + run("x ") + enRef(2));
        note = noteOf(a, b, &count);
        QCOMPARE(count, qint64(2));
        QVERIFY2(note.contains(QStringLiteral("(endnotes and text boxes)")), qPrintable(note));
        QVERIFY2(!note.contains(QStringLiteral("footnotes")) && !note.contains(QStringLiteral("tables")), qPrintable(note));
        // A header that one has: its own kind.
        NoteDoc c, d;
        c.body = d.body = para(run("same"));
        d.header = para(run("new header"));
        note = noteOf(c, d, &count);
        QVERIFY2(note.contains(QStringLiteral("(headers or footers)")), qPrintable(note));
        // That kind in a list of two and of three.
        NoteDoc e, f;
        e.body = para(run("x ")) + twoByTwo("a1", "a2", "b1", "b2");
        f.body = para(run("x ")) + markedWords({2}) + twoByTwo("a1", "a2", "b1", "b2");
        f.notes = {"a note"};
        f.header = para(run("new header"));
        note = noteOf(e, f, &count);
        QCOMPARE(count, qint64(2));
        QVERIFY2(note.contains(QStringLiteral("(footnotes and headers or footers)")), qPrintable(note));
        f.body = para(run("x ")) + markedWords({2}) + gridOfRows({{"a1", "a2", "a3"}, {"b1", "b2", "b3"}});   // (a column put in: counted, as a table taken out is no longer)
        note = noteOf(e, f, &count);
        QCOMPARE(count, qint64(3));
        QVERIFY2(note.contains(QStringLiteral("(tables, footnotes, and headers or footers)")), qPrintable(note));
    }

    // ---- the limits

    void textsOfMoreThanThreeThousandWordsAreOneReplacement()
    {
        const QString from = words("w", 3001) + QStringLiteral(" end"), to = words("w", 3001) + QStringLiteral(" fin");
        const QVector<TextEdit> edits = diffText(from, to, CompareOptions());
        QCOMPARE(edits.size(), 1);
        QCOMPARE(edits.first().deleteFrom, 0);
        QCOMPARE(edits.first().deleteTo, int(from.size()));
        QCOMPARE(edits.first().insertText, to);
        const QVector<TextEdit> small = diffText(words("w", 100) + QStringLiteral(" end"), words("w", 100) + QStringLiteral(" fin"), CompareOptions());
        QCOMPARE(small.size(), 1);
        QCOMPARE(small.first().deleteTo - small.first().deleteFrom, 3);
    }

    void moreParagraphsThanTheMoveLimitMeansNoMoveIsLookedFor()
    {
        // (the paragraphs of at least twelve words that are not the same in both, on each side: more of them than the limit, none are looked at; as many as the limit, all are)
        CompareLimitsGuard guard;
        testContext().limits.moveParagraphs = 4;
        auto make = [](const char *prefix, int n) {
            QByteArray out;
            for (int i = 0; i < n; ++i) out += para(run(qPrintable(words(prefix, 11) + QStringLiteral(" n%1").arg(i))));
            return out;
        };
        const QByteArray intro = para(run("Intro")), keep = para(run("Kept paragraph"));
        QString note;
        auto result = compared(intro + make("a", 5) + keep, intro + keep + make("b", 5), CompareOptions(), &note);
        QVERIFY(result);
        QVERIFY2(note.contains(QStringLiteral("Too many changes")), qPrintable(note));
        QCOMPARE(testContext().work.moveComparisons, qint64(0));
        QCOMPARE(testContext().work.moves, qint64(0));
        compared(intro + make("a", 4) + keep, intro + keep + make("b", 4), CompareOptions(), &note);
        QVERIFY2(note.isEmpty(), qPrintable(note));
        QCOMPARE(testContext().work.moveComparisons, qint64(16));
    }

    void moreTextThanTheMoveByteLimitMeansNoMoveIsLookedFor()
    {
        CompareLimitsGuard guard;
        testContext().limits.moveBytes = 100;
        const QByteArray one = para(run("Intro")) + para(run(kMoveText)) + para(run("Middle one")) + para(run("Closing"));
        const QByteArray two = para(run("Intro")) + para(run("Middle one")) + para(run(kMoveText)) + para(run("Closing"));
        QString note;
        auto result = compared(one, two, CompareOptions(), &note);
        QVERIFY(note.contains(QStringLiteral("Too many changes")));
        QCOMPARE(countOf(documentXml(result->toDocx()), "</w:moveFrom>"), 0);
        QCOMPARE(testContext().work.moves, qint64(0));
        verifyAcceptsAndRejects(one, two);
    }

    void theWordsLookedAtToTellHowLikeTwoParagraphsAreAreCapped()
    {
        CompareLimitsGuard guard;
        testContext().limits.moveWork = 60;   // (a pair of the paragraphs below is 24 words)
        // three paragraphs gone and three put in, in another place, all twelve words and none like another
        QByteArray one, two;
        for (int i = 0; i < 3; ++i) {
            one += para(run(qPrintable(words("x", 11) + QStringLiteral(" p%1").arg(i))));
            two += para(run(qPrintable(words("y", 11) + QStringLiteral(" q%1").arg(i))));
        }
        const QByteArray keep = para(run("Kept paragraph")), intro = para(run("Intro"));
        QString note;
        auto result = compared(intro + one + keep, intro + keep + two, CompareOptions(), &note);
        QVERIFY(result);
        QVERIFY(note.contains(QStringLiteral("Too many changes")));
        QVERIFY2(testContext().work.moveWords <= 60, qPrintable(QString::number(testContext().work.moveWords)));
        QCOMPARE(testContext().work.moveComparisons, qint64(2));
        // with room for all of them, all nine pairs are compared
        testContext().limits.moveWork = 100000;
        auto all = compared(intro + one + keep, intro + keep + two, CompareOptions(), &note);
        QVERIFY(note.isEmpty());
        QCOMPARE(testContext().work.moveComparisons, qint64(9));
    }

    void paragraphsPastTheWordTableLimitAreShownAsReplacedWhole()
    {
        CompareLimitsGuard guard;
        testContext().limits.diffCells = 100;   // (a pair of the paragraphs below needs 12 by 12)
        const QByteArray one = para(run("one two three four five six")) + para(run("seven eight nine ten eleven twelve")) + para(run("alpha beta gamma delta epsilon zeta"));
        const QByteArray two = para(run("one two three four five SIX")) + para(run("seven eight nine ten eleven TWELVE")) + para(run("alpha beta gamma delta epsilon ZETA"));
        QString note;
        auto result = compared(one, two, CompareOptions(), &note);
        QVERIFY(result);
        QVERIFY(note.contains(QStringLiteral("Too many changes")));
        QVERIFY2(testContext().work.diffCells <= 100, qPrintable(QString::number(testContext().work.diffCells)));
        QCOMPARE(testContext().work.diffCells, qint64(0));
        verifyAcceptsAndRejects(one, two);
        testContext().limits.diffCells = 100000;
        QString note2;
        auto exact = compared(one, two, CompareOptions(), &note2);
        QVERIFY(note2.isEmpty());
        QCOMPARE(testContext().work.diffCells, qint64(3 * 12 * 12));
    }

    void changesOfFormattingPastTheLimitAreLeftOut()
    {
        CompareLimitsGuard guard;
        testContext().limits.formatChanges = 2;
        const QByteArray one = para(run("a b c d e f g h i j"));
        const QByteArray two = para(boldRun("a") + run(" b ") + boldRun("c") + run(" d ") + boldRun("e") + run(" f ") + boldRun("g") + run(" h i j"));
        QString note;
        auto result = compared(one, two, CompareOptions(), &note);
        QVERIFY(result);
        QVERIFY(note.contains(QStringLiteral("Too many changes")));
        QCOMPARE(testContext().work.formatChanges, qint64(2));
        QCOMPARE(countOf(documentXml(result->toDocx()), "<w:rPrChange"), 2);
        testContext().limits.formatChanges = 20000;
        auto all = compared(one, two, CompareOptions(), &note);
        QVERIFY(note.isEmpty());
        QCOMPARE(testContext().work.formatChanges, qint64(4));
    }

    void changesWithNoPartnerOrNoTextAreHandled()
    {
        // A paragraph with a mark deleted at the end of the document, a deletion with nothing in it, and an insertion that was never closed in the story.
        const QByteArray body = para(run("x") + "<w:del" + rev(1) + "></w:del>", "<w:rPr><w:del" + rev(2) + "/></w:rPr>");
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        QVERIFY(acceptAll(*doc) >= 0);
        QCOMPARE(textWithDeletions(*doc), QStringLiteral("x"));
        QCOMPARE(revisionCount(doc->story()), 0);
        QVERIFY(!documentXml(doc->toDocx()).isEmpty());
    }
    // The twelve-step script every app's threads are run through (tests/pub/threadscript.h): the same observable result as JeffDeck's and JeffCrunch's.
    void commentThreadsRunTheSharedScript()
    {
        WriteThreads w;
        threadscript::run(w, QStringLiteral("Zed Ypsilon"));
    }

    // Delete the comments that are shown: each with the replies under it (a reply that is shown goes alone when none is under it); the others stay.
    void deletingTheCommentsShownTakesTheirRepliesAndNoOthers()
    {
        WriteThreads w;
        QVERIFY(w.start(QStringLiteral("One")));
        QVERIFY(w.start(QStringLiteral("Two")));
        QVERIFY(w.start(QStringLiteral("Three")));
        QVERIFY(w.reply(1, 0, QStringLiteral("Two, reply")));
        QVERIFY(w.reply(1, 1, QStringLiteral("Two, reply to reply")));
        QVERIFY(w.reply(2, 0, QStringLiteral("Three, reply")));
        const int shownReply = w.idOf(1, 2), shownFirst = w.idOf(2, 0);
        QCOMPARE(deleteComments(*w.doc, QSet<int>{shownReply, shownFirst}), 3);   // (the reply to the reply; and Three with its reply)
        QCOMPARE(w.state(), (QStringList{QStringLiteral("One"), QStringLiteral("Two | Two, reply")}));
        QCOMPARE(deleteComments(*w.doc, QSet<int>()), 0);
        QCOMPARE(deleteComments(*w.doc, QSet<int>{12345}), 0);
        QCOMPARE(w.state(), (QStringList{QStringLiteral("One"), QStringLiteral("Two | Two, reply")}));
        QVERIFY(w.doc->undo());
        QCOMPARE(w.threadCount(), 3);
    }

    // Review > Delete > Delete All Comments Shown: the comments Show Markup has on, of the reviewer chosen in the Reviewing pane when it is open; the Reviewing pane lists what it deletes.
    void deleteAllCommentsShownGoesByShowMarkupAndTheReviewerChosen()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        const QByteArray cm = commentElement(1, "Ann", "one", "0000000A") + commentElement(2, "Bob", "two", "0000000B") + commentElement(3, "Ann", "three", "0000000C");
        w.setDocument(open(makeDocxWithComments(para(run("x ") + commented(1, "a") + run(" ") + commented(2, "b") + run(" ") + commented(3, "c")), cm,
                                                "<w15:commentEx w15:paraId=\"0000000A\" w15:done=\"0\"/><w15:commentEx w15:paraId=\"0000000B\" w15:done=\"0\"/><w15:commentEx w15:paraId=\"0000000C\" w15:done=\"0\"/>")),
                      QString());
        WriteDoc *doc = w.document();
        auto authors = [&] {
            QStringList out;
            for (const Comment &c : comments(*doc)) out << c.author;
            out.sort();
            return out;
        };
        QCOMPARE(authors(), (QStringList{"Ann", "Ann", "Bob"}));
        QVERIFY(w.act(QStringLiteral("review.deleteShownComments")));
        // Show Markup has comments off: nothing is shown, nothing goes.
        w.act(QStringLiteral("review.show.comments"))->trigger();
        w.act(QStringLiteral("review.deleteShownComments"))->trigger();
        QCOMPARE(authors().size(), 3);
        w.act(QStringLiteral("review.show.comments"))->trigger();
        // With the pane open on Bob, only Bob's comment is shown, in the pane and for the command.
        w.act(QStringLiteral("review.reviewingPane"))->trigger();
        ReviewPane *pane = w.reviewPane();
        QVERIFY(pane);
        QCOMPARE(pane->commentList()->topLevelItemCount(), 3);
        const int bob = pane->personBox()->findData(QStringLiteral("Bob"));
        QVERIFY(bob > 0 && pane->personBox()->findData(QStringLiteral("Ann")) > 0);
        pane->personBox()->setCurrentIndex(bob);
        QCOMPARE(pane->commentList()->topLevelItemCount(), 1);
        QVERIFY(pane->commentList()->topLevelItem(0)->text(0).contains(QStringLiteral("two")));
        w.act(QStringLiteral("review.deleteShownComments"))->trigger();
        QCOMPARE(authors(), (QStringList{"Ann", "Ann"}));
        QVERIFY(doc->undo());
        QCOMPARE(authors().size(), 3);
        // All reviewers: every comment is shown, and one step takes them all.
        pane->personBox()->setCurrentIndex(0);
        QCOMPARE(pane->commentList()->topLevelItemCount(), 3);
        w.act(QStringLiteral("review.deleteShownComments"))->trigger();
        QCOMPARE(authors().size(), 0);
        QVERIFY(doc->undo());
        QCOMPARE(authors().size(), 3);
    }

    // Delete All Comments Shown goes by the comments themselves: a comment goes when it is shown (by the reviewer chosen), a reply goes with its parent (never left without it), and a reply by another
    // reviewer under a comment that stays is not touched; resolved comments follow the same rule; the number said is the number that went.
    void deleteAllCommentsShownDeletesShownCommentsAndRepliesOfDeletedOnesOnly()
    {
        // Thread 1: Ann (1), a reply by Bob (2), a reply by Ann (3), a reply to Bob's by Carol (6). Thread 4: Carol (4), a reply by Bob (5), resolved. A resolved one by Bob alone (7).
        const QByteArray cm = commentElement(1, "Ann", "one", "0000000A") + commentElement(2, "Bob", "two", "0000000B") + commentElement(3, "Ann", "three", "0000000C") + commentElement(4, "Carol", "four", "0000000D") +
                              commentElement(5, "Bob", "five", "0000000E") + commentElement(6, "Carol", "six", "0000001F") + commentElement(7, "Bob", "seven", "00000020");
        const QByteArray ext = "<w15:commentEx w15:paraId=\"0000000A\" w15:done=\"0\"/><w15:commentEx w15:paraId=\"0000000B\" w15:paraIdParent=\"0000000A\" w15:done=\"0\"/>"
                               "<w15:commentEx w15:paraId=\"0000000C\" w15:paraIdParent=\"0000000A\" w15:done=\"0\"/><w15:commentEx w15:paraId=\"0000000D\" w15:done=\"1\"/>"
                               "<w15:commentEx w15:paraId=\"0000000E\" w15:paraIdParent=\"0000000D\" w15:done=\"1\"/><w15:commentEx w15:paraId=\"0000001F\" w15:paraIdParent=\"0000000B\" w15:done=\"0\"/>"
                               "<w15:commentEx w15:paraId=\"00000020\" w15:done=\"1\"/>";
        const QByteArray body = para(run("x ") + commented(1, "a") + commented(2, "b") + commented(3, "c") + commented(4, "d") + commented(5, "e") + commented(6, "f") + commented(7, "g"));
        auto remaining = [](WriteDoc &doc) {
            QList<int> ids;
            for (const Comment &c : comments(doc)) ids << c.id;
            std::sort(ids.begin(), ids.end());
            return ids;
        };
        auto run_ = [&](const char *person, const QList<int> &left, const QString &said) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocxWithComments(body, cm, ext)), QString());
            WriteDoc *doc = w.document();
            QCOMPARE(remaining(*doc), (QList<int>{1, 2, 3, 4, 5, 6, 7}));
            w.act(QStringLiteral("review.reviewingPane"))->trigger();
            ReviewPane *pane = w.reviewPane();
            QVERIFY(pane);
            const int at = pane->personBox()->findData(QString::fromLatin1(person));
            QVERIFY(at > 0);
            pane->personBox()->setCurrentIndex(at);
            if (QByteArray(person) == "Bob") QCOMPARE(pane->commentList()->topLevelItemCount(), 3);   // (2, 5, and 7: each on its own, as the comment it answers is by another)
            w.act(QStringLiteral("review.deleteShownComments"))->trigger();
            QCOMPARE(remaining(*doc), left);
            QCOMPARE(w.statusBar()->currentMessage(), said);
            // No reply is left without its parent.
            for (const Comment &c : comments(*doc))
                if (c.parent >= 0) QVERIFY(remaining(*doc).contains(c.parent));
            QVERIFY(doc->undo());
            QCOMPARE(remaining(*doc), (QList<int>{1, 2, 3, 4, 5, 6, 7}));
        };
        // Bob: his comments (2, 5, 7) go, with the reply of Carol under 2 (6); Ann's first comment and her reply, and Carol's, stay.
        run_("Bob", {1, 3, 4}, QStringLiteral("4 comments deleted."));
        // Ann: 1 and 3 go; 1's replies by Bob and Carol (2, 6) go with it.
        run_("Ann", {4, 5, 7}, QStringLiteral("4 comments deleted."));
        // Carol: 4 and 6 go; 4's resolved reply by Bob (5) goes with it; 6 had no replies.
        run_("Carol", {1, 2, 3, 7}, QStringLiteral("3 comments deleted."));
        // All reviewers: everything.
        {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocxWithComments(body, cm, ext)), QString());
            w.act(QStringLiteral("review.deleteShownComments"))->trigger();
            QCOMPARE(remaining(*w.document()), QList<int>());
            QCOMPARE(w.statusBar()->currentMessage(), QStringLiteral("7 comments deleted."));
        }
    }

    // The command run with the caret in a header, in a note, or in a text box, with Track Changes on, and in a document protected each way: it deletes the comments of the text in one step that Undo takes back,
    // changes nothing in the story being edited, records no tracked change, and is refused (the comments stay) in a document protected as read only or for forms.
    void deleteAllCommentsShownInHeaderNoteTextBoxTrackingAndProtection()
    {
        const QByteArray cm = commentElement(1, "Ann", "one", "0000000A") + commentElement(2, "Bob", "two", "0000000B");
        const QByteArray ext = "<w15:commentEx w15:paraId=\"0000000A\" w15:done=\"0\"/><w15:commentEx w15:paraId=\"0000000B\" w15:paraIdParent=\"0000000A\" w15:done=\"0\"/>";
        const QByteArray body = para(run("x ") + commented(1, "a") + commented(2, "b"));
        auto window = [&](WriteWindow &w, const QString &protection = QString()) {
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(900, 700);
            w.show();
            if (protection.isEmpty()) {
                w.setDocument(open(makeDocxWithComments(body, cm, ext)), QString());
            } else {
                auto d = open(makeDocxWithComments(body, cm, ext));
                d->setProtection(office::wml::makeDocumentProtection(protection, QString()));
                w.setDocument(open(d->toDocx()), QString());
            }
            w.view()->paginateAll();
        };
        auto count = [](WriteWindow &w) { return int(comments(*w.document()).size()); };
        const QString command = QStringLiteral("review.deleteShownComments");
        for (const QString &where : {QStringLiteral("header"), QStringLiteral("note"), QStringLiteral("box"), QStringLiteral("tracked")}) {
            WriteWindow w;
            window(w);
            WriteDoc *doc = w.document();
            if (where == QLatin1String("header")) {
                QVERIFY(w.view()->enterHeaderFooter(0, false, true));
                QVERIFY(w.view()->inHeaderFooter());
            } else if (where == QLatin1String("note")) {
                QTextCursor c(doc->story());
                c.setPosition(doc->story()->characterCount() - 1);
                QVERIFY(insertFootnote(*doc, c));
                QVERIFY(w.view()->enterFootnote(doc->citedFootnotes().last()));
                QVERIFY(w.view()->inNote());
            } else if (where == QLatin1String("box")) {
                QTextCursor c(doc->story());
                c.setPosition(0);
                QCOMPARE(insertTextBoxAt(*doc, c, QPointF(150, 200), QPointF(310, 262)), PictureResult::Ok);
                w.view()->selectPicture(0);
                QVERIFY(w.view()->beginShapeTextEdit());
                QVERIFY(w.view()->shapeEditor());
            } else {
                doc->setTrackChanges(true);
            }
            const QString before = doc->story()->toPlainText();
            const int revisions = int(documentRevisions(*doc, 100).size());
            w.act(command)->trigger();
            QCOMPARE(count(w), 0);
            QCOMPARE(w.statusBar()->currentMessage(), QStringLiteral("2 comments deleted."));
            QCOMPARE(QString(doc->story()->toPlainText()).remove(QChar(0xFFFC)), QString(before).remove(QChar(0xFFFC)));   // (the marks of the comments went, the words stayed)
            QCOMPARE(int(documentRevisions(*doc, 100).size()), revisions);
            QVERIFY(doc->undo());
            QCOMPARE(count(w), 2);
            QCOMPARE(doc->story()->toPlainText(), before);
        }
        // Protection: comments only and tracked changes allow it; read only and forms refuse it, and the comments stay.
        for (const QString &kind : {QStringLiteral("comments"), QStringLiteral("trackedChanges"), QStringLiteral("readOnly"), QStringLiteral("forms")}) {
            WriteWindow w;
            window(w, kind);
            QCOMPARE(count(w), 2);
            w.act(command)->trigger();
            const bool allowed = kind == QLatin1String("comments") || kind == QLatin1String("trackedChanges");
            QCOMPARE(count(w), allowed ? 0 : 2);
            QCOMPARE(w.statusBar()->currentMessage().contains(QLatin1String("reading only")), !allowed);
        }
    }

    // The file keeps a thread with its replies both ways; and a file whose comments are not touched is written with the same comment parts.
    void threadsAreKeptBothWaysAndAnUntouchedFileKeepsItsParts()
    {
        WriteThreads w;
        QVERIFY(w.start(QStringLiteral("Q")));
        QVERIFY(w.reply(0, 0, QStringLiteral("R1")));
        QVERIFY(w.reply(0, 1, QStringLiteral("R2")));
        QVERIFY(w.resolve(0, true));
        const QByteArray saved = w.doc->toDocx();
        auto back = open(saved);
        QVERIFY(back);
        WriteThreads r;
        r.doc = std::move(back);
        QCOMPARE(r.state(), QStringList{QStringLiteral("Q | R1 | R2 [resolved]")});
        QCOMPARE(r.author(0, 2), QStringLiteral("Zed Ypsilon"));
        // saved again with nothing changed: the same parts, byte for byte (and they are there)
        QVERIFY(!partOf(saved, "/word/comments.xml").isEmpty() && partOf(saved, "/word/commentsExtended.xml").contains("paraIdParent"));
        const QByteArray again = r.doc->toDocx();
        for (const char *part : {"/word/comments.xml", "/word/commentsExtended.xml", "/word/commentsIds.xml", "/word/people.xml", "/word/document.xml"}) {
            QCOMPARE(partOf(again, part), partOf(saved, part));
        }
        // a file from elsewhere, opened and saved with no change
        const QByteArray cm = commentElement(1, "Ann", "Question", "0000000A") + commentElement(2, "Bob", "Answer", "0000000B");
        const QByteArray original = makeDocxWithComments(para(run("a ") + commented(1, "range") + commented(2, "range") + run(" b")), cm,
                                                         "<w15:commentEx w15:paraId=\"0000000A\" w15:done=\"0\"/><w15:commentEx w15:paraId=\"0000000B\" w15:paraIdParent=\"0000000A\" w15:done=\"0\"/>",
                                                         "<w16cid:commentId w16cid:paraId=\"0000000A\" w16cid:durableId=\"11111111\"/><w16cid:commentId w16cid:paraId=\"0000000B\" w16cid:durableId=\"22222222\"/>");
        auto theirs = open(original);
        QVERIFY(theirs);
        const QByteArray resaved = theirs->toDocx();
        for (const char *part : {"/word/comments.xml", "/word/commentsExtended.xml", "/word/commentsIds.xml"})
            QCOMPARE(partOf(resaved, part), partOf(original, part));
    }

    // A list of comments whose parents loop, or name a comment that is not there, gives each comment once and ends.
    void threadsOfHostileParentsEndAndEachCommentIsOnceInItsThread()
    {
        const auto make = [](int id, int parent) {
            Comment c;
            c.id = id;
            c.parent = parent;
            return c;
        };
        const QVector<Comment> all{make(1, 2), make(2, 1), make(3, -1), make(4, 3), make(5, 99), make(6, 6)};
        const auto ids = [](const QVector<Comment> &list) {
            QList<int> out;
            for (const Comment &c : list) out << c.id;
            std::sort(out.begin(), out.end());
            return out;
        };
        QCOMPARE(ids(threadOf(all, 1)), (QList<int>{1, 2}));
        QCOMPARE(ids(threadOf(all, 2)), (QList<int>{1, 2}));
        QCOMPARE(ids(threadOf(all, 3)), (QList<int>{3, 4}));
        QCOMPARE(ids(threadOf(all, 5)), (QList<int>{5}));
        QCOMPARE(ids(threadOf(all, 6)), (QList<int>{6}));
        QVERIFY(threadOf(all, 77).isEmpty());
        QCOMPARE(threadRootOf(all, 4), 3);
        QCOMPARE(threadRootOf(all, 3), 3);
        // a parent that is not in the document: the comment is its own root
        QCOMPARE(threadRootOf(all, 5), 5);
        QCOMPARE(threadRootOf(all, 6), 6);
        // (a loop ends at some comment of it)
        const int loopRoot = threadRootOf(all, 1);
        QVERIFY(loopRoot == 1 || loopRoot == 2);
    }

    // A reply to a comment whose parent the file names but does not hold works, and deleting takes the comment and its reply.
    void aCommentWhoseParentIsMissingCanBeRepliedToAndDeleted()
    {
        const QByteArray cm = commentElement(1, "Ann", "Question", "0000000A") + commentElement(2, "Bob", "Answer", "0000000B");
        auto doc = open(makeDocxWithComments(para(run("a ") + commented(1, "range") + commented(2, "range") + run(" b")), cm,
                                             "<w15:commentEx w15:paraId=\"0000000A\" w15:done=\"0\"/><w15:commentEx w15:paraId=\"0000000B\" w15:paraIdParent=\"0000FFFF\" w15:done=\"0\"/>"));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed Ypsilon"), QStringLiteral("ZY"));
        const int reply = replyToComment(*doc, 2, QStringLiteral("to the orphan"));
        QVERIFY(reply > 0);
        QCOMPARE(commentById(*doc, reply)->parent, 2);
        QCOMPARE(deleteComment(*doc, 2), 2);
        QCOMPARE(int(comments(*doc).size()), 1);
    }

    // A reply to a reply is written under the first comment: its paraIdParent is the paraId of the root.
    void aReplyToAReplyIsWrittenWithTheRootsParaIdAsItsParent()
    {
        WriteThreads w;
        QVERIFY(w.start(QStringLiteral("Q")));
        QVERIFY(w.reply(0, 0, QStringLiteral("R1")));
        QVERIFY(w.reply(0, 1, QStringLiteral("R2")));
        const QByteArray saved = w.doc->toDocx();
        const QString commentsXml = QString::fromUtf8(partOf(saved, "/word/comments.xml")), ext = QString::fromUtf8(partOf(saved, "/word/commentsExtended.xml"));
        QStringList paraIds;
        QRegularExpressionMatchIterator it = QRegularExpression(QStringLiteral("w14:paraId=\"([0-9A-Fa-f]{8})\"")).globalMatch(commentsXml);
        while (it.hasNext()) paraIds << it.next().captured(1);
        QCOMPARE(int(paraIds.size()), 3);
        QRegularExpressionMatchIterator parents = QRegularExpression(QStringLiteral("w15:paraIdParent=\"([0-9A-Fa-f]{8})\"")).globalMatch(ext);
        QStringList seen;
        while (parents.hasNext()) seen << parents.next().captured(1);
        QCOMPARE(seen, (QStringList{paraIds[0], paraIds[0]}));
    }

    // Nothing is refused without a word: a reply at the cap, an edit that is too long, and a new comment each say why.
    void theReviewingPaneAndTheWindowSayWhyAnEditIsRefused()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        const QByteArray cm = commentElement(1, "Ann", "A question", "0000000A");
        w.setDocument(open(makeDocxWithComments(para(run("see ") + commented(1, "this") + run(" more words here")), cm, "<w15:commentEx w15:paraId=\"0000000A\" w15:done=\"0\"/>")), QString());
        w.document()->setReviewer(QStringLiteral("Zed Ypsilon"), QStringLiteral("ZY"));
        w.act(QStringLiteral("review.reviewingPane"))->trigger();
        ReviewPane *pane = w.reviewPane();
        QVERIFY(pane);
        pane->commentList()->topLevelItem(0)->setSelected(true);
        // a reply at the cap
        jp::threads::setCapsForTest(0, 1);
        pane->replyField()->setText(QStringLiteral("first"));
        QVERIFY(pane->postReply());
        w.statusBar()->clearMessage();
        pane->commentList()->topLevelItem(0)->setSelected(true);
        pane->replyField()->setText(QStringLiteral("second"));
        QVERIFY(!pane->postReply());
        QVERIFY2(w.statusBar()->currentMessage().contains(QStringLiteral("1 replies")), qPrintable(w.statusBar()->currentMessage()));
        QCOMPARE(pane->replyField()->text(), QStringLiteral("second"));   // (what was typed is kept)
        jp::threads::setCapsForTest(0, 0);
        // an edit that is too long is said, and the comment is as it was
        w.statusBar()->clearMessage();
        pane->commentList()->topLevelItem(0)->setSelected(true);
        withDialog([&] { Q_EMIT pane->commentList()->itemDoubleClicked(pane->commentList()->topLevelItem(0), 0); }, QString(), [](QDialog *d) {
            qobject_cast<QInputDialog *>(d)->setTextValue(QString(40000, QLatin1Char('x')));
        });
        QVERIFY2(w.statusBar()->currentMessage().contains(QStringLiteral("32767")), qPrintable(w.statusBar()->currentMessage()));
        QCOMPARE(commentById(*w.document(), 1)->text, QStringLiteral("A question"));
        // a new comment that is too long, and one at the cap, each have their own words
        w.statusBar()->clearMessage();
        withDialog([&] { w.act(QStringLiteral("review.newComment"))->trigger(); }, QString(), [](QDialog *d) { qobject_cast<QInputDialog *>(d)->setTextValue(QString(40000, QLatin1Char('x'))); });
        const QString tooLong = w.statusBar()->currentMessage();
        QVERIFY2(tooLong.contains(QStringLiteral("32767")), qPrintable(tooLong));
        w.statusBar()->clearMessage();
        jp::threads::setCapsForTest(1, 0);
        withDialog([&] { w.act(QStringLiteral("review.newComment"))->trigger(); }, QString(), [](QDialog *d) { qobject_cast<QInputDialog *>(d)->setTextValue(QStringLiteral("short")); });
        jp::threads::setCapsForTest(0, 0);
        const QString atCap = w.statusBar()->currentMessage();
        QVERIFY2(atCap.contains(QStringLiteral("1 comment threads")), qPrintable(atCap));
        QVERIFY(atCap != tooLong);
    }

    // The Reviewing Pane lists a thread's replies in the order of their references, and a document of more changes than the list holds still lists its comments.
    void theReviewingPaneModelListsRepliesInOrderAndNeverLosesCommentsToRevisions()
    {
        WriteThreads w;
        QVERIFY(w.start(QStringLiteral("Q")));
        QVERIFY(w.reply(0, 0, QStringLiteral("R1")));
        QVERIFY(w.reply(0, 1, QStringLiteral("R2")));
        QVERIFY(w.reply(0, 2, QStringLiteral("R3")));
        const jp::review::ChangeList list = reviewChanges(*w.doc);
        QCOMPARE(list.size(), 1);
        QCOMPARE(list.changes[0].replies.size(), 3);
        QCOMPARE(list.changes[0].replies[0].text, QStringLiteral("R1"));
        QCOMPARE(list.changes[0].replies[1].text, QStringLiteral("R2"));
        QCOMPARE(list.changes[0].replies[2].text, QStringLiteral("R3"));
        // more revisions than the list holds, and a comment
        QByteArray body = commented(1, "range");
        for (int i = 0; i < jp::review::kMaxChanges + 5; ++i) body += inserted(100 + i, "x", "Bob");
        const QByteArray cm = commentElement(1, "Ann", "Question", "0000000A");
        auto doc = open(makeDocxWithComments(para(body), cm));
        QVERIFY(doc);
        const jp::review::ChangeList big = reviewChanges(*doc);
        QVERIFY(big.tooMany);
        QCOMPARE(big.size(), jp::review::kMaxChanges);
        int commentsListed = 0;
        for (const auto &c : big.changes) commentsListed += c.kind == jp::review::Kind::Commented;
        QCOMPARE(commentsListed, 1);
    }

    // A document with a tracked change, and the document as it was before the change: Reject All gives back the saved bytes of the second, Accept All leaves no marks and the bytes of `accepted`,
    // each is one step, and undo gives back the saved bytes of the tracked document.
    static void verifyRejectAndAcceptRestore(const QByteArray &before, const QByteArray &tracked, const QByteArray &accepted, const char *what, bool markFirstToo = true)
    {
        const QByteArray was = documentXml(open(makeDocx(before))->toDocx()), acc = documentXml(open(makeDocx(accepted))->toDocx());
        for (const bool accept : {false, true}) {
            auto doc = open(makeDocx(tracked));
            QVERIFY2(doc, what);
            const QByteArray marked = documentXml(doc->toDocx());
            QVERIFY2((accept ? acceptAll(*doc) : rejectAll(*doc)) > 0, what);
            QCOMPARE(revisionCount(doc->story()), 0);
            const QByteArray x = documentXml(doc->toDocx());
            QVERIFY2(x == (accept ? acc : was), QByteArray(what) + (accept ? ", accepted: " : ", rejected: ") + x);
            QVERIFY2(!x.contains("<w:ins ") && !x.contains("<w:del "), what);
            QVERIFY2(doc->undo(), what);
            QVERIFY2(!doc->canUndo(), what);   // (one step)
            QVERIFY2(documentXml(doc->toDocx()) == marked, what);
            QVERIFY2(doc->redo(), what);
            QVERIFY2(documentXml(doc->toDocx()) == x, what);
        }
        // One change at a time, in both directions of the review pane (next change and previous).
        for (const bool accept : {false, true}) {
            for (const bool backwards : {false, true}) {
                if (backwards && !accept && !markFirstToo) continue;   // (a mark rejected before its own words leaves an empty paragraph: a plain one is not a change to take out)
                auto doc = open(makeDocx(tracked));
                QVERIFY2(doc, what);
                for (int guard = 0; guard < 8 && revisionCount(doc->story()) > 0; ++guard) {
                    const QVector<Revision> all = revisionsIn(doc->story());
                    const Revision r = backwards ? all.last() : all.first();
                    QVERIFY2(resolveRevisions(*doc, doc->story(), {r}, accept) >= 0, what);
                }
                QCOMPARE(revisionCount(doc->story()), 0);
                QVERIFY2(documentXml(doc->toDocx()) == (accept ? acc : was), what);
            }
        }
    }

    // What Reject All does with a paragraph that has a tracked inserted mark and the section's properties: it takes the section break out with the mark (a paragraph like that may be an inserted
    // section break, and rejecting that one gives back the document as it was). Whether a break on a text paragraph should instead go to the joined paragraph awaits evidence from files made
    // in the reference program (see EVIDENCE-NEEDED.md); this only records what is.
    void aTrackedInsertedMarkWithASectionBreakIsTakenOutWithItWhenRejected()
    {
        const QByteArray mk = "<w:rPr><w:ins" + rev(90) + "/></w:rPr>", sect = sectionProps(12240, 15840);
        // an inserted section break: its paragraph is empty
        verifyRejectAndAcceptRestore(para(run("One")) + para(run("Two")), para(run("One")) + para(QByteArray(), sect + mk) + para(run("Two")),
                                     para(run("One")) + para(QByteArray(), sect) + para(run("Two")), "inserted break");
        // a text paragraph with a break: the words join the next, and the break goes
        auto doc = open(makeDocx(para(run("Two"), sect + mk) + para(run("Three"))));
        QVERIFY(doc);
        QVERIFY(rejectAll(*doc) > 0);
        QCOMPARE(documentXml(doc->toDocx()), documentXml(open(makeDocx(para(run("Two") + run("Three"))))->toDocx()));
    }

    // Each paragraph of a saved document as "text|style|S" (S: the section's properties sit in it), without the section of the body.
    static QStringList shapeOf(const QByteArray &zip)
    {
        QString x = QString::fromUtf8(documentXml(zip));
        x.remove(QRegularExpression(QStringLiteral("<w:sectPr[^>]*>(?:(?!</w:sectPr>).)*</w:sectPr>\\s*</w:body>")));
        QStringList out;
        static const QRegularExpression para(QStringLiteral("<w:p(?: [^>]*)?(?:/>|>(.*?)</w:p>)"), QRegularExpression::DotMatchesEverythingOption);
        for (auto it = para.globalMatch(x); it.hasNext();) {
            const QString p = it.next().captured(1);
            QString text;
            static const QRegularExpression t(QStringLiteral("<w:t(?: [^>]*)?>([^<]*)</w:t>"));
            for (auto m = t.globalMatch(p); m.hasNext();) text += m.next().captured(1);
            const QRegularExpressionMatch st = QRegularExpression(QStringLiteral("<w:pStyle w:val=\"([^\"]*)\"")).match(p);
            out << text + QLatin1Char('|') + st.captured(1) + (p.contains(QStringLiteral("<w:sectPr")) ? QStringLiteral("|S") : QString());
        }
        return out;
    }

    // Rejects or accepts all in the saved bytes of `tracked`, one change at a time in both orders too, and checks the paragraphs left; one undo step gives back the saved bytes.
    static void verifyShapes(const QByteArray &body, const QByteArray &styles, const QStringList &rejected, const QStringList &accepted, const char *what)
    {
        const QByteArray tail = sectionProps(12240, 15840);
        for (const bool accept : {false, true}) {
            auto doc = open(makeDocxNumbered(body + tail, styles));
            QVERIFY2(doc, what);
            const QByteArray marked = documentXml(doc->toDocx());
            QVERIFY2((accept ? acceptAll(*doc) : rejectAll(*doc)) > 0, what);
            QCOMPARE(revisionCount(doc->story()), 0);
            const QStringList got = shapeOf(doc->toDocx());
            QVERIFY2(got == (accept ? accepted : rejected), qPrintable(QByteArray(what) + (accept ? " accepted: " : " rejected: ") + got.join(QLatin1Char(';')).toUtf8()));
            QVERIFY2(doc->undo(), what);
            QVERIFY2(!doc->canUndo(), what);   // (one step)
            QVERIFY2(documentXml(doc->toDocx()) == marked, what);
            for (const bool backwards : {false, true}) {
                auto one = open(makeDocxNumbered(body + tail, styles));
                for (int guard = 0; guard < 8 && revisionCount(one->story()) > 0; ++guard) {
                    const QVector<Revision> all = revisionsIn(one->story());
                    QVERIFY2(resolveRevisions(*one, one->story(), {backwards ? all.last() : all.first()}, accept) >= 0, what);
                }
                QCOMPARE(revisionCount(one->story()), 0);
                QCOMPARE(shapeOf(one->toDocx()), accept ? accepted : rejected);
            }
        }
    }

    static QByteArray headingStyles()
    {
        return "<w:style w:type=\"paragraph\" w:default=\"1\" w:styleId=\"Normal\"><w:name w:val=\"Normal\"/></w:style>"
               "<w:style w:type=\"paragraph\" w:styleId=\"Heading1\"><w:name w:val=\"heading 1\"/><w:basedOn w:val=\"Normal\"/><w:pPr><w:keepNext/><w:outlineLvl w:val=\"0\"/></w:pPr></w:style>";
    }

    void anEnterBeforeASectionBreakParagraphGivesItBackWhenRejected()
    {
        const QByteArray mk = "<w:rPr><w:ins" + rev(90) + "/></w:rPr>", sect = sectionProps(12240, 15840);
        verifyShapes(para(run("Two"), mk) + para(run("Three"), sect) + para(QByteArray()), QByteArray(), {"TwoThree||S", "|"}, {"Two|", "Three||S", "|"}, "case 2");
    }

    void anEnterAtTheEndOfASectionBreakParagraphGivesTheBreakBackWhenRejected()
    {
        const QByteArray mk = "<w:rPr><w:ins" + rev(90) + "/></w:rPr>", sect = sectionProps(12240, 15840);
        verifyShapes(para(run("TwoThree"), mk) + para(inserted(91, "More"), sect) + para(QByteArray()), QByteArray(), {"TwoThree||S", "|"}, {"TwoThree|", "More||S", "|"}, "case 3");
    }

    void aTrackedEnterAtTheEndOfAHeadingLeavesOneHeadingWhenRejected()
    {
        const QByteArray mk = "<w:rPr><w:ins" + rev(90) + "/></w:rPr>", head = "<w:pStyle w:val=\"Heading1\"/>";
        const QByteArray second = "<w:rPr><w:rPrChange" + rev(92) + "><w:rPr/></w:rPrChange></w:rPr><w:pPrChange" + rev(93) + "><w:pPr>" + head + "</w:pPr></w:pPrChange>";
        verifyShapes(para(run("Head"), head + mk) + para(inserted(91, "Body"), second), headingStyles(), {"Head|Heading1"}, {"Head|Heading1", "Body|"}, "case 4");
    }

    void aSectionBreakInsertedBetweenTwoParagraphsIsTakenOutWithItsMarkWhenRejected()
    {
        const QByteArray mk = "<w:rPr><w:ins" + rev(90) + "/></w:rPr>", sect = sectionProps(12240, 15840);
        verifyShapes(para(run("Two"), sect + mk) + para(run("Three")), QByteArray(), {"TwoThree|"}, {"Two||S", "Three|"}, "case 1");
    }

    void aMarkRejectedBeforeATableLeavesNoEmptyParagraphAndKeepsTheWordsOfTheParagraph()
    {
        const QByteArray mk = "<w:rPr><w:ins" + rev(90) + "/></w:rPr>";
        const QByteArray tbl = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"2000\"/></w:tblGrid><w:tr><w:tc><w:p><w:r><w:t>cell</w:t></w:r></w:p></w:tc></w:tr></w:tbl>";
        const QByteArray plain = para(run("One")) + tbl + para(run("End"));
        // An inserted paragraph that is empty, and one whose words are inserted too: both go.
        verifyRejectAndAcceptRestore(plain, para(run("One")) + para(QByteArray(), mk) + tbl + para(run("End")), para(run("One")) + para(QByteArray()) + tbl + para(run("End")), "empty");
        verifyRejectAndAcceptRestore(plain, para(run("One")) + para(inserted(91, "new"), mk) + tbl + para(run("End")), para(run("One")) + para(run("new")) + tbl + para(run("End")), "with words", false);
        // Words that were there before stay: only the mark goes, and the paragraph is still before the table.
        verifyRejectAndAcceptRestore(para(run("Two")) + tbl + para(run("End")), para(run("Two"), mk) + tbl + para(run("End")), para(run("Two")) + tbl + para(run("End")), "words kept");
    }

    void aHeadingWithEnterAtItsEndIsGivenBackWithItsPropertiesWhenRejected()
    {
        const QByteArray mk = "<w:rPr><w:ins" + rev(90) + "/></w:rPr>", props = "<w:keepNext/><w:outlineLvl w:val=\"0\"/><w:jc w:val=\"center\"/>";
        const QByteArray before = para(run("Head"), props) + para(run("End"));
        // Enter at the end of the heading (the new paragraph is a plain one), and Enter then words typed in the new paragraph.
        verifyRejectAndAcceptRestore(before, para(run("Head"), props + mk) + para(QByteArray()) + para(run("End")),
                                     para(run("Head"), props) + para(QByteArray()) + para(run("End")), "enter at the end");
        verifyRejectAndAcceptRestore(before, para(run("Head"), props + mk) + para(inserted(91, "typed")) + para(run("End")),
                                     para(run("Head"), props) + para(run("typed")) + para(run("End")), "enter and words");
    }

    void aHundredThousandTrackedMarksAreSettledInCountedWork()
    {
        const QByteArray mk = "<w:rPr><w:ins" + rev(90) + "/></w:rPr>";
        int counts[2] = {0, 0};
        int sizes[2] = {25000, 100000};
        for (int k = 0; k < 2; ++k) {
            QByteArray body;
            body.reserve(sizes[k] * 120);
            // groups of four paragraphs: three marks inserted, the fourth is the one they were joined to
            for (int i = 0; i < sizes[k]; ++i) body += para(run("w"), (i % 4 == 3) ? QByteArray() : mk);
            auto doc = open(makeDocx(body));
            QVERIFY(doc);
            QCOMPARE(revisionCount(doc->story()), sizes[k] - sizes[k] / 4);
            int changes = 0;
            QObject::connect(doc->story(), &QTextDocument::contentsChange, doc->story(), [&](int, int, int) { ++changes; });
            const int done = rejectAll(*doc);
            QCOMPARE(done, sizes[k] - sizes[k] / 4);
            QCOMPARE(revisionCount(doc->story()), 0);
            QCOMPARE(doc->story()->blockCount(), sizes[k] / 4);
            counts[k] = changes;
            // one removal per mark, and a few changes besides for each paragraph: a small constant per mark
            QVERIFY2(changes <= 4 * done, qPrintable(QString::number(changes)));
        }
        // four times the marks, about four times the work (counted changes, not time)
        QVERIFY2(counts[1] <= 4 * counts[0] + 100, qPrintable(QStringLiteral("%1 vs %2").arg(counts[0]).arg(counts[1])));
    }

    // ---------------------------------------------------------------- what each command does while Track Changes is on (slice 1 of tracking everything a person edits)
    static QTextCursor inParagraph(WriteDoc &doc, const char *text, int offset = 1)
    {
        QTextCursor c(doc.story());
        for (QTextBlock b = doc.story()->begin(); b.isValid(); b = b.next())
            if (b.text() == QLatin1String(text)) c.setPosition(b.position() + offset);
        return c;
    }

    static QByteArray twoByTwoTable() { return para(run("before")) + tableOf({{QByteArray(), {cellOf({}, para(run("a1"))), cellOf({}, para(run("a2")))}}, {QByteArray(), {cellOf({}, para(run("b1"))), cellOf({}, para(run("b2")))}}}, 2); }

    static int rowsOf(const QByteArray &xmlText) { return count(xmlText, "<w:tr>") + count(xmlText, "<w:tr "); }

    void everyCommandOfTheWindowIsNamedInTheTrackingPolicy()
    {
        WriteWindow w;
        QStringList unnamed;
        for (const QString &id : w.actionIds()) {
            bool known = false;
            trackPolicyOf(id, &known);
            if (!known) unnamed << id;
        }
        QVERIFY2(unnamed.isEmpty(), qPrintable(unnamed.join(QLatin1Char(' '))));
        QCOMPARE(trackPolicyOf(QStringLiteral("fmt.bold")), TrackPolicy::Tracked);
        QCOMPARE(trackPolicyOf(QStringLiteral("layout.size.a4")), TrackPolicy::Tracked);
        QCOMPARE(trackPolicyOf(QStringLiteral("design.watermark.custom")), TrackPolicy::Untracked);
        QCOMPARE(trackPolicyOf(QStringLiteral("view.ruler")), TrackPolicy::Neutral);
        bool known = true;
        QCOMPARE(trackPolicyOf(QStringLiteral("some.command.added.later"), &known), TrackPolicy::Untracked);
        QVERIFY(!known);
    }

    static int marksIn(const QByteArray &x) { return count(x, "<w:ins ") + count(x, "<w:del ") + count(x, "<w:ins/>") + count(x, "<w:del/>") + count(x, "Change "); }

    // The caret and selection of the walks below: scenario 0 selects a word of the first paragraph, anything else puts the caret in the table's first cell.
    static void putCaret(WriteWindow &w, WriteDoc *doc, int scenario)
    {
        QTextCursor c(doc->story());
        if (scenario == 0) {
            c.setPosition(6);
            c.setPosition(10, QTextCursor::KeepAnchor);
        } else {
            c = inParagraph(*doc, "a1");
        }
        w.view()->setCursor(c);
    }

    // One command run with the caret in the text or in a table's cell, with Track Changes on or off: what the file is after it, whether the status bar said the change was not recorded, and how many
    // Undo steps take it back. The saves are made only where the caller reads them (wantBefore, wantUndos): each is a whole save of the document. docx is the one saved file every run opens.
    static Ran runCommand(WriteWindow &w, const QString &id, bool tracking, int scenario, const QByteArray &docx, bool wantBefore = true, bool wantUndos = true)
    {
        Ran r;
        announce(tracking ? "untracked-on" : "untracked-off", id, scenario);
        w.setDocument(open(docx), QString());
        WriteDoc *doc = w.document();
        doc->setTrackChanges(tracking);
        putCaret(w, doc, scenario);
        const bool outline = id.startsWith(QLatin1String("outline."));
        if (outline) {
            w.act(QStringLiteral("view.outline"))->trigger();
            w.outlineView()->selectParagraphAt(inParagraph(*doc, "gamma").block().position());
        }
        QAction *a = w.act(id);
        r.enabled = a && a->isEnabled();
        if (!r.enabled) return r;
        // (the caret has not moved since: the file as it is before the command is the same save)
        if (wantBefore) r.before = documentXml(doc->toDocx());
        w.statusBar()->clearMessage();
        a->trigger();
        if (outline) w.act(QStringLiteral("view.printLayout"))->trigger();
        r.said = w.statusBar()->currentMessage() == untrackedNoticeText();
        r.after = documentXml(doc->toDocx());
        if (wantUndos)
            while (doc->canUndo() && r.undos < 50 && doc->undo()) ++r.undos;
        return r;
    }

    void aCommandWhoseChangeIsNotRecordedWorksAsWithTrackingOffAndTheStatusBarSaysSo()
    {
        for (const char *id : {"insert.control.text", "design.watermark.1", "insert.equation.design.0"}) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            QTimer closer;
            QObject::connect(&closer, &QTimer::timeout, [] {
                if (QWidget *m = QApplication::activeModalWidget()) m->close();
            });
            closer.start(20);
            const QByteArray docx = makeDocx(para(run("alpha beta")) + para(run("gamma")));
            const Ran on = runCommand(w, QString::fromLatin1(id), true, 0, docx), off = runCommand(w, QString::fromLatin1(id), false, 0, docx);
            QVERIFY2(on.enabled && off.enabled, id);
            QVERIFY2(off.after != off.before, id);
            QVERIFY2(on.after != on.before, id);
            QVERIFY2(on.said, id);
            QVERIFY2(!off.said, id);
            QVERIFY2(on.undos == 1, id);
        }
    }

    // The saved part as it is compared between a run with Track Changes on and one with it off, strictly: byte for byte but for the named differences, which are (1) the numbers that are made fresh each
    // time (the ids of content controls, drawings, bookmarks, and paragraphs); and, for an object put in the text over a selected word, (2) the word is marked deleted where it is simply gone with
    // tracking off (the object itself is not marked inserted: the slice for objects does that), and (3) the mark of the paragraph the object went in (the break is recorded as inserted).
    static QByteArray strictForm(const QByteArray &x, bool objectOverWord)
    {
        QString t = QString::fromUtf8(x);
        if (objectOverWord) {
            // (Only the object's own marks: the one paragraph mark, and the one deletion that holds exactly the selected word; a stray mark anywhere else stays and fails the comparison.)
            const QRegularExpression paragraphMark(QStringLiteral("<w:rPr><w:ins [^>]*/></w:rPr>"));
            const QRegularExpression word(QStringLiteral("<w:del [^>/]*>(?:<w:r>(?:<w:rPr>(?:(?!</w:rPr>).)*</w:rPr>)?<w:delText[^>]*>beta</w:delText></w:r>)</w:del>"), QRegularExpression::DotMatchesEverythingOption);
            if (const auto m = paragraphMark.match(t); m.hasMatch()) t.remove(m.capturedStart(), m.capturedLength());
            if (const auto m = word.match(t); m.hasMatch()) t.remove(m.capturedStart(), m.capturedLength());
        }
        t.replace(QRegularExpression(QStringLiteral("<w:id w:val=\"-?\\d+\"/>")), QStringLiteral("<w:id w:val=\"#\"/>"));
        t.replace(QRegularExpression(QStringLiteral("(<(?:wp:docPr|w:bookmarkStart|w:bookmarkEnd|w:comment)\\b[^>]*? (?:w:)?id=\")\\d+\"")), QStringLiteral("\\1#\""));
        t.replace(QRegularExpression(QStringLiteral("w14:(?:paraId|textId)=\"[0-9A-Fa-f]+\"")), QStringLiteral("w14:x=\"#\""));
        return t.toUtf8();
    }

    // The strict form takes off only the object's own marks (the paragraph's mark and the one deletion of the selected word): a stray mark anywhere else stays, and fails the comparison.
    void theStrictFormKeepsAStrayMarkAndTakesOffOnlyTheObjectsOwn()
    {
        const QByteArray own = "<w:p><w:pPr><w:rPr><w:ins w:id=\"1\" w:author=\"a\"/></w:rPr></w:pPr><w:r><w:t>x</w:t></w:r><w:del w:id=\"2\" w:author=\"a\"><w:r><w:delText xml:space=\"preserve\">beta</w:delText></w:r></w:del></w:p>";
        const QByteArray stray = "<w:p><w:del w:id=\"3\" w:author=\"a\"><w:r><w:delText>gamma</w:delText></w:r></w:del></w:p>";
        const QByteArray clean = strictForm(own, true);
        QVERIFY2(!clean.contains("<w:del") && !clean.contains("<w:ins"), clean.constData());
        QVERIFY(strictForm(own + stray, true).contains("gamma"));
        QVERIFY(strictForm(stray + own, true).contains("gamma"));
        QVERIFY(strictForm(own + QByteArray("<w:p><w:pPr><w:rPr><w:ins w:id=\"4\" w:author=\"a\"/></w:rPr></w:pPr></w:p>"), true).contains("<w:ins"));
    }

    // The walks over every command of the window are cut into chunks: a test function walks at most commandsPerChunk() of the sorted commands of one kind (the ones that are not recorded, or the ones
    // that are), so that no function does more than that share however many commands the window has, and a busy machine that runs it several times slower is still far from the test library's limit
    // for one function. The commands come sorted, so a chunk is a few neighboring groups. There are chunkCount() functions of each kind; the test that follows them fails when a kind outgrows them.
    // Names the command about to run on the error stream, flushed at once: when a program ends in a crash, the last line says which command it was.
    static void announce(const char *walk, const QString &id, int scenario)
    {
        std::fprintf(stderr, "WALK %s %s scenario %d\n", walk, qPrintable(id), scenario);
        std::fflush(stderr);
    }
    static int commandsPerChunk() { return 40; }
    static int chunkCount() { return 14; }       // (the commands that are not recorded: 12 chunks today)
    static int recordedChunkCount() { return 8; }   // (the commands that are recorded: 6 chunks today)

    static QStringList commandsOfKind(WriteWindow &w, bool recorded)
    {
        QStringList ids;
        for (const QString &id : w.actionIds()) {
            const TrackPolicy policy = trackPolicyOf(id);
            if (recorded ? (policy == TrackPolicy::Tracked || policy == TrackPolicy::TrackedInText) : policy == TrackPolicy::Untracked) ids << id;
        }
        return ids;
    }

    void everyCommandIsWalkedByOneChunkOfTheProbes()
    {
        WriteWindow w;
        QVERIFY2(commandsOfKind(w, false).size() <= chunkCount() * commandsPerChunk(), "more commands that are not recorded than the chunk functions walk: add chunks");
        QVERIFY2(commandsOfKind(w, true).size() <= recordedChunkCount() * commandsPerChunk(), "more commands that are recorded than the chunk functions walk: add chunks");
        QVERIFY(!commandsOfKind(w, false).isEmpty() && !commandsOfKind(w, true).isEmpty());
    }

    // The walks prove nothing if the commands they walk are disabled: with the caret as the walks put it, enough of each kind can be run.
    void theWalksHaveEnoughEnabledCommandsToRun()
    {
        const QByteArray docx = makeDocx(para(run("alpha beta")) + para(run("gamma")) + tableOf({{QByteArray(), {cellOf({}, para(run("a1"))), cellOf({}, para(run("a2")))}}, {QByteArray(), {cellOf({}, para(run("b1"))), cellOf({}, para(run("b2")))}}}, 2));
        WriteWindow w;
        int enabled[2] = {0, 0};
        for (int scenario = 0; scenario < 2; ++scenario) {
            w.setDocument(open(docx), QString());
            w.document()->setTrackChanges(true);
            putCaret(w, w.document(), scenario);
            for (int kind = 0; kind < 2; ++kind)
                for (const QString &id : commandsOfKind(w, kind == 1))
                    if (QAction *a = w.act(id); a && a->isEnabled()) ++enabled[kind];
        }
        QVERIFY2(enabled[0] > 200, qPrintable(QString::number(enabled[0])));
        QVERIFY2(enabled[1] > 80, qPrintable(QString::number(enabled[1])));
    }

    // Walks the commands of one chunk that do not record their change, with the caret in the text and in a table's cell: with Track Changes on it changes the file as it does with Track Changes off (the
    // words and parts of it; the time of a field may differ), adds no mark, says so in the status bar, and one Undo takes it back.
    void walkUntracked(int chunk)
    {
        const QByteArray docx = makeDocx(para(run("alpha beta")) + para(run("gamma")) + tableOf({{QByteArray(), {cellOf({}, para(run("a1"))), cellOf({}, para(run("a2")))}}, {QByteArray(), {cellOf({}, para(run("b1"))), cellOf({}, para(run("b2")))}}}, 2));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        QTimer closer;
        QObject::connect(&closer, &QTimer::timeout, [] {
            if (QWidget *m = QApplication::activeModalWidget()) m->close();
        });
        closer.start(20);
        QStringList differs, silent, manySteps;
        const QStringList ids = commandsOfKind(w, false).mid(chunk * commandsPerChunk(), commandsPerChunk());
        for (const QString &id : ids) {
            for (int scenario = 0; scenario < 2; ++scenario) {
                // (the file before the command is read from the run with tracking off, and from the one with it on only when the command changed nothing with it off)
                const Ran off = runCommand(w, id, false, scenario, docx, true, false);
                if (!off.enabled) continue;
                const bool offChanged = off.after != off.before;
                const Ran on = runCommand(w, id, true, scenario, docx, !offChanged, true);
                if (!on.enabled) continue;
                if (!offChanged) {
                    if (on.after != on.before) differs << id;
                    continue;
                }
                // (An object put in the text goes in a paragraph of its own, and that paragraph's break is recorded as it was before: the object is not. In a table's cell nothing is.)
                const bool objectInText = scenario == 0 && (id.startsWith(QLatin1String("insert.chart.")) || id.startsWith(QLatin1String("insert.equation")) || id.startsWith(QLatin1String("insert.textBox.")) ||
                                                           id == QLatin1String("insert.drawingCanvas") || id.startsWith(QLatin1String("insert.worksheet")) || id.startsWith(QLatin1String("mail.rule.")));
                if (const QByteArray a = strictForm(on.after, objectInText), b = strictForm(off.after, false); a != b) {
                    int at = 0;
                    while (at < a.size() && at < b.size() && a[at] == b[at]) ++at;
                    differs << id + QLatin1Char(scenario == 0 ? 't' : 'c');
                    qInfo("DIFF %s %d on[%s] off[%s]", qPrintable(differs.last()), at, a.mid(std::max(0, at - 40), 200).constData(), b.mid(std::max(0, at - 40), 200).constData());
                }
                if (!on.said) silent << id;
                if (on.undos != 1) manySteps << id + QLatin1Char(':') + QString::number(on.undos);
            }
        }
        closer.stop();
        QVERIFY2(differs.isEmpty(), qPrintable(QStringLiteral("differs: ") + differs.join(QLatin1Char(' '))));
        QVERIFY2(silent.isEmpty(), qPrintable(QStringLiteral("silent: ") + silent.join(QLatin1Char(' '))));
        QVERIFY2(manySteps.isEmpty(), qPrintable(QStringLiteral("steps: ") + manySteps.join(QLatin1Char(' '))));
    }

    // Runs the commands of one chunk that are said to be recorded, with the caret in the text and in a table's cell, and checks that a change one makes comes with a mark: a command that changes the
    // file and marks nothing is the worst case (it changes the document with no sign of it).
    void walkRecorded(int chunk)
    {
        const QByteArray docx = makeDocx(para(run("alpha beta")) + para(run("gamma")) + tableOf({{QByteArray(), {cellOf({}, para(run("a1"))), cellOf({}, para(run("a2")))}}, {QByteArray(), {cellOf({}, para(run("b1"))), cellOf({}, para(run("b2")))}}}, 2));
        // (The marks of every part: a note or a header is a part of its own.)
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        QTimer closer;
        QObject::connect(&closer, &QTimer::timeout, [] {
            if (QWidget *m = QApplication::activeModalWidget()) m->close();
        });
        closer.start(20);
        QStringList silent;
        int ran = 0;
        const QStringList ids = commandsOfKind(w, true).mid(chunk * commandsPerChunk(), commandsPerChunk());
        for (const QString &id : ids) {
            for (int scenario = 0; scenario < 2; ++scenario) {
                announce("recorded", id, scenario);
                w.setDocument(open(docx), QString());
                WriteDoc *doc = w.document();
                doc->setTrackChanges(true);
                const QByteArray before = doc->toDocx();
                QTextCursor c(doc->story());
                if (scenario == 0) {
                    c.setPosition(6);
                    c.setPosition(10, QTextCursor::KeepAnchor);
                } else {
                    c = inParagraph(*doc, "a1");
                }
                w.view()->setCursor(c);
                const bool outline = id.startsWith(QLatin1String("outline."));
                if (outline && w.outlineView() == nullptr) w.act(QStringLiteral("view.outline"))->trigger();
                if (outline) {
                    w.act(QStringLiteral("view.outline"))->trigger();
                    w.outlineView()->selectParagraphAt(inParagraph(*doc, "gamma").block().position());
                }
                QAction *a = w.act(id);
                if (!a || !a->isEnabled()) continue;
                a->trigger();
                if (outline) w.act(QStringLiteral("view.printLayout"))->trigger();
                ++ran;
                const QByteArray after = doc->toDocx();
                if (wordPartsOf(after) == wordPartsOf(before)) continue;
                if (marksInEveryPart(after) <= marksInEveryPart(before)) silent << id;
            }
        }
        closer.stop();
        QVERIFY2(silent.isEmpty(), qPrintable(silent.join(QLatin1Char(' '))));
    }

    void everyUntrackedCommandWorksAsWithTrackingOffAddsNoMarkSaysSoAndUndoesInOneStepChunk00() { walkUntracked(0); }
    void everyUntrackedCommandWorksAsWithTrackingOffAddsNoMarkSaysSoAndUndoesInOneStepChunk01() { walkUntracked(1); }
    void everyUntrackedCommandWorksAsWithTrackingOffAddsNoMarkSaysSoAndUndoesInOneStepChunk02() { walkUntracked(2); }
    void everyUntrackedCommandWorksAsWithTrackingOffAddsNoMarkSaysSoAndUndoesInOneStepChunk03() { walkUntracked(3); }
    void everyUntrackedCommandWorksAsWithTrackingOffAddsNoMarkSaysSoAndUndoesInOneStepChunk04() { walkUntracked(4); }
    void everyUntrackedCommandWorksAsWithTrackingOffAddsNoMarkSaysSoAndUndoesInOneStepChunk05() { walkUntracked(5); }
    void everyUntrackedCommandWorksAsWithTrackingOffAddsNoMarkSaysSoAndUndoesInOneStepChunk06() { walkUntracked(6); }
    void everyUntrackedCommandWorksAsWithTrackingOffAddsNoMarkSaysSoAndUndoesInOneStepChunk07() { walkUntracked(7); }
    void everyUntrackedCommandWorksAsWithTrackingOffAddsNoMarkSaysSoAndUndoesInOneStepChunk08() { walkUntracked(8); }
    void everyUntrackedCommandWorksAsWithTrackingOffAddsNoMarkSaysSoAndUndoesInOneStepChunk09() { walkUntracked(9); }
    void everyUntrackedCommandWorksAsWithTrackingOffAddsNoMarkSaysSoAndUndoesInOneStepChunk10() { walkUntracked(10); }
    void everyUntrackedCommandWorksAsWithTrackingOffAddsNoMarkSaysSoAndUndoesInOneStepChunk11() { walkUntracked(11); }
    void everyUntrackedCommandWorksAsWithTrackingOffAddsNoMarkSaysSoAndUndoesInOneStepChunk12() { walkUntracked(12); }
    void everyUntrackedCommandWorksAsWithTrackingOffAddsNoMarkSaysSoAndUndoesInOneStepChunk13() { walkUntracked(13); }

    void everyCommandSaidToBeRecordedMarksItsChangeOrChangesNothingChunk00() { walkRecorded(0); }
    void everyCommandSaidToBeRecordedMarksItsChangeOrChangesNothingChunk01() { walkRecorded(1); }
    void everyCommandSaidToBeRecordedMarksItsChangeOrChangesNothingChunk02() { walkRecorded(2); }
    void everyCommandSaidToBeRecordedMarksItsChangeOrChangesNothingChunk03() { walkRecorded(3); }
    void everyCommandSaidToBeRecordedMarksItsChangeOrChangesNothingChunk04() { walkRecorded(4); }
    void everyCommandSaidToBeRecordedMarksItsChangeOrChangesNothingChunk05() { walkRecorded(5); }
    void everyCommandSaidToBeRecordedMarksItsChangeOrChangesNothingChunk06() { walkRecorded(6); }
    void everyCommandSaidToBeRecordedMarksItsChangeOrChangesNothingChunk07() { walkRecorded(7); }

    void aRowInsertedWithTrackingOnIsAnInsertedRowThatRejectTakesOutAndAcceptKeeps()
    {
        const QByteArray file = makeDocx(twoByTwoTable());
        for (const bool below : {true, false}) {
            auto doc = open(file);
            QVERIFY(doc);
            doc->setReviewer(QStringLiteral("Zed"), QString());
            const QByteArray saved = documentXml(doc->toDocx());
            doc->setTrackChanges(true);
            QTextCursor c = inParagraph(*doc, "a1");
            insertTableRow(*doc, c, below);
            const QByteArray marked = documentXml(doc->toDocx());
            QCOMPARE(rowsOf(marked), 3);
            QCOMPARE(count(marked, "<w:trPr><w:ins "), 1);
            QVERIFY2(marked.contains("w:author=\"Zed\""), marked.constData());
            QCOMPARE(documentRevisionCount(*doc), 1);
            // Saved and read back, the row is an inserted row to review: Reject All gives the saved file back, Accept All leaves the row with no mark.
            auto again = open(doc->toDocx());
            QVERIFY(again);
            QCOMPARE(documentRevisionCount(*again), 1);
            QCOMPARE(rejectAll(*again), 1);
            QVERIFY2(documentXml(again->toDocx()) == saved, qPrintable(documentXml(again->toDocx())));
            QCOMPARE(acceptAll(*doc), 1);
            const QByteArray accepted = documentXml(doc->toDocx());
            QCOMPARE(rowsOf(accepted), 3);
            QVERIFY2(!accepted.contains("<w:ins ") && !accepted.contains("<w:del "), accepted.constData());
            // One Undo takes the whole change back (the accepting first, then the row).
            QVERIFY(doc->undo());
            QVERIFY(doc->undo());
            QVERIFY2(documentXml(doc->toDocx()) == saved, qPrintable(documentXml(doc->toDocx())));
            QVERIFY(!doc->canUndo());
        }
    }

    void aRowInsertedAboveTheFirstRowOfATableThatStartsTheBodyIsTakenOutWholeByReject()
    {
        auto doc = open(makeDocx(twoByTwo("a1", "a2", "b1", "b2") + para(run("END"))));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed"), QString());
        const QByteArray saved = documentXml(doc->toDocx());
        doc->setTrackChanges(true);
        QTextCursor c = inParagraph(*doc, "a1");
        insertTableRow(*doc, c, false);
        QCOMPARE(documentRevisionCount(*doc), 1);
        auto again = open(doc->toDocx());
        QVERIFY(again);
        QCOMPARE(rejectAll(*again), 1);
        const QByteArray got = documentXml(again->toDocx());
        QVERIFY2(!got.contains("<w:ins ") && got == saved, got.constData());
        QCOMPARE(documentRevisionCount(*again), 0);
    }

    void aRowInsertedWithTrackingOnThatThenHadTrackedTextTypedInIsTakenOutWithItsTextByReject()
    {
        auto doc = open(makeDocx(twoByTwoTable()));
        QVERIFY(doc);
        const QByteArray saved = documentXml(doc->toDocx());
        doc->setTrackChanges(true);
        QTextCursor c = inParagraph(*doc, "b1");
        insertTableRow(*doc, c, true);
        // The caret goes to the new row's first cell, and words are typed there (as an insertion of their own).
        QTextCursor in(doc->story());
        for (QTextBlock b = doc->story()->begin(); b.isValid(); b = b.next())
            if (b.text().isEmpty() && cellKeyOf(b) && b.previous().text() == QLatin1String("b2")) in.setPosition(b.position());
        insertText(*doc, in, QStringLiteral("typed"));
        QVERIFY(documentXml(doc->toDocx()).contains("typed"));
        QCOMPARE(documentRevisionCount(*doc), 1);   // (the row, and what is typed in it, is one change)
        QCOMPARE(rejectAll(*doc), 1);
        QVERIFY2(documentXml(doc->toDocx()) == saved, qPrintable(documentXml(doc->toDocx())));
    }

    void rowsDeletedWithTrackingOnStayAsDeletedRowsWithTheirWordsMarkedAndRejectGivesThemBack()
    {
        const QByteArray file = makeDocx(twoByTwoTable());
        auto doc = open(file);
        QVERIFY(doc);
        const QByteArray saved = documentXml(doc->toDocx());
        doc->setTrackChanges(true);
        QTextCursor c = inParagraph(*doc, "b1");
        deleteTableRows(*doc, c);
        const QByteArray marked = documentXml(doc->toDocx());
        QCOMPARE(rowsOf(marked), 2);   // (the row stays, marked)
        QCOMPARE(count(marked, "<w:trPr><w:del "), 1);
        QVERIFY2(marked.contains("b1") && marked.contains("b2") && count(marked, "<w:delText") == 2, marked.constData());
        QCOMPARE(documentRevisionCount(*doc), 1);   // (the row, with its words and paragraph marks, is one change)
        QVERIFY(doc->canUndo());
        // Saved and read back; Reject All gives the saved file back, Accept All takes the row out.
        auto again = open(doc->toDocx());
        QVERIFY(again);
        QCOMPARE(documentRevisionCount(*again), 1);
        QCOMPARE(rejectAll(*again), 1);
        QVERIFY2(documentXml(again->toDocx()) == saved, qPrintable(documentXml(again->toDocx())));
        QCOMPARE(acceptAll(*doc), 1);
        const QByteArray accepted = documentXml(doc->toDocx());
        QCOMPARE(rowsOf(accepted), 1);
        QVERIFY2(!accepted.contains("b1") && !accepted.contains("<w:del "), accepted.constData());
        // Undo: the accepting, then the deleting, in one step each.
        QVERIFY(doc->undo());
        QVERIFY(doc->undo());
        QVERIFY2(documentXml(doc->toDocx()) == saved, qPrintable(documentXml(doc->toDocx())));
        QVERIFY(!doc->canUndo());
    }

    void aRowTheSamePersonInsertedWithTrackingOnIsTakenOutForGoodWhenTheyDeleteIt()
    {
        auto doc = open(makeDocx(twoByTwoTable()));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed"), QString());
        const QByteArray saved = documentXml(doc->toDocx());
        doc->setTrackChanges(true);
        QTextCursor c = inParagraph(*doc, "a1");
        insertTableRow(*doc, c, true);
        QCOMPARE(rowsOf(documentXml(doc->toDocx())), 3);
        QCOMPARE(count(documentXml(doc->toDocx()), "<w:trPr><w:ins "), 1);
        QTextCursor fresh = inParagraph(*doc, "a1");
        for (QTextBlock b = doc->story()->begin(); b.isValid(); b = b.next())
            if (b.text().isEmpty() && cellKeyOf(b) && b.previous().text() == QLatin1String("a2")) fresh.setPosition(b.position());
        deleteTableRows(*doc, fresh);
        QVERIFY2(documentXml(doc->toDocx()) == saved, qPrintable(documentXml(doc->toDocx())));
        QCOMPARE(documentRevisionCount(*doc), 0);
    }

    void aTableDeletedWithTrackingOnIsEveryRowDeletedAndRejectGivesItBack()
    {
        auto doc = open(makeDocx(twoByTwoTable()));
        QVERIFY(doc);
        const QByteArray saved = documentXml(doc->toDocx());
        doc->setTrackChanges(true);
        QTextCursor c = inParagraph(*doc, "a2");
        deleteTable(*doc, c);
        const QByteArray marked = documentXml(doc->toDocx());
        QCOMPARE(rowsOf(marked), 2);
        QCOMPARE(count(marked, "<w:trPr><w:del "), 2);
        QCOMPARE(count(marked, "<w:delText"), 4);
        QCOMPARE(rejectAll(*doc), 2);
        QVERIFY2(documentXml(doc->toDocx()) == saved, qPrintable(documentXml(doc->toDocx())));
    }

    void tableCommandsThatDoNotRecordTheirChangeWorkWithTrackingOnAndSaySo()
    {
        const QByteArray file = makeDocx(twoByTwoTable());
        using Command = std::function<void(WriteDoc &, QTextCursor &)>;
        const QVector<std::pair<const char *, Command>> commands = {
            {"delete cells up", [](WriteDoc &d, QTextCursor &c) { deleteTableCellsShiftUp(d, c); }},
            {"split table", [](WriteDoc &d, QTextCursor &c) { splitTable(d, c); }},
            {"table to text", [](WriteDoc &d, QTextCursor &c) { convertTableToText(d, c, TextSeparator::Tabs, QChar()); }},
            {"split cells", [](WriteDoc &d, QTextCursor &c) { splitCells(d, c, 2, 1); }},   // (into more columns than the cell has)
        };
        for (const auto &command : commands) {
            QByteArray result[2];
            for (const bool tracking : {true, false}) {
                auto doc = open(file);
                QVERIFY(doc);
                const QByteArray saved = documentXml(doc->toDocx());
                doc->setTrackChanges(tracking);
                QTextCursor c = inParagraph(*doc, "b1");
                QSignalSpy said(doc.get(), &WriteDoc::untrackedChange);
                command.second(*doc, c);
                result[tracking ? 0 : 1] = documentXml(doc->toDocx());
                QVERIFY2(result[tracking ? 0 : 1] != saved, command.first);
                QVERIFY2(marksIn(result[tracking ? 0 : 1]) == marksIn(saved), command.first);
                QVERIFY2(said.count() == (tracking ? 1 : 0), command.first);
                QVERIFY2(doc->trackNotice == (tracking ? untrackedNoticeText() : QString()), command.first);
                QVERIFY2(doc->canUndo() && doc->undo(), command.first);
                QVERIFY2(documentXml(doc->toDocx()) == saved && !doc->canUndo(), command.first);
            }
            QVERIFY2(result[0] == result[1], command.first);
        }
    }

    // Split Cells into more columns than the cell takes, of the window, with Track Changes on: it is made as it is with Track Changes off (no mark, the same file), and the status bar says it was not
    // recorded. (Cells joined and cells split within their columns or rows are recorded: see cellsJoinedDownWithTrackingOnAreRecordedAndRejectGivesTheTableBack.)
    void columnDeleteMergeAndSplitOfTheWindowWorkWithTrackingOnAndSaySo()
    {
        struct Case {
            const char *name;
            const char *id;
            const char *from;   // the paragraph the selection starts in
            const char *to;     // the paragraph it ends in ("" for none)
            const char *work;   // what the saved file has more of after it (fewer for a cell, which is taken away)
        };
        const Case cases[] = {{"split", "table.split", "b1", "", "<w:gridSpan"}};
        for (const Case &k : cases) {
            QByteArray result[2];
            for (const bool tracking : {true, false}) {
                WriteWindow w;
                w.setNotifier([](const QString &, const QString &) {});
                w.show();
                w.setDocument(open(makeDocx(twoByTwoTable())), QString());
                WriteDoc *doc = w.document();
                doc->setTrackChanges(tracking);
                const QByteArray saved = documentXml(doc->toDocx());
                QTextCursor c = inParagraph(*doc, k.from);
                if (*k.to) c.setPosition(inParagraph(*doc, k.to).block().position() + 1, QTextCursor::KeepAnchor);
                w.view()->setCursor(c);
                w.refreshNow();
                QVERIFY2(w.act(QString::fromLatin1(k.id))->isEnabled(), k.name);
                w.statusBar()->clearMessage();
                if (QString::fromLatin1(k.id) == QLatin1String("table.split"))
                    withDialog([&] { w.act(QString::fromLatin1(k.id))->trigger(); }, QStringLiteral("splitCellsDialog"), [](QDialog *d) {
                        d->findChild<QSpinBox *>(QStringLiteral("columns"))->setValue(2);
                        d->findChild<QSpinBox *>(QStringLiteral("rows"))->setValue(1);
                    });
                else
                    w.act(QString::fromLatin1(k.id))->trigger();
                result[tracking ? 0 : 1] = documentXml(doc->toDocx());
                QVERIFY2(result[tracking ? 0 : 1] != saved, k.name);
                QVERIFY2(marksIn(result[tracking ? 0 : 1]) == marksIn(saved), k.name);
                QVERIFY2(QByteArray(k.work) == "<w:tc>" ? count(result[tracking ? 0 : 1], k.work) < count(saved, k.work) : count(result[tracking ? 0 : 1], k.work) > count(saved, k.work), k.name);
                QVERIFY2((w.statusBar()->currentMessage() == untrackedNoticeText()) == tracking, k.name);
                QVERIFY2(doc->undo() && documentXml(doc->toDocx()) == saved, k.name);
            }
            QVERIFY2(result[0] == result[1], k.name);
        }
    }

    // ---- cells joined and split by a person with Track Changes on

    static int mergedCells(WriteDoc &doc)
    {
        int n = 0;
        for (const Revision &r : revisionsIn(doc.story())) n += r.kind == Revision::CellMerged;
        return n;
    }
    // Runs a command that joins or splits cells (`id`, the split of `splitColumns` by `splitRows` when it is the split) on the cells from `from` to `to` ("" for the one cell) with Track Changes on, and
    // checks: it is recorded (the notice that says it was not is not shown), the file saved has `marks` of `mark` and the table as the rows `now` say, one Undo takes it back, and the saved file read
    // again gives the bytes back on Reject All and, on Accept All, no mark and the rows `after`.
    void joinChecks(const QByteArray &body, const char *from, const char *to, const char *id, int splitColumns, int splitRows, const char *mark, int marks, const QVector<QStringList> &now, const QVector<QStringList> &after, bool wider = false)
    {
        WriteWindow w;
        setUpColumnWindow(w, body, false);
        WriteDoc *doc = w.document();
        const QByteArray before = documentXml(doc->toDocx());
        doc->setTrackChanges(true);
        QTextCursor c = inParagraph(*doc, from);
        if (*to) c.setPosition(inParagraph(*doc, to).block().position() + 1, QTextCursor::KeepAnchor);
        w.view()->setCursor(c);
        w.refreshNow();
        QVERIFY(w.act(QString::fromLatin1(id))->isEnabled());
        w.statusBar()->clearMessage();
        if (splitColumns > 0)
            withDialog([&] { w.act(QString::fromLatin1(id))->trigger(); }, QStringLiteral("splitCellsDialog"), [&](QDialog *d) {
                d->findChild<QSpinBox *>(QStringLiteral("columns"))->setValue(splitColumns);
                d->findChild<QSpinBox *>(QStringLiteral("rows"))->setValue(splitRows);
            });
        else
            w.act(QString::fromLatin1(id))->trigger();
        QVERIFY2(doc->tableNotice.isEmpty(), qPrintable(doc->tableNotice));
        QVERIFY2(w.statusBar()->currentMessage() != untrackedNoticeText(), "it was recorded");
        const QByteArray saved = savedByWindow(w);
        const QByteArray xml = documentXml(saved);
        QCOMPARE(count(xml, mark), marks);
        QCOMPARE(mergedCells(*doc), xml.contains("<w:cellMerge ") ? count(xml, "<w:cellMerge ") : 0);
        const SavedTable table = savedTables(xml)[0];
        // (Cells joined across wait with the cells that go still in their rows: each row is wider than the grid by those cells.)
        QVERIFY2(wider ? !table.valid() : table.valid(), xml.constData());
        QCOMPARE(table.rows, now);
        QVERIFY(doc->undo());
        QVERIFY2(documentXml(doc->toDocx()) == before && !doc->canUndo(), documentXml(doc->toDocx()).constData());
        {
            WriteWindow again;
            again.setNotifier([](const QString &, const QString &) {});
            again.show();
            again.setDocument(open(saved), QString());
            QCOMPARE(documentRevisionCount(*again.document()) > 0, true);   // (the marks are in the saved file)
            again.act(QStringLiteral("review.rejectAll"))->trigger();
            const QByteArray rejected = documentXml(savedByWindow(again));
            QVERIFY2(rejected == before, qPrintable(QString::fromUtf8(rejected) + "\n\n" + QString::fromUtf8(before)));
        }
        {
            WriteWindow again;
            again.setNotifier([](const QString &, const QString &) {});
            again.show();
            again.setDocument(open(saved), QString());
            again.act(QStringLiteral("review.acceptAll"))->trigger();
            const QByteArray accepted = documentXml(savedByWindow(again));
            QVERIFY2(!accepted.contains("Change") && !accepted.contains("<w:cell") && !accepted.contains("<w:ins ") && !accepted.contains("<w:del "), accepted.constData());
            const SavedTable settled = savedTables(accepted)[0];
            QVERIFY2(wider || settled.valid(), accepted.constData());
            QCOMPARE(settled.rows, after);
        }
    }

    void cellsJoinedDownWithTrackingOnAreRecordedAndRejectGivesTheTableBack()
    {
        // The two cells of the second column: the second one's words go into the first as an insertion, and stay where they were as a deletion.
        joinChecks(plainColumns(), "b1", "b2", "table.merge", 0, 0, "<w:cellMerge ", 2, {{"a1", "b1b2", "c1"}, {"a2", "b2", "c2"}}, {{"a1", "b1b2", "c1"}, {"a2", "", "c2"}});
    }

    void aCellJoinedDownSplitWithTrackingOnIsRecordedAndRejectJoinsItAgain()
    {
        joinChecks(downColumns(), "a1", "", "table.split", 1, 2, "<w:cellMerge ", 2, {{"a1", "b1", "c1"}, {"", "b2", "c2"}}, {{"a1", "b1", "c1"}, {"", "b2", "c2"}});
    }

    void cellsJoinedAcrossWithTrackingOnAreRecordedAndRejectGivesTheTableBack()
    {
        // The second and third cells of a row: the second is as wide as both (a record of its old width and span), the third stays in the row as a deleted cell, and its words go into the second.
        joinChecks(plainColumns(), "b1", "c1", "table.merge", 0, 0, "<w:cellDel ", 1, {{"a1", "b1c1", "c1"}, {"a2", "b2", "c2"}}, {{"a1", "b1c1"}, {"a2", "b2", "c2"}}, true);
        // Two rows of two cells: each row's first cell goes across and down, each second cell is a deleted cell.
        joinChecks(plainColumns(), "b1", "c2", "table.merge", 0, 0, "<w:cellDel ", 2, {{"a1", "b1c1b2c2", "c1"}, {"a2", "b2", "c2"}}, {{"a1", "b1c1b2c2"}, {"a2", ""}}, true);
    }

    void aCellSplitWithinItsColumnsWithTrackingOnIsRecordedAndRejectJoinsItAgain()
    {
        // The cell across two columns split in two: the first keeps one column (a record of its old span), the other is a new cell.
        joinChecks(acrossColumns(), "b1", "", "table.split", 2, 1, "<w:cellIns ", 1, {{"a1", "b1", ""}, {"a2", "b2", "c2"}}, {{"a1", "b1", ""}, {"a2", "b2", "c2"}});
    }

    // Cells that a person joined with Track Changes on have no place in an .odt: the person is told with the other tracked changes, and the table is saved as it is once the join is made (the joined
    // cell across its columns, and no cell that the join took out).
    void aTrackedJoinSavedAsAnOdtIsNamedAndSavedAsJoined()
    {
        struct Case {
            const char *from, *to;
            int columns, cells, covered, rows;   // what the saved table has: grid columns, cells, covered cells, and rows
        };
        for (const Case k : {Case{"b1", "c1", 3, 5, 1, 2}, Case{"b1", "b2", 3, 5, 1, 2}}) {
            QTemporaryDir dir;
            WriteWindow w;
            setUpColumnWindow(w, plainColumns(), false);
            WriteDoc *doc = w.document();
            doc->setTrackChanges(true);
            QTextCursor c = inParagraph(*doc, k.from);
            c.setPosition(inParagraph(*doc, k.to).block().position() + 1, QTextCursor::KeepAnchor);
            w.view()->setCursor(c);
            w.refreshNow();
            w.act(QStringLiteral("table.merge"))->trigger();
            QVERIFY2(count(documentXml(doc->toDocx()), "<w:cellDel ") + count(documentXml(doc->toDocx()), "<w:cellMerge ") > 0, k.from);
            QStringList asked;
            w.setFormatAsker([&](const QStringList &lost) {
                asked = lost;
                return WriteWindow::FormatChoice::Keep;
            });
            const QString path = dir.filePath(QStringLiteral("joined.odt"));
            QVERIFY(w.saveTo(path, true));
            QVERIFY2(asked.filter(QStringLiteral("joined and split cells")).size() == 1, qPrintable(asked.join(QLatin1Char('|'))));
            QFile f(path);
            QVERIFY(f.open(QIODevice::ReadOnly));
            QMap<QString, QByteArray> parts;
            QVERIFY(jp::readZip(f.readAll(), parts));
            const QByteArray content = parts.value(QStringLiteral("content.xml"));
            QCOMPARE(count(content, "<table:table-column "), k.columns);
            QCOMPARE(count(content, "<table:table-cell"), k.cells);
            QCOMPARE(count(content, "<table:covered-table-cell"), k.covered);
            QCOMPARE(count(content, "<table:table-row"), k.rows);
        }
    }

    // The cells of the rows of the table in an .odt's content ("~" for a covered cell), and its columns.
    static QVector<QStringList> odtRows(const QByteArray &content, int *columns)
    {
        QVector<QStringList> rows;
        *columns = 0;
        QXmlStreamReader r(content);
        QString text;
        bool inCell = false;
        while (!r.atEnd()) {
            r.readNext();
            const QString n = r.name().toString();
            if (r.isStartElement()) {
                if (n == QLatin1String("table-column")) *columns += std::max(1, r.attributes().value(QStringLiteral("table:number-columns-repeated")).toInt());
                else if (n == QLatin1String("table-row")) rows.push_back({});
                else if (n == QLatin1String("covered-table-cell")) rows.last().push_back(QStringLiteral("~"));
                else if (n == QLatin1String("table-cell")) {
                    inCell = true;
                    text.clear();
                }
            } else if (inCell && r.isCharacters()) {
                text += r.text();
            } else if (r.isEndElement() && n == QLatin1String("table-cell")) {
                rows.last().push_back(text);
                inCell = false;
            }
        }
        return rows;
    }
    static QByteArray cellXml(const char *words, const QByteArray &props = QByteArray())
    {
        return "<w:tc><w:tcPr><w:tcW w:w=\"1000\" w:type=\"dxa\"/>" + props + "</w:tcPr>" + para(run(words)) + "</w:tc>";
    }
    static QByteArray odtOfWindow(WriteWindow &w, const QTemporaryDir &dir)
    {
        w.setFormatAsker([](const QStringList &) { return WriteWindow::FormatChoice::Keep; });
        const QString path = dir.filePath(QStringLiteral("saved.odt"));
        if (!w.saveTo(path, true)) return {};
        QFile f(path);
        QMap<QString, QByteArray> parts;
        if (!f.open(QIODevice::ReadOnly) || !jp::readZip(f.readAll(), parts)) return {};
        return parts.value(QStringLiteral("content.xml"));
    }

    // A tracked join of the first two cells of a row, and of two cells in the middle of a row, saved as an .odt: the table keeps its columns, and every cell's words are in the column they are in.
    void aTrackedJoinAnywhereInARowSavedAsAnOdtKeepsColumnsAndWords()
    {
        struct Case {
            const char *from, *to;
            QStringList row;
        };
        const QByteArray grid = "<w:tblGrid><w:gridCol w:w=\"1000\"/><w:gridCol w:w=\"1000\"/><w:gridCol w:w=\"1000\"/><w:gridCol w:w=\"1000\"/></w:tblGrid>";
        const QByteArray body = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr>" + grid + "<w:tr>" + cellXml("p1") + cellXml("p2") + cellXml("p3") + cellXml("p4") + "</w:tr></w:tbl>" + para(run("after"));
        for (const Case &k : {Case{"p1", "p2", {"p1p2", "~", "p3", "p4"}}, Case{"p2", "p3", {"p1", "p2p3", "~", "p4"}}}) {
            QTemporaryDir dir;
            WriteWindow w;
            setUpColumnWindow(w, body, false);
            WriteDoc *doc = w.document();
            doc->setTrackChanges(true);
            QTextCursor c = inParagraph(*doc, k.from);
            c.setPosition(inParagraph(*doc, k.to).block().position() + 1, QTextCursor::KeepAnchor);
            w.view()->setCursor(c);
            w.refreshNow();
            w.act(QStringLiteral("table.merge"))->trigger();
            QVERIFY2(count(documentXml(doc->toDocx()), "<w:cellDel ") == 1, k.from);
            const QByteArray content = odtOfWindow(w, dir);
            QVERIFY(!content.isEmpty());
            int columns = 0;
            const QVector<QStringList> rows = odtRows(content, &columns);
            QCOMPARE(columns, 4);
            QCOMPARE(rows.size(), 1);
            QVERIFY2(rows[0] == k.row, content.constData());
        }
    }

    // A file whose row is wider than its grid, with words that are not deleted in the extra cell (marked as taken out), loses none of them in an .odt.
    void aCellMarkedDeletedThatStillHoldsWordsIsKeptInAnOdt()
    {
        const QByteArray body = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"1000\"/><w:gridCol w:w=\"1000\"/></w:tblGrid><w:tr>" + cellXml("p1") + cellXml("p2") +
                                cellXml("p3", "<w:cellDel w:id=\"1\" w:author=\"A\" w:date=\"2026-01-01T00:00:00Z\"/>") + "</w:tr></w:tbl>" + para(run("after"));
        QTemporaryDir dir;
        WriteWindow w;
        setUpColumnWindow(w, body, false);
        const QByteArray content = odtOfWindow(w, dir);
        QVERIFY(!content.isEmpty());
        int columns = 0;
        const QVector<QStringList> rows = odtRows(content, &columns);
        QCOMPARE(columns, 3);
        QCOMPARE(rows.size(), 1);
        QCOMPARE(rows[0], (QStringList{"p1", "p2", "p3"}));
    }

    // A join of cells that can't be recorded (a cell that holds a record of its own) is made as with Track Changes off: no record, and the notice is shown.
    void aJoinOverACellWithARecordIsMadeWithoutARecordAndSaysSo()
    {
        const QByteArray withRecord = tableOf({{{}, {cellOf({}, para(run("a1"))), cellOf(revTag("cellIns", 5), para(inserted(91, "b1")))}}, {{}, {cellOf({}, para(run("a2"))), cellOf({}, para(run("b2")))}}}, 2);
        {
            WriteWindow w;
            setUpColumnWindow(w, withRecord);
            WriteDoc *doc = w.document();
            QTextCursor c = inParagraph(*doc, "b1");
            c.setPosition(inParagraph(*doc, "b2").block().position() + 1, QTextCursor::KeepAnchor);
            w.view()->setCursor(c);
            w.refreshNow();
            QVERIFY(w.act(QStringLiteral("table.merge"))->isEnabled());
            w.statusBar()->clearMessage();
            w.act(QStringLiteral("table.merge"))->trigger();
            const QByteArray xml = documentXml(doc->toDocx());
            QVERIFY2(w.statusBar()->currentMessage() == untrackedNoticeText(), "the person is told it was not recorded");
            QCOMPARE(count(xml, "<w:cellMerge "), 0);
            QVERIFY2(xml.contains("<w:vMerge"), xml.constData());   // (the cells are joined)
        }
    }

    // The same for cells that were joined already.
    void aJoinOverCellsJoinedAlreadyIsMadeWithoutARecordAndSaysSo()
    {
        {
            WriteWindow w;
            setUpColumnWindow(w, plainColumns());
            WriteDoc *doc = w.document();
            QTextCursor c = inParagraph(*doc, "b1");
            c.setPosition(inParagraph(*doc, "b2").block().position() + 1, QTextCursor::KeepAnchor);
            w.view()->setCursor(c);
            w.refreshNow();
            w.act(QStringLiteral("table.merge"))->trigger();   // (recorded)
            QCOMPARE(mergedCells(*doc), 2);
            c = inParagraph(*doc, "a1");
            c.setPosition(inParagraph(*doc, "b1").block().position() + 1, QTextCursor::KeepAnchor);
            w.view()->setCursor(c);
            w.refreshNow();
            QVERIFY(w.act(QStringLiteral("table.merge"))->isEnabled());
            w.statusBar()->clearMessage();
            w.act(QStringLiteral("table.merge"))->trigger();
            QVERIFY2(w.statusBar()->currentMessage() == untrackedNoticeText(), "the person is told it was not recorded");
            const QByteArray xml = documentXml(doc->toDocx());
            QVERIFY2(xml.contains("<w:gridSpan w:val=\"2\"/>"), xml.constData());   // (the cells are joined across, with no record of it)
            QCOMPARE(count(xml, "<w:cellDel "), 0);
        }
    }

    // With Track Changes off, Delete Cells on a table whose rows are wider than its grid keeps the widest row's columns (the grid is not made narrower).
    void deletingCellsOfRowsWiderThanTheGridWithTrackingOffKeepsTheWidestRow()
    {
        const QByteArray body = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"1000\"/><w:gridCol w:w=\"1000\"/></w:tblGrid>"
                                "<w:tr>" + cellXml("p1") + cellXml("p2") + cellXml("p3") + "</w:tr><w:tr>" + cellXml("q1") + cellXml("q2") + "</w:tr></w:tbl>" + para(run("after"));
        WriteWindow w;
        setUpColumnWindow(w, body, false);
        WriteDoc *doc = w.document();
        QTextCursor c = inParagraph(*doc, "p3");
        w.view()->setCursor(c);
        w.refreshNow();
        QVERIFY(w.act(QStringLiteral("table.deleteCells"))->isEnabled());
        w.act(QStringLiteral("table.deleteCells"))->trigger();
        const QByteArray xml = documentXml(doc->toDocx());
        QVERIFY2(!xml.contains("p3") && xml.contains("q2"), xml.constData());
        QCOMPARE(count(xml, "<w:gridCol "), 3);   // (as before: the columns the widest row had, though no row has them now)
    }

    // Accept All over a run of taken-out cells in rows wider than the grid is done within a bound. (This is only a bound: the old row scan is far cheaper than the rest of Accept All, which
    // takes about 40 s for 1,000 rows, so this test does not fail with it.)
    void acceptingAVeryLongRunOfTakenOutCellsIsFast()
    {
        const int rows = 200;
        QByteArray body = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"1000\"/></w:tblGrid>";
        for (int i = 0; i < rows; ++i) body += "<w:tr>" + cellXml("k") + "<w:tc><w:tcPr><w:tcW w:w=\"1000\" w:type=\"dxa\"/>" + revTag("cellDel", i + 10) + "</w:tcPr>" + para(deleted(rows + i + 10, "x")) + "</w:tc></w:tr>";
        body += "</w:tbl>" + para(run("after"));
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        QElapsedTimer t;
        t.start();
        const int n = acceptAll(*doc);
        QVERIFY(n > 0);
        QVERIFY2(t.elapsed() < 20000 * std::max(1, qEnvironmentVariableIntValue("JP_TEST_TIME_SCALE")), "accepting takes too long");
        QVERIFY(!documentXml(doc->toDocx()).contains("cellDel"));
    }

    // A join that would put a record on more than 5,000 rows is not made: the person is told, and the document is as it was.
    void cellsJoinedDownOverTooManyRowsAreNotJoinedWithTrackingOn()
    {
        QByteArray rows;
        for (int i = 0; i < 5001; ++i) rows += "<w:tr><w:tc><w:tcPr><w:tcW w:w=\"1000\" w:type=\"dxa\"/></w:tcPr>" + para(run(i == 0 ? "first" : i == 5000 ? "last" : "x")) + "</w:tc></w:tr>";
        const QByteArray body = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"1000\"/></w:tblGrid>" + rows + "</w:tbl>" + para(run("after"));
        WriteWindow w;
        setUpColumnWindow(w, body, false);
        WriteDoc *doc = w.document();
        const QByteArray before = documentXml(doc->toDocx());
        doc->setTrackChanges(true);
        QTextCursor c = inParagraph(*doc, "first");
        c.setPosition(inParagraph(*doc, "last").block().position() + 1, QTextCursor::KeepAnchor);
        w.view()->setCursor(c);
        w.refreshNow();
        w.act(QStringLiteral("table.merge"))->trigger();
        QVERIFY2(doc->tableNotice.contains(QStringLiteral("5,000 rows")), qPrintable(doc->tableNotice));
        QVERIFY(documentXml(doc->toDocx()) == before && !doc->canUndo());
    }

    // A file may say any shape of join: a cell across five columns of a grid that has two. Joining such cells down, with Track Changes on, stays inside the table the file has, and records the join.
    void cellsOfAnOddFileAreJoinedWithinTheTable()
    {
        const QByteArray odd = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"1000\"/><w:gridCol w:w=\"1000\"/></w:tblGrid>"
                               "<w:tr><w:tc><w:tcPr><w:tcW w:w=\"1000\" w:type=\"dxa\"/></w:tcPr>" + para(run("p1")) + "</w:tc><w:tc><w:tcPr><w:tcW w:w=\"5000\" w:type=\"dxa\"/><w:gridSpan w:val=\"5\"/></w:tcPr>" + para(run("p2")) + "</w:tc></w:tr>"
                               "<w:tr><w:tc><w:tcPr><w:tcW w:w=\"1000\" w:type=\"dxa\"/></w:tcPr>" + para(run("q1")) + "</w:tc><w:tc><w:tcPr><w:tcW w:w=\"5000\" w:type=\"dxa\"/><w:gridSpan w:val=\"5\"/></w:tcPr>" + para(run("q2")) + "</w:tc></w:tr></w:tbl>" + para(run("after"));
        joinChecks(odd, "p2", "q2", "table.merge", 0, 0, "<w:cellMerge ", 2, {{"p1", "p2q2"}, {"q1", "q2"}}, {{"p1", "p2q2"}, {"q1", ""}}, true);
    }

    // ---- a change of a table's look, made with Track Changes on

    static QByteArray lookMargins() { return "<w:tblCellMar><w:top w:w=\"0\" w:type=\"dxa\"/><w:bottom w:w=\"0\" w:type=\"dxa\"/></w:tblCellMar>"; }
    static QByteArray lookWidth() { return "<w:tcW w:w=\"4680\" w:type=\"dxa\"/>"; }
    static QByteArray lookShd() { return "<w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"auto\"/>"; }
    static QByteArray lookTblPr() { return "<w:tblW w:w=\"0\" w:type=\"auto\"/><w:tblLayout w:type=\"fixed\"/>"; }
    // The table that has a change recorded the way the reference program's samples (a column inserted, a table style, shading, a row's height) have it: the properties of the table, its grid, each
    // row, and each cell, each with a record of the old ones, ids running on in that order (shown here as 0, 1, 2, ...; `lookShape` numbers a saved table's the same way).
    static QByteArray lookTable(const QByteArray &tblNow, const QByteArray &tblWas, int columns, const QVector<LookRow> &rows)
    {
        int id = 0;
        auto rec = [&](const char *name) { return "<w:" + QByteArray(name) + " w:id=\"" + QByteArray::number(id++) + "\" w:author=\"Ann\">"; };
        QByteArray grid;
        for (int i = 0; i < columns; ++i) grid += "<w:gridCol w:w=\"4680\"/>";
        QByteArray out = "<w:tbl><w:tblPr>" + tblNow;
        out += rec("tblPrChange");   // (a statement each: the ids come in this order)
        out += "<w:tblPr>" + tblWas + "</w:tblPr></w:tblPrChange></w:tblPr><w:tblGrid>" + grid;
        out += "<w:tblGridChange w:id=\"" + QByteArray::number(id++) + "\">";   // (the samples' record of a grid has an id and no author or date)
        out += "<w:tblGrid>" + grid + "</w:tblGrid></w:tblGridChange></w:tblGrid>";
        for (const LookRow &r : rows) {
            out += "<w:tr><w:tblPrEx>" + lookMargins();
            if (r.record) out += rec("tblPrExChange") + "<w:tblPrEx>" + lookMargins() + "</w:tblPrEx></w:tblPrExChange>";
            out += "</w:tblPrEx>";
            if (!r.props.isEmpty()) {
                out += "<w:trPr>" + r.props;
                if (!r.rowWas.isEmpty() || r.noneWas) out += rec("trPrChange") + "<w:trPr>" + r.rowWas + "</w:trPr></w:trPrChange>";
                out += "</w:trPr>";
            }
            for (const LookCell &c : r.cells) {
                out += "<w:tc><w:tcPr>" + lookWidth() + c.now;
                if (!c.was.isEmpty()) out += rec("tcPrChange") + "<w:tcPr>" + c.was + "</w:tcPr></w:tcPrChange>";
                out += "</w:tcPr><w:p/></w:tc>";
            }
            out += "</w:tr>";
        }
        return out + "</w:tbl>";
    }
    // The table with no record: what is left once the change is accepted or rejected.
    static QByteArray lookPlain(const QByteArray &tblPr, int columns, const QVector<LookRow> &rows)
    {
        QByteArray grid;
        for (int i = 0; i < columns; ++i) grid += "<w:gridCol w:w=\"4680\"/>";
        QByteArray out = "<w:tbl><w:tblPr>" + tblPr + "</w:tblPr><w:tblGrid>" + grid + "</w:tblGrid>";
        for (const LookRow &r : rows) {
            out += "<w:tr><w:tblPrEx>" + lookMargins() + "</w:tblPrEx>";
            if (!r.props.isEmpty()) out += "<w:trPr>" + r.props + "</w:trPr>";
            for (const LookCell &c : r.cells) out += "<w:tc><w:tcPr>" + lookWidth() + c.now + "</w:tcPr><w:p/></w:tc>";
            out += "</w:tr>";
        }
        return out + "</w:tbl>";
    }
    // The first table of a saved document, with no dates, each id numbered by where it comes (so that "one counter through the file" is what is compared), and each paragraph shortened.
    static QByteArray lookShape(const QByteArray &saved)
    {
        QString x = QString::fromUtf8(saved.mid(saved.indexOf("<w:tbl>")));
        x.truncate(x.indexOf(QStringLiteral("</w:tbl>")) + 8);
        x.remove(QRegularExpression(QStringLiteral(" w:date=\"[^\"]*\"")));
        x.replace(QRegularExpression(QStringLiteral("<w:p>.*?</w:p>")), QStringLiteral("<w:p/>"));
        QHash<QString, int> numbers;
        QString out;
        static const QRegularExpression id(QStringLiteral("w:id=\"(\\d+)\""));
        qsizetype last = 0;
        for (QRegularExpressionMatchIterator it = id.globalMatch(x); it.hasNext();) {
            const QRegularExpressionMatch m = it.next();
            out += x.mid(last, m.capturedStart() - last);
            const QString v = m.captured(1);
            if (!numbers.contains(v)) numbers.insert(v, int(numbers.size()));
            out += QStringLiteral("w:id=\"") + QString::number(numbers.value(v)) + QLatin1Char('"');
            last = m.capturedEnd();
        }
        return (out + x.mid(last)).toUtf8();
    }
    // The table the samples start from: two rows of two cells, with the exceptions each row says.
    static QByteArray lookBase()
    {
        auto row = [](const char *a, const char *b) {
            return "<w:tr><w:tblPrEx>" + lookMargins() + "</w:tblPrEx><w:tc><w:tcPr>" + lookWidth() + lookShd() + "</w:tcPr>" + para(run(a)) + "</w:tc><w:tc><w:tcPr>" + lookWidth() + lookShd() + "</w:tcPr>" + para(run(b)) +
                   "</w:tc></w:tr>";
        };
        return "<w:tbl><w:tblPr>" + lookTblPr() + "</w:tblPr><w:tblGrid><w:gridCol w:w=\"4680\"/><w:gridCol w:w=\"4680\"/></w:tblGrid>" + row("R1C1", "R1C2") + row("R2C1", "R2C2") + "</w:tbl>" + para(run("after"));
    }

    static QVector<LookCase> lookCases()
    {
        const QByteArray plain = lookWidth() + lookShd();
        const LookCell bare{lookShd(), QByteArray()};
        QVector<LookCase> cases;
        // (A column put in is not one of these: it is a cell put in, in every row, besides the look; see the tests of a column put in, below.)
        // A table style.
        cases.push_back({"table style", [](WriteWindow &w) { w.act(QStringLiteral("table.style.clear"))->trigger(); },
                         lookTable("<w:tblStyle w:val=\"TableNormal\"/>" + lookTblPr(), lookTblPr(), 2, {{{}, false, {}, {bare, bare}}, {{}, false, {}, {bare, bare}}}),
                         lookPlain("<w:tblStyle w:val=\"TableNormal\"/>" + lookTblPr(), 2, {{{}, true, {}, {bare, bare}}, {{}, true, {}, {bare, bare}}}),
                         lookPlain(lookTblPr(), 2, {{{}, true, {}, {bare, bare}}, {{}, true, {}, {bare, bare}}})});
        // A cell's shading: the rows of the cell record (its neighbor's record says nothing changed), the other rows do not.
        const LookCell red{"<w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"FF0000\"/>", plain};
        cases.push_back({"cell shaded", [](WriteWindow &w) { QTextCursor c = inParagraph(*w.document(), "R1C1"); setShading(*w.document(), c, QColor(255, 0, 0)); },
                         lookTable(lookTblPr(), lookTblPr(), 2, {{{}, false, {}, {red, bare}}, {{}, false, {}, {bare, bare}}}),
                         lookPlain(lookTblPr(), 2, {{{}, true, {}, {{red.now, {}}, bare}}, {{}, true, {}, {bare, bare}}}), lookPlain(lookTblPr(), 2, {{{}, true, {}, {bare, bare}}, {{}, true, {}, {bare, bare}}})});
        // A row's height: no record of the row's own properties (it had none), the same records as the others.
        cases.push_back({"row height", [](WriteWindow &w) { QTextCursor c = inParagraph(*w.document(), "R1C1"); setRowHeight(*w.document(), c, 60, false); },
                         lookTable(lookTblPr(), lookTblPr(), 2, {{"<w:trHeight w:val=\"1200\" w:hRule=\"atLeast\"/>", true, {}, {bare, bare}, true}, {{}, false, {}, {bare, bare}}}),
                         lookPlain(lookTblPr(), 2, {{"<w:trHeight w:val=\"1200\" w:hRule=\"atLeast\"/>", true, {}, {bare, bare}}, {{}, true, {}, {bare, bare}}}),
                         lookPlain(lookTblPr(), 2, {{{}, true, {}, {bare, bare}}, {{}, true, {}, {bare, bare}}})});
        // Borders on a cell: the cell's four sides, and the side of each neighbor that touches it (a neighbor in the row below is a row the selection does not have: it records too).
        auto side = [](const char *name) { return QByteArray("<w:") + name + " w:val=\"single\" w:sz=\"4\" w:space=\"0\" w:color=\"auto\"/>"; };
        auto borders = [&](const QByteArray &sides) { return "<w:tcBorders>" + sides + "</w:tcBorders>" + lookShd(); };
        const LookCell all4{borders(side("top") + side("left") + side("bottom") + side("right")), plain}, onRight{borders(side("left")), plain}, below{borders(side("top")), plain};
        cases.push_back({"cell borders", [](WriteWindow &w) { QTextCursor c = inParagraph(*w.document(), "R1C1"); flow::TableLine line; line.style = flow::TableLine::Style::Single; line.width = 0.5; setBorders(*w.document(), c, BorderSide::Outside, line); },
                         lookTable(lookTblPr(), lookTblPr(), 2, {{{}, false, {}, {all4, onRight}}, {{}, false, {}, {below, bare}}}),
                         lookPlain(lookTblPr(), 2, {{{}, true, {}, {{all4.now, {}}, {onRight.now, {}}}}, {{}, true, {}, {{below.now, {}}, bare}}}),
                         lookPlain(lookTblPr(), 2, {{{}, true, {}, {bare, bare}}, {{}, true, {}, {bare, bare}}})});
        // The place of the text in a cell, down the cell.
        const LookCell low{lookShd() + "<w:vAlign w:val=\"bottom\"/>", plain};
        cases.push_back({"cell alignment", [](WriteWindow &w) { QTextCursor c = inParagraph(*w.document(), "R1C1"); setCellAlignment(*w.document(), c, Qt::AlignLeft, flow::CellAlign::Bottom); },
                         lookTable(lookTblPr(), lookTblPr(), 2, {{{}, false, {}, {low, bare}}, {{}, false, {}, {bare, bare}}}),
                         lookPlain(lookTblPr(), 2, {{{}, true, {}, {{low.now, {}}, bare}}, {{}, true, {}, {bare, bare}}}), lookPlain(lookTblPr(), 2, {{{}, true, {}, {bare, bare}}, {{}, true, {}, {bare, bare}}})});
        // The direction of the text in a cell.
        const LookCell turned{lookShd() + "<w:textDirection w:val=\"tbRl\"/>", plain};
        cases.push_back({"cell text direction", [](WriteWindow &w) { QTextCursor c = inParagraph(*w.document(), "R1C1"); setCellTextDirection(*w.document(), c, flow::CellDirection::TopToBottom); },
                         lookTable(lookTblPr(), lookTblPr(), 2, {{{}, false, {}, {turned, bare}}, {{}, false, {}, {bare, bare}}}),
                         lookPlain(lookTblPr(), 2, {{{}, true, {}, {{turned.now, {}}, bare}}, {{}, true, {}, {bare, bare}}}), lookPlain(lookTblPr(), 2, {{{}, true, {}, {bare, bare}}, {{}, true, {}, {bare, bare}}})});
        // The table's own properties by the Table Properties command: alignment, indent, a row's header mark and its choice not to break across pages (only what the command changed records).
        auto viaProps = [](std::function<void(TableProps &)> edit) {
            return [edit](WriteWindow &w) {
                QTextCursor c = inParagraph(*w.document(), "R1C1");
                const TableProps was = tablePropsAt(*w.document(), c);
                TableProps now = was;
                edit(now);
                setTableProps(*w.document(), c, was, now);
            };
        };
        auto tableCase = [&](const char *name, std::function<void(TableProps &)> edit, const QByteArray &tblNow) {
            cases.push_back({name, viaProps(edit), lookTable(tblNow, lookTblPr(), 2, {{{}, false, {}, {bare, bare}}, {{}, false, {}, {bare, bare}}}),
                             lookPlain(tblNow, 2, {{{}, true, {}, {bare, bare}}, {{}, true, {}, {bare, bare}}}), lookPlain(lookTblPr(), 2, {{{}, true, {}, {bare, bare}}, {{}, true, {}, {bare, bare}}})});
        };
        tableCase("table alignment", [](TableProps &p) { p.align = flow::TableData::Align::Center; }, "<w:tblW w:w=\"0\" w:type=\"auto\"/><w:jc w:val=\"center\"/><w:tblLayout w:type=\"fixed\"/>");
        tableCase("table indent", [](TableProps &p) { p.indent = 36; }, "<w:tblW w:w=\"0\" w:type=\"auto\"/><w:tblInd w:w=\"720\" w:type=\"dxa\"/><w:tblLayout w:type=\"fixed\"/>");
        auto rowCase = [&](const char *name, std::function<void(TableProps &)> edit, const QByteArray &rowNow) {
            cases.push_back({name, viaProps(edit), lookTable(lookTblPr(), lookTblPr(), 2, {{rowNow, true, {}, {bare, bare}, true}, {{}, false, {}, {bare, bare}}}),
                             lookPlain(lookTblPr(), 2, {{rowNow, true, {}, {bare, bare}}, {{}, true, {}, {bare, bare}}}), lookPlain(lookTblPr(), 2, {{{}, true, {}, {bare, bare}}, {{}, true, {}, {bare, bare}}})});
        };
        rowCase("header row", [](TableProps &p) { p.header = true; }, "<w:tblHeader/>");
        rowCase("row may not break", [](TableProps &p) { p.cantSplit = true; }, "<w:cantSplit/>");
        // The options of the table's style (the header row is the first of them): the table and every row.
        const QByteArray lookNow = lookTblPr() + "<w:tblLook w:val=\"0480\" w:firstRow=\"0\" w:lastRow=\"0\" w:firstColumn=\"1\" w:lastColumn=\"0\" w:noHBand=\"0\" w:noVBand=\"1\"/>";
        cases.push_back({"style options", [](WriteWindow &w) { QTextCursor c = inParagraph(*w.document(), "R1C1"); setTableLook(*w.document(), c, 0x20, false); },
                         lookTable(lookNow, lookTblPr(), 2, {{{}, false, {}, {bare, bare}}, {{}, false, {}, {bare, bare}}}),
                         lookPlain(lookNow, 2, {{{}, true, {}, {bare, bare}}, {{}, true, {}, {bare, bare}}}), lookPlain(lookTblPr(), 2, {{{}, true, {}, {bare, bare}}, {{}, true, {}, {bare, bare}}})});
        return cases;
    }
    static QByteArray lookStart(WriteWindow &w, bool tracking)
    {
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(lookBase())), QString());
        WriteDoc *doc = w.document();
        doc->setReviewer(QStringLiteral("Ann"), QStringLiteral("A"));
        const QByteArray saved = documentXml(doc->toDocx());
        doc->setTrackChanges(tracking);
        w.view()->setCursor(inParagraph(*doc, "R1C1"));
        w.refreshNow();
        w.statusBar()->clearMessage();
        return saved;
    }

    void aChangeOfATablesLookMadeWithTrackingOnIsOneChangeInTheOtherProgramsSavedForm()
    {
        for (const LookCase &k : lookCases()) {
            for (const bool tracking : {true, false}) {
                WriteWindow w;
                const QByteArray before = lookStart(w, tracking);
                WriteDoc *doc = w.document();
                QSignalSpy said(doc, &WriteDoc::untrackedChange);
                k.run(w);
                // The status bar does not say it was not recorded, and the document does not either.
                QVERIFY2(w.statusBar()->currentMessage() != untrackedNoticeText(), k.name);
                QVERIFY2(said.count() == 0 && doc->trackNotice.isEmpty(), k.name);
                const QByteArray saved = savedByWindow(w);   // (the window's own save)
                const QByteArray xml = documentXml(saved);
                if (!tracking) {
                    QVERIFY2(!xml.contains("Change"), k.name);
                    QVERIFY2(lookShape(xml) == lookShape(k.accepted), qPrintable(QString::fromLatin1(k.name) + QStringLiteral("\n") + QString::fromUtf8(lookShape(xml))));   // (the change itself, as it always was)
                    continue;
                }
                QVERIFY2(xml != before, k.name);
                QVERIFY2(lookShape(xml) == lookShape(k.recorded), qPrintable(QString::fromLatin1(k.name) + QStringLiteral("\n") + QString::fromUtf8(lookShape(xml))));
                // Every id of a record is its own, and the table is one change in the list once the file is opened again.
                auto again = open(saved);
                QVERIFY2(again, k.name);
                const QVector<Revision> list = revisionsIn(again->story());
                QVERIFY2(list.size() == 1 && list[0].kind == Revision::TableFormat, k.name);
                QCOMPARE(documentRevisionCount(*again), 1);
                // One step undoes all of it.
                QVERIFY2(doc->undo() && documentXml(doc->toDocx()) == before && !doc->canUndo(), k.name);
            }
        }
    }

    void aSavedChangeOfATablesLookIsAcceptedAndRejectedLikeTheSamplesAre()
    {
        for (const LookCase &k : lookCases()) {
            WriteWindow made;
            lookStart(made, true);
            k.run(made);
            const QByteArray saved = savedByWindow(made);
            for (const bool accept : {true, false}) {
                WriteWindow w;
                w.setNotifier([](const QString &, const QString &) {});
                w.show();
                w.setDocument(open(saved), QString());
                w.act(QString::fromLatin1(accept ? "review.acceptAll" : "review.rejectAll"))->trigger();
                const QByteArray xml = documentXml(savedByWindow(w));
                QVERIFY2(!xml.contains("Change"), k.name);
                const QByteArray want = accept ? k.accepted : k.rejected;
                QVERIFY2(lookShape(xml) == lookShape(want), qPrintable(QString::fromLatin1(k.name) + (accept ? " accepted\n" : " rejected\n") + QString::fromUtf8(lookShape(xml))));
                QCOMPARE(documentRevisionCount(*w.document()), 0);
            }
        }
    }

    // A row that had a height keeps a record of it when the height is changed (the reference's samples have no such row), so Reject gives that height back, not none.
    void aRowHeightChangedOnARowThatHadOneIsRejectedBackToThatHeight()
    {
        QByteArray body = lookBase();
        body.replace("</w:tblPrEx>", "</w:tblPrEx><w:trPr><w:trHeight w:val=\"600\" w:hRule=\"atLeast\"/></w:trPr>");   // (both rows have 600)
        for (const bool accept : {true, false}) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocx(body)), QString());
            WriteDoc *doc = w.document();
            doc->setReviewer(QStringLiteral("Ann"), QStringLiteral("A"));
            doc->setTrackChanges(true);
            QTextCursor c = inParagraph(*doc, "R2C1");
            setRowHeight(*doc, c, 60, false);
            const QByteArray saved = savedByWindow(w);
            const QByteArray xml = lookShape(documentXml(saved));
            QVERIFY2(xml.contains("<w:trPrChange w:id=\"3\" w:author=\"Ann\"><w:trPr><w:trHeight w:val=\"600\" w:hRule=\"atLeast\"/></w:trPr></w:trPrChange>"), xml.constData());
            QCOMPARE(count(xml, "<w:trPrChange"), 1);   // (the row that was not touched has none)
            WriteWindow again;
            again.setNotifier([](const QString &, const QString &) {});
            again.show();
            again.setDocument(open(saved), QString());
            QCOMPARE(revisionsIn(again.document()->story()).size(), qsizetype(1));
            again.act(QString::fromLatin1(accept ? "review.acceptAll" : "review.rejectAll"))->trigger();
            const QByteArray result = documentXml(savedByWindow(again));
            QVERIFY2(!result.contains("Change"), result.constData());
            QCOMPARE(count(result, accept ? "w:val=\"1200\"" : "w:val=\"600\""), accept ? 1 : 2);   // (accepted: the second row is taller; rejected: both are 600 again)
            QCOMPARE(count(result, accept ? "w:val=\"600\"" : "w:val=\"1200\""), accept ? 1 : 0);
        }
    }

    // A table look change on rows that have a height: a row the change did not change has no record (a column put in records every row it touches, the height as it was), and no way of settling the
    // change takes the height away.
    void aTableLookChangeOnRowsWithHeightsRecordsAndKeepsEveryTouchedHeight()
    {
        struct Kind { const char *name; const char *id; int touched; };
        const Kind kinds[] = {{"shading", nullptr, 0}, {"table style", "table.style.clear", 0}, {"column", "table.insertRight", 2}};
        QByteArray body = lookBase();
        body.replace("</w:tblPrEx>", "</w:tblPrEx><w:trPr><w:trHeight w:val=\"720\"/></w:trPr>");   // (both rows are 36 points)
        for (const Kind &k : kinds) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocx(body)), QString());
            WriteDoc *doc = w.document();
            doc->setReviewer(QStringLiteral("Ann"), QStringLiteral("A"));
            const QByteArray before = documentXml(doc->toDocx());
            doc->setTrackChanges(true);
            w.view()->setCursor(inParagraph(*doc, "R1C1"));
            w.refreshNow();
            if (k.id) w.act(QString::fromLatin1(k.id))->trigger();
            else { QTextCursor c = inParagraph(*doc, "R1C1"); setShading(*doc, c, QColor(255, 0, 0)); }
            const QByteArray saved = savedByWindow(w);
            const QByteArray xml = documentXml(saved);
            QVERIFY2(count(xml, "<w:trPrChange") == k.touched, k.name);
            QVERIFY2(count(xml, "<w:trPrChange w:id=\"") == k.touched, k.name);
            QVERIFY2(count(xml, "<w:trPr><w:trHeight w:val=\"720\"/></w:trPr></w:trPrChange>") == k.touched, k.name);
            QVERIFY2(doc->undo() && documentXml(doc->toDocx()) == before && !doc->canUndo(), k.name);   // (one step)
            for (const char *how : {"review.accept", "review.reject", "review.acceptAll", "review.rejectAll"}) {
                WriteWindow again;
                again.setNotifier([](const QString &, const QString &) {});
                again.show();
                again.setDocument(open(saved), QString());
                if (QByteArray(how) == "review.accept" || QByteArray(how) == "review.reject") again.act(QStringLiteral("review.nextChange"))->trigger();
                again.act(QString::fromLatin1(how))->trigger();
                const QByteArray result = documentXml(savedByWindow(again));
                QVERIFY2(count(result, "<w:trHeight w:val=\"720\"/>") == 2, qPrintable(QString::fromLatin1(k.name) + " " + how));
                QVERIFY2(!result.contains("trPrChange"), qPrintable(QString::fromLatin1(k.name) + " " + how));
            }
        }
    }

    // A file whose touched row has a height but no record of it (as the program wrote before the record was made) loses the height and the style flags of that row on Reject All: the reference's own
    // rejected copies of such files, made from samples where the row's record was left out, have no height in that row.
    void aTouchedRowWithAHeightAndNoRecordOfItLosesTheHeightOnReject()
    {
        QByteArray body = lookBase();
        body.replace("</w:tblPrEx>", "</w:tblPrEx><w:trPr><w:trHeight w:val=\"720\"/></w:trPr>");
        WriteWindow made;
        made.setNotifier([](const QString &, const QString &) {});
        made.show();
        made.setDocument(open(makeDocx(body)), QString());
        made.document()->setReviewer(QStringLiteral("Ann"), QStringLiteral("A"));
        made.document()->setTrackChanges(true);
        made.view()->setCursor(inParagraph(*made.document(), "R1C1"));
        made.refreshNow();
        made.act(QStringLiteral("table.insertRight"))->trigger();
        const QByteArray xml = documentXml(savedByWindow(made));
        QString table = QString::fromUtf8(xml.mid(xml.indexOf("<w:tbl>")));
        table.truncate(table.indexOf(QStringLiteral("</w:tbl>")) + 8);
        static const QRegularExpression record(QStringLiteral("<w:trPrChange\\b.*?</w:trPrChange>"));
        QCOMPARE(table.count(record), 2);
        table.remove(record);
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(table.toUtf8() + para(run("after")))), QString());
        w.act(QStringLiteral("review.rejectAll"))->trigger();
        const QByteArray result = documentXml(savedByWindow(w));
        QVERIFY2(!result.contains("Change"), result.constData());
        QCOMPARE(count(result, "<w:trHeight w:val=\"720\"/>"), 0);   // (both rows lost their height)
    }

    // Accepting or rejecting a table look change is one step: Undo brings the records back as they were saved, and Redo settles them again as the first time did.
    void redoAfterAcceptAndRejectOfATableLookChangeSettlesItAgain()
    {
        for (const LookCase &k : lookCases()) {
            WriteWindow made;
            lookStart(made, true);
            k.run(made);
            const QByteArray saved = savedByWindow(made);
            for (const bool accept : {true, false}) {
                WriteWindow w;
                w.setNotifier([](const QString &, const QString &) {});
                w.show();
                w.setDocument(open(saved), QString());
                WriteDoc *doc = w.document();
                const QByteArray before = documentXml(doc->toDocx());
                w.act(QString::fromLatin1(accept ? "review.acceptAll" : "review.rejectAll"))->trigger();
                const QByteArray settled = documentXml(doc->toDocx());
                QVERIFY2(settled != before && !settled.contains("Change"), k.name);
                QVERIFY2(doc->undo() && documentXml(doc->toDocx()) == before, k.name);
                QVERIFY2(doc->canRedo() && doc->redo() && documentXml(doc->toDocx()) == settled && !doc->canRedo(), k.name);
                QCOMPARE(documentRevisionCount(*doc), 0);
            }
        }
    }

    // A width changed by a command (a column's, the table's, or the fit to the window) with Track Changes on records the grid, the table, and the cells it moved: one Undo takes it all away,
    // the file keeps it, Reject All gives the bytes from before, and Accept All leaves no marks. With Track Changes off nothing is recorded.
    void aWidthChangedByACommandIsRecordedAndSettledLikeAnyOtherLookChange()
    {
        const std::function<void(WriteWindow &)> commands[] = {
            [](WriteWindow &w) { QTextCursor c = inParagraph(*w.document(), "R1C1"); setColumnWidth(*w.document(), c, 100); },
            [](WriteWindow &w) { QTextCursor c = inParagraph(*w.document(), "R1C1"); setTableWidth(*w.document(), c, 300); },
            [](WriteWindow &w) { QTextCursor c = inParagraph(*w.document(), "R1C1"); fitTable(*w.document(), c, TableFit::Window); }};
        for (int which = 0; which < 3; ++which) {
            const QByteArray tag = QByteArray::number(which);
            WriteWindow off;
            const QByteArray offBefore = lookStart(off, false);
            commands[which](off);
            QVERIFY2(!documentXml(savedByWindow(off)).contains("Change") && documentXml(savedByWindow(off)) != offBefore, tag.constData());
            WriteWindow w;
            const QByteArray before = lookStart(w, true);
            WriteDoc *doc = w.document();
            QSignalSpy said(doc, &WriteDoc::untrackedChange);
            commands[which](w);
            QVERIFY2(said.count() == 0 && doc->trackNotice.isEmpty(), tag.constData());
            const QByteArray saved = savedByWindow(w);
            const QByteArray xml = documentXml(saved);
            QVERIFY2(xml.contains("<w:tblGridChange") && xml.contains("<w:tblPrChange") && xml.contains("<w:tcPrChange"), tag.constData());
            QVERIFY2(doc->undo() && documentXml(doc->toDocx()) == before && !doc->canUndo(), tag.constData());
            for (const bool accept : {true, false}) {
                WriteWindow again;
                again.setNotifier([](const QString &, const QString &) {});
                again.show();
                again.setDocument(open(saved), QString());
                QCOMPARE(documentRevisionCount(*again.document()), 1);
                again.act(QString::fromLatin1(accept ? "review.acceptAll" : "review.rejectAll"))->trigger();
                const QByteArray result = documentXml(savedByWindow(again));
                QVERIFY2(!result.contains("Change"), tag.constData());
                if (accept) QVERIFY2(result != before, tag.constData());
                else QVERIFY2(result == before, qPrintable(QString::fromLatin1(tag) + QStringLiteral("\n") + QString::fromUtf8(lookShape(result)) + QStringLiteral("\n") + QString::fromUtf8(lookShape(before))));
            }
        }
    }

    // A file whose records hold odd old properties (a huge list, none at all, an empty one) is changed again and settled without a crash or a hang: the record the file has is the one that stays.
    void aTableLookRecordWithOddOldPropertiesIsSettledWithoutHarm()
    {
        QByteArray huge = "<w:tcPrChange" + rev(40) + "><w:tcPr>";
        for (int i = 0; i < 20000; ++i) huge += "<w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"FF0000\"/>";
        huge += "</w:tcPr></w:tcPrChange>";
        const QByteArray none = "<w:tcPrChange" + rev(41) + "/>", empty = "<w:tcPrChange" + rev(42) + "><w:tcPr/></w:tcPrChange>";
        auto cell = [](const char *text, const QByteArray &record) { return "<w:tc><w:tcPr><w:tcW w:w=\"4680\" w:type=\"dxa\"/>" + record + "</w:tcPr>" + para(run(text)) + "</w:tc>"; };
        const QByteArray body = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"4680\"/><w:gridCol w:w=\"4680\"/></w:tblGrid><w:tr>" + cell("R1C1", huge) + cell("R1C2", none) +
                                "</w:tr><w:tr>" + cell("R2C1", empty) + cell("R2C2", QByteArray()) + "</w:tr></w:tbl>" + para(run("after"));
        for (const bool accept : {true, false}) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocx(body)), QString());
            WriteDoc *doc = w.document();
            doc->setReviewer(QStringLiteral("Bob"), QStringLiteral("B"));
            doc->setTrackChanges(true);
            QTextCursor c = inParagraph(*doc, "R1C1");
            c.setPosition(inParagraph(*doc, "R2C2").block().position() + 1, QTextCursor::KeepAnchor);
            setCellTextDirection(*doc, c, flow::CellDirection::TopToBottom);
            const QByteArray saved = savedByWindow(w);
            QVERIFY(documentXml(saved).contains("<w:textDirection"));
            WriteWindow again;
            again.setNotifier([](const QString &, const QString &) {});
            again.show();
            again.setDocument(open(saved), QString());
            again.act(QString::fromLatin1(accept ? "review.acceptAll" : "review.rejectAll"))->trigger();
            const QByteArray xml = documentXml(savedByWindow(again));
            QVERIFY2(!xml.contains("Change"), accept ? "accepted" : "rejected");
            QCOMPARE(count(xml, "<w:textDirection"), accept ? 4 : 0);
            QCOMPARE(documentRevisionCount(*again.document()), 0);
        }
    }

    // A row with no properties is given a height, and then a header mark (or the choice not to break): Reject All gives back the row with no properties, and Accept All keeps both.
    void aRowGivenAHeightAndThenAnotherChoiceIsRejectedBackToNoProperties()
    {
        for (const bool headerRow : {true, false}) {
            WriteWindow w;
            const QByteArray before = lookStart(w, true);
            WriteDoc *doc = w.document();
            QTextCursor c = inParagraph(*doc, "R1C1");
            setRowHeight(*doc, c, 60, false);
            const TableProps was = tablePropsAt(*doc, c);
            TableProps now = was;
            if (headerRow) now.header = true;
            else now.cantSplit = true;
            setTableProps(*doc, c, was, now);
            const QByteArray saved = savedByWindow(w);
            for (const bool accept : {false, true}) {
                WriteWindow again;
                again.setNotifier([](const QString &, const QString &) {});
                again.show();
                again.setDocument(open(saved), QString());
                again.act(QString::fromLatin1(accept ? "review.acceptAll" : "review.rejectAll"))->trigger();
                const QByteArray xml = documentXml(savedByWindow(again));
                QVERIFY2(!xml.contains("Change"), headerRow ? "header row" : "no break");
                if (accept) {
                    QVERIFY2(xml.contains("<w:trHeight") && xml.contains(headerRow ? "<w:tblHeader/>" : "<w:cantSplit/>"), headerRow ? "header row" : "no break");
                } else {
                    QVERIFY2(!xml.contains("<w:trHeight") && !xml.contains("<w:tblHeader") && !xml.contains("<w:cantSplit"), headerRow ? "header row" : "no break");
                    QVERIFY2(lookShape(xml) == lookShape(before), qPrintable(QString::fromUtf8(lookShape(xml))));
                }
            }
        }
    }

    // Two commands on the same cell, row, or table: the record of the first stays, so Reject All gives back what the part was before both, and Accept All the state the two left. The same on a part that
    // has a record from a file (the file's record is the first one), where Reject All gives what that record says.
    void twoLookCommandsOnOnePartAreRejectedBackAndAcceptedAsOne()
    {
        using Command = std::function<void(WriteWindow &)>;
        auto props = [](const char *cell, std::function<void(TableProps &)> edit) -> Command {
            return [cell, edit](WriteWindow &w) {
                QTextCursor c = inParagraph(*w.document(), cell);
                const TableProps was = tablePropsAt(*w.document(), c);
                TableProps now = was;
                edit(now);
                setTableProps(*w.document(), c, was, now);
            };
        };
        const Command shade = [](WriteWindow &w) { QTextCursor c = inParagraph(*w.document(), "R1C1"); setShading(*w.document(), c, QColor(255, 0, 0)); };
        const Command border = [](WriteWindow &w) { QTextCursor c = inParagraph(*w.document(), "R1C1"); flow::TableLine line; line.style = flow::TableLine::Style::Single; line.width = 0.5; setBorders(*w.document(), c, BorderSide::Outside, line); };
        const Command turn = [](WriteWindow &w) { QTextCursor c = inParagraph(*w.document(), "R1C1"); setCellTextDirection(*w.document(), c, flow::CellDirection::TopToBottom); };
        const Command low = [](WriteWindow &w) { QTextCursor c = inParagraph(*w.document(), "R1C1"); setCellAlignment(*w.document(), c, Qt::AlignLeft, flow::CellAlign::Bottom); };
        const Command turnNext = [](WriteWindow &w) { QTextCursor c = inParagraph(*w.document(), "R1C2"); setCellTextDirection(*w.document(), c, flow::CellDirection::TopToBottom); };
        const Command height = [](WriteWindow &w) { QTextCursor c = inParagraph(*w.document(), "R1C1"); setRowHeight(*w.document(), c, 60, false); };
        const Command header = props("R1C1", [](TableProps &p) { p.header = true; });
        const Command noBreak = props("R1C1", [](TableProps &p) { p.cantSplit = true; });
        const Command center = props("R1C1", [](TableProps &p) { p.align = flow::TableData::Align::Center; });
        const Command indent = props("R1C1", [](TableProps &p) { p.indent = 36; });
        const Command options = [](WriteWindow &w) { QTextCursor c = inParagraph(*w.document(), "R1C1"); setTableLook(*w.document(), c, 0x20, false); };
        const Command clearStyle = [](WriteWindow &w) { w.act(QStringLiteral("table.style.clear"))->trigger(); };
        struct Pair { const char *name; Command first, second; };
        const QVector<Pair> pairs = {
            {"cell: shading, border", shade, border}, {"cell: border, direction", border, turn}, {"cell: direction, alignment", turn, low}, {"cell: border, shading", border, shade},
            {"row: height, header row", height, header}, {"row: height, no break", height, noBreak}, {"row: header row, height", header, height}, {"row: header row, no break", header, noBreak},
            {"row: shading, next cell direction", shade, turnNext},
            {"table: alignment, indent", center, indent}, {"table: style options, alignment", options, center}, {"table: clear style, indent", clearStyle, indent}, {"table: indent, style options", indent, options},
        };
        // The table with a record from a file on its table, its row, and its cell.
        QByteArray withRecords = lookBase();
        withRecords.replace("<w:tblPr>" + lookTblPr() + "</w:tblPr>", "<w:tblPr>" + lookTblPr() + "<w:tblPrChange" + rev(201, "Bob") + "><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr></w:tblPrChange></w:tblPr>");
        withRecords.replace("</w:tblPrEx><w:tc>", "</w:tblPrEx><w:trPr><w:trHeight w:val=\"600\" w:hRule=\"atLeast\"/><w:trPrChange" + rev(202, "Bob") + "><w:trPr/></w:trPrChange></w:trPr><w:tc>");
        withRecords.replace("<w:tcPr>" + lookWidth() + lookShd() + "</w:tcPr>", "<w:tcPr>" + lookWidth() + lookShd() + "<w:tcPrChange" + rev(203, "Bob") + "><w:tcPr>" + lookWidth() + "</w:tcPr></w:tcPrChange></w:tcPr>");
        QVERIFY(withRecords.contains("<w:tblPrChange") && withRecords.contains("<w:trPrChange") && withRecords.contains("<w:tcPrChange"));
        auto settled = [&](const QByteArray &saved, bool accept) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(saved), QString());
            w.act(QString::fromLatin1(accept ? "review.acceptAll" : "review.rejectAll"))->trigger();
            return documentXml(savedByWindow(w));
        };
        for (const QByteArray &base : {lookBase(), withRecords}) {
            const bool fromFile = base == withRecords;
            const QByteArray madeBase = makeDocx(base);
            const QByteArray rejectWant = lookShape(settled(madeBase, false));
            for (const Pair &pair : pairs) {
                const QByteArray tag = QByteArray(pair.name) + (fromFile ? " (file's record)" : "");
                // The two commands with Track Changes off, then Accept All: what the document should be once accepted.
                WriteWindow plain;
                plain.setNotifier([](const QString &, const QString &) {});
                plain.show();
                plain.setDocument(open(madeBase), QString());
                plain.document()->setReviewer(QStringLiteral("Ann"), QStringLiteral("A"));
                plain.view()->setCursor(inParagraph(*plain.document(), "R1C1"));
                pair.first(plain);
                pair.second(plain);
                const QByteArray acceptWant = lookShape(settled(savedByWindow(plain), true));
                WriteWindow w;
                w.setNotifier([](const QString &, const QString &) {});
                w.show();
                w.setDocument(open(madeBase), QString());
                w.document()->setReviewer(QStringLiteral("Ann"), QStringLiteral("A"));
                w.document()->setTrackChanges(true);
                w.view()->setCursor(inParagraph(*w.document(), "R1C1"));
                pair.first(w);
                pair.second(w);
                const QByteArray saved = savedByWindow(w);
                QVERIFY2(documentXml(saved).contains("Change"), tag.constData());
                const QByteArray rejected = lookShape(settled(saved, false)), accepted = lookShape(settled(saved, true));
                QVERIFY2(rejected == rejectWant, qPrintable(QString::fromLatin1(tag) + QStringLiteral(" rejected\n") + QString::fromUtf8(rejected) + QStringLiteral("\nwanted\n") + QString::fromUtf8(rejectWant)));
                QVERIFY2(accepted == acceptWant, qPrintable(QString::fromLatin1(tag) + QStringLiteral(" accepted\n") + QString::fromUtf8(accepted) + QStringLiteral("\nwanted\n") + QString::fromUtf8(acceptWant)));
            }
        }
    }

    // A cell's look is changed, and then the cell is joined or split: the record of the first change stays, so Reject All gives back the cell as it was.
    void aCellChangedThenJoinedOrSplitIsRejectedBackToTheOriginalCell()
    {
        auto wide = [] {
            const QByteArray pr = "<w:tblPr>" + lookTblPr() + "</w:tblPr><w:tblGrid><w:gridCol w:w=\"4680\"/><w:gridCol w:w=\"4680\"/></w:tblGrid>";
            return "<w:tbl>" + pr + "<w:tr><w:tc><w:tcPr><w:tcW w:w=\"9360\" w:type=\"dxa\"/><w:gridSpan w:val=\"2\"/>" + lookShd() + "</w:tcPr>" + para(run("R1C1")) + "</w:tc></w:tr><w:tr><w:tc><w:tcPr>" + lookWidth() + lookShd() + "</w:tcPr>" +
                   para(run("R2C1")) + "</w:tc><w:tc><w:tcPr>" + lookWidth() + lookShd() + "</w:tcPr>" + para(run("R2C2")) + "</w:tc></w:tr></w:tbl>" + para(run("after"));
        };
        struct Step { const char *name; QByteArray body; std::function<void(WriteDoc &)> run; };
        const QVector<Step> steps = {
            {"join", lookBase(), [](WriteDoc &d) {
                 QTextCursor c = inParagraph(d, "R1C1");
                 c.setPosition(inParagraph(d, "R1C2").block().position() + 1, QTextCursor::KeepAnchor);
                 QVERIFY(mergeCells(d, c));
             }},
            {"split", wide(), [](WriteDoc &d) {
                 QTextCursor c = inParagraph(d, "R1C1");
                 QVERIFY(splitCells(d, c, 2, 1));
             }},
        };
        for (const Step &step : steps) {
            for (const bool bordered : {false, true}) {
                WriteWindow w;
                w.setNotifier([](const QString &, const QString &) {});
                w.show();
                w.setDocument(open(makeDocx(step.body)), QString());
                WriteDoc *doc = w.document();
                doc->setReviewer(QStringLiteral("Ann"), QStringLiteral("A"));
                const QByteArray before = documentXml(doc->toDocx());
                doc->setTrackChanges(true);
                if (bordered) {
                    QTextCursor c = inParagraph(*doc, "R1C1");
                    flow::TableLine line;
                    line.style = flow::TableLine::Style::Single;
                    line.width = 0.5;
                    setBorders(*doc, c, BorderSide::Outside, line);
                }
                step.run(*doc);
                const QByteArray saved = savedByWindow(w);
                QVERIFY2(documentXml(saved).contains("<w:tcPrChange"), step.name);   // (the change was recorded, not made without a record)
                WriteWindow again;
                again.setNotifier([](const QString &, const QString &) {});
                again.show();
                again.setDocument(open(saved), QString());
                again.act(QStringLiteral("review.rejectAll"))->trigger();
                const QByteArray xml = documentXml(savedByWindow(again));
                QVERIFY2(!xml.contains("Change"), step.name);
                QVERIFY2(lookShape(xml) == lookShape(before), qPrintable(QString::fromLatin1(step.name) + (bordered ? " bordered" : " plain") + QStringLiteral("\n") + QString::fromUtf8(lookShape(xml))));
            }
        }
    }

    // The ids of a look change run on above the records of a table in a footnote (one counter for the whole file, the footnotes' part included), and each is its own.
    void theRecordsOfATableLookChangeTakeIdsAboveThoseOfATableInAFootnote()
    {
        StoryParts p;
        p.body = lookBase();
        p.footnote = tableOf({{QByteArray(), {cellOf({}, para(run("f1")))}}}, 1, "<w:tblW w:w=\"5000\" w:type=\"dxa\"/><w:tblPrChange" + rev(500) + "><w:tblPr/></w:tblPrChange>") + para(run("f2"));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocxWithStories(p)), QString());
        WriteDoc *doc = w.document();
        doc->setReviewer(QStringLiteral("Bob"), QStringLiteral("B"));
        doc->setTrackChanges(true);
        QTextCursor c = inParagraph(*doc, "R1C1");
        setShading(*doc, c, QColor(0, 255, 0));
        const QByteArray xml = documentXml(savedByWindow(w));
        static const QRegularExpression record(QStringLiteral("<w:(?:tblPrChange|tblGridChange|tblPrExChange|tcPrChange) w:id=\"(\\d+)\""));
        QSet<int> ids;
        int made = 0;
        for (QRegularExpressionMatchIterator it = record.globalMatch(QString::fromUtf8(xml)); it.hasNext();) {
            const int id = it.next().captured(1).toInt();
            QVERIFY2(!ids.contains(id) && id > 500, qPrintable(QString::number(id)));
            ids.insert(id);
            ++made;
        }
        QCOMPARE(made, 3);   // (the table, its grid, and the cell)
    }

    // The ids of the records a table look change makes are above every id the file has, the table records of other tables included, and each is its own.
    void theRecordsOfATableLookChangeTakeIdsAboveEveryIdTheFileHas()
    {
        const QByteArray tw = "<w:tcW w:w=\"4680\" w:type=\"dxa\"/>", shdAuto = "<w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"auto\"/>", autoWidth = "<w:tblW w:w=\"0\" w:type=\"auto\"/>";
        const QByteArray other = refPropTable(autoWidth, autoWidth, 2, {{{}, {{shdAuto, tw + shdAuto, "a"}, {shdAuto, tw + shdAuto, "b"}}}});
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(lookBase() + other)), QString());
        WriteDoc *doc = w.document();
        doc->setReviewer(QStringLiteral("Bob"), QStringLiteral("B"));
        doc->setTrackChanges(true);
        QTextCursor c = inParagraph(*doc, "R1C1");
        setShading(*doc, c, QColor(0, 255, 0));
        const QByteArray xml = documentXml(savedByWindow(w));
        static const QRegularExpression record(QStringLiteral("<w:(?:tblPrChange|tblGridChange|tblPrExChange|tcPrChange) w:id=\"(\\d+)\"(?: w:author=\"(\\w+)\")?"));   // (the record of a grid made here has no author, as in the samples)
        QSet<int> ids;
        int fromFile = 0, made = 0, mostOfFile = -1, leastMade = 1 << 30;
        for (QRegularExpressionMatchIterator it = record.globalMatch(QString::fromUtf8(xml)); it.hasNext();) {
            const QRegularExpressionMatch m = it.next();
            const int id = m.captured(1).toInt();
            QVERIFY2(!ids.contains(id), qPrintable(m.captured(0)));
            ids.insert(id);
            if (m.captured(2) == QLatin1String("Bob") || (m.captured(2).isEmpty() && m.captured(0).startsWith(QLatin1String("<w:tblGridChange")))) {
                ++made;
                leastMade = std::min(leastMade, id);
            } else {
                ++fromFile;
                mostOfFile = std::max(mostOfFile, id);
            }
        }
        QCOMPARE(fromFile, 5);   // (the other table's own: its table, grid, row, and two cells' records)
        QCOMPARE(made, 3);       // (the table, its grid, and the cell)
        QVERIFY2(leastMade > mostOfFile, qPrintable(QString::number(leastMade) + " " + QString::number(mostOfFile)));
    }

    // The commands that are not recorded and would take part of a row that is tracked.
    static QVector<std::pair<const char *, std::function<void(WriteDoc &, QTextCursor &)>>> refusedCommands()
    {
        return QVector<std::pair<const char *, std::function<void(WriteDoc &, QTextCursor &)>>> {
            {"delete cells up", [](WriteDoc &d, QTextCursor &c) { deleteTableCellsShiftUp(d, c); }},
            {"table to text", [](WriteDoc &d, QTextCursor &c) { convertTableToText(d, c, TextSeparator::Tabs, QChar()); }},
            {"merge cells", [](WriteDoc &d, QTextCursor &c) {
                 c.setPosition(c.block().position());
                 c.setPosition(c.block().next().position() + 1, QTextCursor::KeepAnchor);
                 mergeCells(d, c);
             }},
            {"split cells", [](WriteDoc &d, QTextCursor &c) { splitCells(d, c, 2, 1); }},
        };
    }

    // What an untracked change must not do: take part of a row that is tracked (an inserted or a deleted row), which would leave its marks wrong. Those commands are turned down, and say why.
    void aTableCommandThatWouldTakePartOfATrackedRowIsTurnedDownAndSaysWhy()
    {
        const auto commands = refusedCommands();
        for (const auto &command : commands) {
            for (const bool deleted : {false, true}) {
                auto doc = open(makeDocx(twoByTwoTable()));
                QVERIFY(doc);
                doc->setTrackChanges(true);
                QTextCursor first = inParagraph(*doc, "a1");
                if (deleted) deleteTableRows(*doc, first);
                else insertTableRow(*doc, first, true);
                const QByteArray marked = documentXml(doc->toDocx());
                QTextCursor c = inParagraph(*doc, "b1");
                QSignalSpy said(doc.get(), &WriteDoc::untrackedChange);
                command.second(*doc, c);
                QVERIFY2(documentXml(doc->toDocx()) == marked, command.first);
                QVERIFY2(doc->tableNotice == trackedRowsText(), command.first);
                QVERIFY2(said.count() == 0, command.first);
                // With Track Changes off, the same table lets the command work (the marks are only as the file has them).
                doc->setTrackChanges(false);
                doc->tableNotice.clear();
                QTextCursor again = inParagraph(*doc, "b1");
                command.second(*doc, again);
                QVERIFY2(documentXml(doc->toDocx()) != marked, command.first);
            }
        }
    }

    void aTableMadeWithTrackingOnIsInsertedRows()
    {
        auto doc = open(makeDocx(para(run("one")) + para(run("two"))));
        QVERIFY(doc);
        const QByteArray saved = documentXml(doc->toDocx());
        doc->setTrackChanges(true);
        QTextCursor c = inParagraph(*doc, "one", 3);
        NewTable table;
        table.rows = 2;
        table.columns = 2;
        QVERIFY(insertTable(*doc, c, table));
        const QByteArray marked = documentXml(doc->toDocx());
        QCOMPARE(rowsOf(marked), 2);
        QCOMPARE(count(marked, "<w:trPr><w:ins "), 2);
        QVERIFY(rejectAll(*doc) >= 2);
        QVERIFY2(documentXml(doc->toDocx()) == saved, qPrintable(documentXml(doc->toDocx())));
    }

    // ---------------------------------------------------------------- Track Changes slice 3: headers, footers, footnotes, and endnotes
    // The words of a part as they stand (what is in w:t, not w:delText).
    static QString wordsOfPart(const QByteArray &part)
    {
        static const QRegularExpression t(QStringLiteral("<w:t(?: [^>]*)?>([^<]*)</w:t>"));
        QString out;
        for (auto m = t.globalMatch(QString::fromUtf8(part)); m.hasNext();) out += m.next().captured(1);
        return out;
    }
    // The parts of the document of a saved package (the text, the headers, the notes), joined.
    static QByteArray wordPartsOf(const QByteArray &zip)
    {
        office::Package p;
        p.read(zip);
        QStringList names = p.partNames();
        names.sort();
        QByteArray out;
        for (const QString &name : std::as_const(names))
            if (name.startsWith(QLatin1String("/word/")) && name.endsWith(QLatin1String(".xml"))) out += name.toUtf8() + p.part(name);
        return out;
    }
    // Every mark of every part of a saved package.
    static int marksInEveryPart(const QByteArray &zip)
    {
        office::Package p;
        p.read(zip);
        int n = 0;
        for (const QString &name : p.partNames())
            if (name.startsWith(QLatin1String("/word/")) && name.endsWith(QLatin1String(".xml"))) n += marksIn(p.part(name));
        return n;
    }
    // The story that holds `word` (a header, a footer, or a footnote) and the place the word begins in it; the endnote's words are in the text.
    static QTextDocument *storyWithWord(WriteDoc &doc, const QString &word, int *at)
    {
        int from = 0, to = 0;
        if (word == QLatin1String("endn")) {
            if (!doc.endnoteWords(2, &from, &to)) return nullptr;
            *at = from;
            return doc.story();
        }
        for (QTextDocument *story : doc.storiesWithChanges(true)) {
            const int i = story->toPlainText().indexOf(word);
            if (i >= 0) {
                *at = i;
                return story;
            }
        }
        return nullptr;
    }

    // What the Reviewing pane's list, Next and Previous Change, and Accept and Reject (singly and All) do with the document AS IT STANDS (no save, no reopen): "" when they agree with each other
    // and see at least `most` changes in at least `stories` different stories. Everything is undone again, so the document is as it was.
    static QString inSessionProblem(WriteDoc &doc, int most, int stories)
    {
        const QVector<StoryRevision> all = documentRevisions(doc);
        QSet<const QTextDocument *> seen;
        for (const StoryRevision &r : all) seen.insert(r.story);
        if (all.size() < most || seen.size() < stories) return QStringLiteral("list: %1 changes in %2 stories").arg(all.size()).arg(seen.size());
        if (documentRevisionCount(doc) != all.size()) return QStringLiteral("count %1 against list %2").arg(documentRevisionCount(doc)).arg(all.size());
        int walked = 0, at = -1;
        const QTextDocument *story = doc.story();
        std::optional<StoryRevision> r;
        while ((r = nextDocumentRevision(doc, story, at, true)) && walked < 500) {
            ++walked;
            story = r->story;
            at = r->revision.from;
        }
        if (walked != all.size()) return QStringLiteral("Next walked %1 of %2").arg(walked).arg(all.size());
        walked = 0;
        story = all.last().story;
        at = all.last().revision.from;
        ++walked;
        while ((r = nextDocumentRevision(doc, story, at, false)) && walked < 500) {
            ++walked;
            story = r->story;
            at = r->revision.from;
        }
        if (walked != all.size()) return QStringLiteral("Previous walked %1 of %2").arg(walked).arg(all.size());
        for (const bool accept : {true, false}) {
            // One change of each story, singly.
            QSet<const QTextDocument *> done;
            for (const StoryRevision &one : all) {
                if (done.contains(one.story)) continue;
                done.insert(one.story);
                if (resolveDocumentRevisions(doc, QVector<StoryRevision>{one}, accept) < 1) return QStringLiteral("a single change of a story was not settled");
                if (documentRevisionCount(doc) >= all.size()) return QStringLiteral("a single change was settled and the count did not fall");
                if (!doc.undo()) return QStringLiteral("no undo of a single change");
                if (documentRevisionCount(doc) != all.size()) return QStringLiteral("undo of a single change did not bring it back");
            }
            const int n = accept ? acceptAll(doc) : rejectAll(doc);
            if (n < 1 || documentRevisionCount(doc) != 0) return QStringLiteral("%1 All settled %2, %3 left").arg(accept ? "Accept" : "Reject").arg(n).arg(documentRevisionCount(doc));
            if (!doc.undo() || documentRevisionCount(doc) != all.size()) return QStringLiteral("undo of All did not bring them back");
        }
        return QString();
    }

    // The word as the edit of the test leaves it: "NEW " before it, its second letter gone.
    static QString editedWord(const char *word) { return QStringLiteral("NEW ") + QString::fromLatin1(word).left(1) + QString::fromLatin1(word).mid(2); }

    void typingDeletingAndFormattingInEachSideStoryAreRecordedAndSettleToTheEditedOrTheOriginalWords()
    {
        StoryParts parts;
        parts.header = para(run("head"));
        parts.footer = para(run("foot"));
        parts.footnote = para(run("note"));
        parts.endnote = para(run("endn"));
        const struct { const char *word, *part; } kinds[] = {{"head", "/word/header1.xml"}, {"foot", "/word/footer1.xml"}, {"note", "/word/footnotes.xml"}, {"endn", "/word/endnotes.xml"}};
        for (const bool tracking : {true, false}) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocxWithStories(parts)), QString());
            WriteDoc *doc = w.document();
            doc->setReviewer(QStringLiteral("Zed"), QString());
            doc->setTrackChanges(tracking);
            QSignalSpy said(doc, &WriteDoc::untrackedChange);
            for (const auto &k : kinds) {
                int at = 0;
                QTextDocument *story = storyWithWord(*doc, QString::fromLatin1(k.word), &at);
                QVERIFY2(story, k.word);
                QTextCursor c(story);
                c.setPosition(at);
                insertText(*doc, c, QStringLiteral("NEW "));
                // (With Track Changes on the typed words have a piece before and a piece after them: the word begins after the piece that opens the insertion, its four characters, and the piece that closes it.)
                const int h = at + (tracking ? 6 : 4);
                QTextCursor bold(story);
                bold.setPosition(h);
                bold.setPosition(h + 1, QTextCursor::KeepAnchor);
                toggleBold(*doc, bold);
                QTextCursor gone(story);
                gone.setPosition(h + 1);
                gone.setPosition(h + 2, QTextCursor::KeepAnchor);   // (the second letter)
                removeSelection(*doc, gone);
            }
            QCOMPARE(said.count(), 0);   // (everything was recorded: nothing says it was not)
            if (tracking) {
                const QString problem = inSessionProblem(*doc, 12, 4);   // (before any save: the pane, Next, and Accept and Reject see the edits made in this session)
                QVERIFY2(problem.isEmpty(), qPrintable(problem));
            }
            const QByteArray saved = savedByWindow(w);
            for (const auto &k : kinds) {
                const QByteArray part = partXml(saved, k.part);
                QVERIFY2(!part.isEmpty(), k.part);
                if (!tracking) {
                    QVERIFY2(marksIn(part) == 0 && wordsOfPart(part) == editedWord(k.word), k.part);
                    continue;
                }
                QVERIFY2(count(part, "<w:ins ") >= 1 && count(part, "<w:del ") >= 1 && part.contains("rPrChange") && part.contains("w:author=\"Zed\""), part.constData());
                QCOMPARE(wordsOfPart(part), editedWord(k.word));
                // Reject All: the words as they were; Accept All: the edited words, no mark left, in that part.
                auto rejected = open(saved), accepted = open(saved);
                QVERIFY(rejected && accepted);
                QVERIFY(rejectAll(*rejected) >= 3);
                QVERIFY(acceptAll(*accepted) >= 3);
                const QByteArray back = partXml(rejected->toDocx(), k.part), kept = partXml(accepted->toDocx(), k.part);
                QCOMPARE(wordsOfPart(back), QString::fromLatin1(k.word));
                QCOMPARE(wordsOfPart(kept), editedWord(k.word));
                QVERIFY2(marksIn(back) == 0 && marksIn(kept) == 0, k.part);
            }
            if (tracking) {
                // Next and Previous Change and the list reach each of them, and all four stories' changes are counted.
                QVERIFY(documentRevisionCount(*open(saved)) >= 12);
            }
        }
    }

    void aNoteMadeWithTrackingOnIsOneInsertedChangeOfTheReferenceAndTheNote()
    {
        for (const bool endnote : {false, true}) {
            const char *refTag = endnote ? "endnoteReference" : "footnoteReference";
            const char *part = endnote ? "/word/endnotes.xml" : "/word/footnotes.xml";
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocx(para(run("alpha beta")))), QString());
            WriteDoc *doc = w.document();
            doc->setReviewer(QStringLiteral("Zed"), QString());
            const QByteArray plain = savedByWindow(w);
            doc->setTrackChanges(true);
            QTextCursor c(doc->story());
            c.setPosition(5);
            w.view()->setCursor(c);
            QSignalSpy said(doc, &WriteDoc::untrackedChange);
            w.act(QString::fromLatin1(endnote ? "refs.endnote" : "refs.footnote"))->trigger();
            QCOMPARE(said.count(), 0);
            // One Undo takes the reference and the note back, and Redo puts them both again (the caret is put in the note again by the command).
            QVERIFY(doc->undo());
            QVERIFY2(!documentXml(savedByWindow(w)).contains(refTag), "one undo");
            QVERIFY(doc->redo());
            QVERIFY2(documentXml(savedByWindow(w)).contains(refTag), "redo");
            QVERIFY(!doc->canRedo());
            QVERIFY(doc->undo());
            w.view()->setCursor(c);
            w.act(QString::fromLatin1(endnote ? "refs.endnote" : "refs.footnote"))->trigger();
            {
                // Made and nothing typed yet: the note's own start (its number and the blank) is inserted, so the list has the reference and the note.
                const QByteArray first = savedByWindow(w);
                QCOMPARE(count(partXml(first, part), "<w:ins "), 1);
                QCOMPARE(documentRevisionCount(*open(first)), 2);
            }
            // The caret is in the note: the words typed there join the insertion.
            QTextCursor inNote = w.view()->cursor();
            insertText(*doc, inNote, QStringLiteral("Typed"));
            {
                const QString problem = inSessionProblem(*doc, 2, endnote ? 1 : 2);   // (the reference and the note, before any save: an endnote's words are in the text's own story)
                QVERIFY2(problem.isEmpty(), qPrintable(problem));
            }
            const QByteArray saved = savedByWindow(w);
            const QByteArray body = documentXml(saved), notes = partXml(saved, part);
            QVERIFY2(body.contains("<w:ins ") && body.contains(refTag), body.constData());
            QVERIFY2(QRegularExpression(QStringLiteral("<w:ins [^>]*><w:r>(?:<w:rPr>.*?</w:rPr>)?<w:%1 ").arg(QString::fromLatin1(refTag))).match(QString::fromUtf8(body)).hasMatch(), body.constData());
            QVERIFY2(wordsOfPart(notes).contains(QStringLiteral("Typed")) && count(notes, "<w:ins ") == 1, notes.constData());
            QCOMPARE(documentRevisionCount(*open(saved)), 2);   // (the reference in the text, and the note)
            QVERIFY(marksInEveryPart(saved) >= 2);
            // Reject All: no reference and no note in the file; Accept All: both, with no mark.
            auto rejected = open(saved), accepted = open(saved);
            QVERIFY(rejected && accepted);
            const int rejectedCount = rejectAll(*rejected), acceptedCount = acceptAll(*accepted);
            QVERIFY2(rejectedCount >= 1 && acceptedCount >= 2, qPrintable(QString::number(rejectedCount) + " " + QString::number(acceptedCount)));
            const QByteArray back = rejected->toDocx(), kept = accepted->toDocx();
            QVERIFY2(!documentXml(back).contains(refTag) && !wordsOfPart(partXml(back, part)).contains(QStringLiteral("Typed")), documentXml(back).constData());
            QVERIFY2(documentXml(kept).contains(refTag) && wordsOfPart(partXml(kept, part)).contains(QStringLiteral("Typed")) && marksInEveryPart(kept) == 0, documentXml(kept).constData());
            QCOMPARE(wordsOfPart(documentXml(back)), wordsOfPart(documentXml(plain)));
        }
    }

    void deletingANoteTheReviewerMadeRemovesItAndDeletingAnotherPersonsMarksTheReferenceAndTheNote()
    {
        for (const bool endnote : {false, true}) {
            const char *refTag = endnote ? "endnoteReference" : "footnoteReference";
            const char *part = endnote ? "/word/endnotes.xml" : "/word/footnotes.xml";
            // Own: made and then deleted by the same person: gone, no mark anywhere.
            {
                WriteWindow w;
                w.setNotifier([](const QString &, const QString &) {});
                w.show();
                w.setDocument(open(makeDocx(para(run("alpha beta")))), QString());
                WriteDoc *doc = w.document();
                doc->setReviewer(QStringLiteral("Zed"), QString());
                doc->setTrackChanges(true);
                QTextCursor c(doc->story());
                c.setPosition(5);
                w.view()->setCursor(c);
                w.act(QString::fromLatin1(endnote ? "refs.endnote" : "refs.footnote"))->trigger();
                // (The reference is the one object character in the first paragraph: from after "alpha" with its piece before it.)
                QTextCursor all(doc->story());
                all.setPosition(0);
                all.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
                const QString was = all.selectedText();
                QVERIFY(was.contains(QChar::ObjectReplacementCharacter));
                QTextCursor del(doc->story());
                del.setPosition(0);
                del.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
                removeSelection(*doc, del);   // (the whole paragraph's words, the note's reference among them: own insertions go, the rest is marked)
                const QByteArray saved = savedByWindow(w);
                QVERIFY2(!documentXml(saved).contains(refTag), documentXml(saved).constData());
                QVERIFY2(!wordsOfPart(partXml(saved, part)).contains(QStringLiteral("Typed")), "no note");
                QCOMPARE(count(partXml(saved, part), "<w:ins "), 0);
            }
            // Another person's note: the reference is marked deleted and so are the note's words; Reject All gives both back, Accept All takes both out.
            {
                StoryParts parts;
                parts.footnote = para(run("note words"));
                parts.endnote = para(run("endn words"));
                WriteWindow w;
                w.setNotifier([](const QString &, const QString &) {});
                w.show();
                w.setDocument(open(makeDocxWithStories(parts)), QString());
                WriteDoc *doc = w.document();
                doc->setReviewer(QStringLiteral("Zed"), QString());
                doc->setTrackChanges(true);
                const QByteArray plain = savedByWindow(w);
                QTextDocument *story = doc->story();
                int refAt = -1;
                for (QTextBlock b = story->begin(); b.isValid() && refAt < 0; b = b.next())
                    for (const int at : endnote ? doc->endnoteReferences(2) : doc->footnoteReferences(2)) refAt = refAt < 0 ? at : refAt;
                QVERIFY(refAt >= 0);
                QTextCursor del(story);
                del.setPosition(refAt);
                del.setPosition(refAt + 1, QTextCursor::KeepAnchor);
                removeSelection(*doc, del);
                {
                    const QString problem = inSessionProblem(*doc, 2, endnote ? 1 : 2);   // (the reference and the note's words, before any save)
                    QVERIFY2(problem.isEmpty(), qPrintable(problem));
                }
                const QByteArray saved = savedByWindow(w);
                QVERIFY2(QRegularExpression(QStringLiteral("<w:del [^>]*><w:r>(?:<w:rPr>.*?</w:rPr>)?<w:%1 ").arg(QString::fromLatin1(refTag))).match(QString::fromUtf8(documentXml(saved))).hasMatch(), documentXml(saved).constData());
                const QByteArray notes = partXml(saved, part);
                QVERIFY2(count(notes, "<w:del ") >= 1 && notes.contains("<w:delText") && wordsOfPart(notes).isEmpty(), notes.constData());
                auto rejected = open(saved), accepted = open(saved);
                QVERIFY(rejected && accepted);
                QVERIFY(rejectAll(*rejected) >= 1);
                QVERIFY(acceptAll(*accepted) >= 1);
                QVERIFY2(partXml(rejected->toDocx(), part) == partXml(plain, part) || wordsOfPart(partXml(rejected->toDocx(), part)) == wordsOfPart(partXml(plain, part)), partXml(rejected->toDocx(), part).constData());
                QVERIFY(documentXml(rejected->toDocx()).contains(refTag));
                QVERIFY2(marksInEveryPart(rejected->toDocx()) == 0 && marksInEveryPart(accepted->toDocx()) == 0, qPrintable(QString::fromUtf8(partXml(rejected->toDocx(), part) + "|" + documentXml(rejected->toDocx()) + "|" + partXml(accepted->toDocx(), part))));
                QVERIFY2(!documentXml(accepted->toDocx()).contains(refTag) && !wordsOfPart(partXml(accepted->toDocx(), part)).contains(QStringLiteral("words")), "accepted: the note is gone");
            }
        }
    }

    void replaceAllWithTrackingOnIsRecordedInTheHeaderAndTheNoteToo()
    {
        StoryParts parts;
        parts.body = para(run("a cat sat"));
        parts.header = para(run("cat head"));
        parts.footnote = para(run("cat note"));
        for (const bool tracking : {true, false}) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(900, 700);
            w.show();
            w.setDocument(open(makeDocxWithStories(parts)), QString());
            w.document()->setTrackChanges(tracking);
            QSignalSpy said(w.document(), &WriteDoc::untrackedChange);
            w.showFindPane();
            WriteFindPane *pane = w.findPane();
            pane->findBox()->setText(QStringLiteral("cat"));
            pane->replaceBox()->setText(QStringLiteral("dog"));
            pane->replaceAll();
            QCOMPARE(said.count(), 0);
            if (tracking) {
                const QString problem = inSessionProblem(*w.document(), 6, 3);
                QVERIFY2(problem.isEmpty(), qPrintable(problem));
            }
            const QByteArray saved = savedByWindow(w);
            for (const char *name : {"/word/header1.xml", "/word/footnotes.xml", "/word/document.xml"}) {
                const QByteArray x = partXml(saved, name);
                QVERIFY2(tracking ? (x.contains("<w:ins ") && x.contains("<w:del ") && x.contains("<w:delText")) : (!x.contains("<w:ins ") && !x.contains("cat")), name);
            }
            if (!tracking) continue;
            auto rejected = open(saved), accepted = open(saved);
            QVERIFY(rejected && accepted);
            QVERIFY(rejectAll(*rejected) >= 3);
            QVERIFY(acceptAll(*accepted) >= 3);
            QCOMPARE(wordsOfPart(partXml(rejected->toDocx(), "/word/header1.xml")), QStringLiteral("cat head"));
            QCOMPARE(wordsOfPart(partXml(accepted->toDocx(), "/word/header1.xml")), QStringLiteral("dog head"));
            QCOMPARE(wordsOfPart(partXml(rejected->toDocx(), "/word/footnotes.xml")), QStringLiteral("cat note"));
            QCOMPARE(wordsOfPart(partXml(accepted->toDocx(), "/word/footnotes.xml")), QStringLiteral("dog note"));
            QVERIFY(w.document()->undo());   // (one step takes back every story)
            QVERIFY2(wordsOfPart(partXml(savedByWindow(w), "/word/header1.xml")) == QStringLiteral("cat head"), "undo");
        }
    }

    // A header made with Track Changes on (none existed): the words typed in it are an inserted change; Reject All leaves the header empty, which looks as it did.
    void aHeaderOrFooterCreatedWithTrackingOnRecordsTheWordsTypedInIt()
    {
        for (const bool footer : {false, true}) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocx(para(run("body text")))), QString());
            WriteDoc *doc = w.document();
            doc->setReviewer(QStringLiteral("Zed"), QString());
            doc->setTrackChanges(true);
            w.statusBar()->clearMessage();
            w.act(QString::fromLatin1(footer ? "insert.footer" : "insert.header"))->trigger();
            QVERIFY(w.statusBar()->currentMessage() != untrackedNoticeText());   // (it is not a change that goes unrecorded: the words typed are recorded)
            QCOMPARE(marksInEveryPart(savedByWindow(w)), 0);   // (nothing marks a header that is made and left empty)
            QTextCursor c = w.view()->cursor();
            QVERIFY(doc->isSideStory(c.document()) || doc->isPendingHeaderFooter(c.document()));
            insertText(*doc, c, QStringLiteral("Title"));
            const char *name = footer ? "/word/footer1.xml" : "/word/header1.xml";
            {
                const QString problem = inSessionProblem(*doc, 1, 1);   // (the new header's words, before any save)
                QVERIFY2(problem.isEmpty(), qPrintable(problem));
            }
            const QByteArray saved = savedByWindow(w);
            const QByteArray x = partXml(saved, name);
            QVERIFY2(wordsOfPart(x) == QStringLiteral("Title") && count(x, "<w:ins ") == 1, x.constData());   // (only the words are marked: nothing marks the new header itself)
            auto rejected = open(saved);
            QVERIFY(rejected);
            QCOMPARE(rejectAll(*rejected), 1);
            QVERIFY(wordsOfPart(partXml(rejected->toDocx(), name)).isEmpty() && marksInEveryPart(rejected->toDocx()) == 0);
            QVERIFY(!partXml(rejected->toDocx(), name).isEmpty());   // (the header stays, empty)
            auto accepted = open(saved);
            QCOMPARE(acceptAll(*accepted), 1);
            QCOMPARE(wordsOfPart(partXml(accepted->toDocx(), name)), QStringLiteral("Title"));
            QVERIFY(marksInEveryPart(accepted->toDocx()) == 0);
        }
    }

    // How the notes and the references to them pair up in a saved package: "" when every reference cites one note, every note is cited by one reference, and no Id is used twice.
    static QString notePairing(const QByteArray &zip)
    {
        QString problem;
        for (const bool endnote : {false, true}) {
            const QString kind = QLatin1String(endnote ? "endnote" : "footnote");
            QStringList refs, notes;
            const QString body = QString::fromUtf8(documentXml(zip));
            for (auto m = QRegularExpression(QStringLiteral("<w:%1Reference [^>]*w:id=\"(\\d+)\"").arg(kind)).globalMatch(body); m.hasNext();) refs << m.next().captured(1);
            const QString part = QString::fromUtf8(partXml(zip, endnote ? "/word/endnotes.xml" : "/word/footnotes.xml"));
            for (auto m = QRegularExpression(QStringLiteral("<w:%1 ([^>]*)>").arg(kind)).globalMatch(part); m.hasNext();) {
                const QString attrs = m.next().captured(1);
                if (attrs.contains(QLatin1String("w:type="))) continue;   // (the separators)
                const auto id = QRegularExpression(QStringLiteral("w:id=\"(\\d+)\"")).match(attrs);
                if (id.hasMatch()) notes << id.captured(1);
            }
            QStringList a = refs, b = notes;
            a.sort();
            b.sort();
            if (a != b || a.removeDuplicates() != 0 || b.removeDuplicates() != 0) problem += kind + QStringLiteral(" references [") + refs.join(QLatin1Char(',')) + QStringLiteral("] notes [") + notes.join(QLatin1Char(',')) + QStringLiteral("] ");
        }
        return problem;
    }
    static int referencesOf(const QByteArray &zip, bool endnote) { return count(documentXml(zip), endnote ? "<w:endnoteReference " : "<w:footnoteReference "); }
    static QString packageProblem(const QByteArray &zip)
    {
        QVector<int> ids = revisionIdsInEveryPart(zip);
        std::sort(ids.begin(), ids.end());
        QString problem = notePairing(zip);
        if (std::adjacent_find(ids.begin(), ids.end()) != ids.end()) problem += QStringLiteral("a revision id repeats ");
        return problem;
    }

    // A note's reference cut or copied with its tracked words and pasted elsewhere, with Track Changes on: a new note that is a clean copy, recorded as one insertion with Ids of its own.
    void aPastedNoteReferenceGetsANewCleanNoteRecordedAsOneInsertionAndTheFileStaysWhole()
    {
        for (const bool endnote : {false, true})
            for (const bool own : {true, false})
                for (const bool cut : {true, false}) {
                    const QString label = QStringLiteral("%1 %2 %3").arg(endnote ? "endnote" : "footnote", own ? "own" : "other's", cut ? "cut" : "copy");
                    WriteWindow w;
                    w.setNotifier([](const QString &, const QString &) {});
                    w.show();
                    if (own) {
                        w.setDocument(open(makeDocx(para(run("alpha beta")) + para(run("second")))), QString());
                    } else {
                        StoryParts parts;
                        (endnote ? parts.endnote : parts.footnote) = para(inserted(35, "noteIn ") + deleted(36, "noteOut"));
                        w.setDocument(open(makeDocxWithStories(parts)), QString());
                    }
                    WriteDoc *doc = w.document();
                    doc->setReviewer(QStringLiteral("Zed"), QString());
                    doc->setTrackChanges(true);
                    if (own) {
                        QTextCursor c(doc->story());
                        c.setPosition(5);
                        w.view()->setCursor(c);
                        w.act(QString::fromLatin1(endnote ? "refs.endnote" : "refs.footnote"))->trigger();
                        QTextCursor inNote = w.view()->cursor();
                        insertText(*doc, inNote, QStringLiteral("Typed"));
                    }
                    int refAt = -1;
                    for (int id = 1; id < 8 && refAt < 0; ++id) {
                        const QVector<int> at = endnote ? doc->endnoteReferences(id) : doc->footnoteReferences(id);
                        if (!at.isEmpty()) refAt = at.first();
                    }
                    QVERIFY2(refAt >= 0, qPrintable(label));
                    QVERIFY2(packageProblem(savedByWindow(w)).isEmpty(), qPrintable(label + " before"));
                    QTextCursor pick(doc->story());
                    pick.setPosition(refAt);
                    pick.setPosition(refAt + 1, QTextCursor::KeepAnchor);
                    w.view()->setCursor(pick);
                    QTRY_VERIFY2(w.act(cut ? "edit.cut" : "edit.copy")->isEnabled(), qPrintable(label));
                    w.act(QString::fromLatin1(cut ? "edit.cut" : "edit.copy"))->trigger();
                    QTextCursor to(doc->story());
                    to.setPosition(0);
                    w.view()->setCursor(to);
                    QTRY_VERIFY2(w.act("edit.paste")->isEnabled(), qPrintable(label));
                    w.act("edit.paste")->trigger();
                    const QByteArray saved = savedByWindow(w);
                    QVERIFY2(packageProblem(saved).isEmpty(), qPrintable(label + " after the paste: " + packageProblem(saved)));
                    QVERIFY2(referencesOf(saved, endnote) == (cut && own ? 1 : 2), qPrintable(label + " references " + QString::number(referencesOf(saved, endnote)) + " " + QString::fromUtf8(documentXml(saved))));
                    {
                        // The pasted reference and the new note are each marked inserted, with Ids of their own (the cut one, if it was someone else's, is marked deleted: two more).
                        const QByteArray notes = partXml(saved, endnote ? "/word/endnotes.xml" : "/word/footnotes.xml");
                        const QByteArray body = documentXml(saved);
                        QVERIFY2(count(body, "<w:ins ") >= 1 && count(notes, "<w:ins ") >= 1, qPrintable(label + " body: " + QString::fromUtf8(body) + " notes: " + QString::fromUtf8(notes)));
                    }
                    // One Undo takes the paste back whole, and Redo puts it again: the file is whole each time.
                    QVERIFY2(doc->undo(), qPrintable(label));
                    QVERIFY2(packageProblem(savedByWindow(w)).isEmpty(), qPrintable(label + " after undo: " + packageProblem(savedByWindow(w))));
                    QVERIFY2(doc->redo(), qPrintable(label));
                    QVERIFY2(packageProblem(savedByWindow(w)).isEmpty(), qPrintable(label + " after redo: " + packageProblem(savedByWindow(w))));
                    // Accept All and Reject All, saved and opened.
                    for (const bool accept : {true, false}) {
                        auto reopened = open(saved);
                        QVERIFY(reopened);
                        QVERIFY2(accept ? acceptAll(*reopened) > 0 : rejectAll(*reopened) > 0, qPrintable(label));
                        const QByteArray done = reopened->toDocx();
                        QVERIFY2(packageProblem(done).isEmpty(), qPrintable(label + (accept ? " accepted: " : " rejected: ") + packageProblem(done)));
                        QCOMPARE(marksInEveryPart(done), 0);
                        const int refs = referencesOf(done, endnote);
                        const QString words = wordsOfPart(partXml(done, endnote ? "/word/endnotes.xml" : "/word/footnotes.xml"));
                        if (accept) {
                            QVERIFY2(refs == (cut ? 1 : 2) && !words.contains(QLatin1String("noteOut")), qPrintable(label + " accepted: " + QString::number(refs) + " " + words));
                            QVERIFY2(words.contains(QLatin1String(own ? "Typed" : "noteIn")), qPrintable(label + " accepted: " + words));
                        } else {
                            QVERIFY2(refs == (own ? 0 : 1), qPrintable(label + " rejected: " + QString::number(refs) + " " + words));
                        }
                        auto again = open(done);
                        QVERIFY(again && packageProblem(again->toDocx()).isEmpty());   // (the settled file opens and is whole)
                    }
                    {   // (the pane lists the words of a pasted endnote in the session too, before any save)
                        const QString problem = inSessionProblem(*doc, 2, 1);
                        QVERIFY2(problem.isEmpty(), qPrintable(label + " in session: " + problem));
                    }
                }
    }

    // ---------------------------------------------------------------- the second fix list: many notes at once
    // A document of `n` notes of one kind, `perPara` references to a paragraph, then a tail paragraph. Note i says "W" and its number in three digits, a colon, `filler` letters, and `lastExtra` more in the last note.
    static QString manyNoteText(int i, int filler) { return QStringLiteral("W%1:").arg(i, 3, 10, QLatin1Char('0')) + QString(filler, QLatin1Char('x')); }
    static QByteArray manyNotesDoc(int n, bool endnote, int filler, int lastExtra = 0, int perPara = 10, const QByteArray &noteXml = QByteArray())
    {
        const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
        const QString type = QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.");
        const QByteArray ns = QByteArray(kNs);
        const QByteArray tag = endnote ? "endnote" : "footnote";
        QByteArray body, notes;
        for (int i = 1; i <= n; i += perPara) {
            QByteArray c = run("alpha ");
            for (int j = i; j < std::min(n + 1, i + perPara); ++j)
                c += "<w:r><w:rPr><w:rStyle w:val=\"" + QByteArray(endnote ? "EndnoteReference" : "FootnoteReference") + "\"/></w:rPr><w:" + tag + "Reference w:id=\"" + QByteArray::number(j) + "\"/></w:r>" + run(" beta ");
            body += para(c);
        }
        body += para(run("tail paragraph")) + "<w:sectPr/>";
        for (int i = 1; i <= n; ++i) notes += "<w:" + tag + " w:id=\"" + QByteArray::number(i) + "\">" + (!noteXml.isEmpty() ? noteXml : para(run((manyNoteText(i, filler) + QString(i == n ? lastExtra : 0, QLatin1Char('y'))).toLatin1().constData()))) + "</w:" + tag + ">";
        office::PackageWriter w;
        w.addPart(QStringLiteral("/word/document.xml"), xml("<w:document " + ns + "><w:body>" + body + "</w:body></w:document>"), type + QStringLiteral("document.main+xml"));
        w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
        const QString nm = endnote ? QStringLiteral("endnotes") : QStringLiteral("footnotes");
        w.addPart(QStringLiteral("/word/%1.xml").arg(nm), xml("<w:" + nm.toUtf8() + " " + ns + ">" + notes + "</w:" + nm.toUtf8() + ">"), type + nm + QStringLiteral("+xml"));
        w.addRelationship(QStringLiteral("/word/document.xml"), rel + nm, QStringLiteral("/word/%1.xml").arg(nm));
        return w.finish();
    }
    // The words of the notes the references that stand cite (a reference the reviewer deleted does not stand), in the order of the references; the session's own, before any save.
    static QStringList sessionNoteWords(WriteDoc &doc, bool endnote, int mostId)
    {
        QMap<int, QString> byPlace;
        for (int id = 1; id <= mostId; ++id)
            for (const int at : endnote ? doc.endnoteReferences(id) : doc.footnoteReferences(id)) {
                if (revisionLookAt(doc.story()->findBlock(at), at).deleted) continue;
                QString words;
                for (const office::wml::Block &b : doc.noteContentForCopy(id, endnote))
                    for (const office::wml::Inline &in : b.para.content) words += in.text;
                byPlace.insert(at, words);
            }
        return byPlace.values();
    }
    // The same from a saved package: the notes cited by the references that are not inside a deletion.
    static QStringList savedNoteWords(const QByteArray &zip, bool endnote)
    {
        QString body = QString::fromUtf8(documentXml(zip));
        body.remove(QRegularExpression(QStringLiteral("<w:del\\b[^>]*[^/]>.*?</w:del>"), QRegularExpression::DotMatchesEverythingOption));
        const QString kind = QLatin1String(endnote ? "endnote" : "footnote");
        const QString part = QString::fromUtf8(partXml(zip, endnote ? "/word/endnotes.xml" : "/word/footnotes.xml"));
        QHash<int, QString> words;
        for (auto m = QRegularExpression(QStringLiteral("<w:%1 [^>]*w:id=\"(\\d+)\"[^>]*>(.*?)</w:%1>").arg(kind), QRegularExpression::DotMatchesEverythingOption).globalMatch(part); m.hasNext();) {
            const auto one = m.next();
            words.insert(one.captured(1).toInt(), wordsOfPart(one.captured(2).toUtf8()));
        }
        QStringList out;
        for (auto m = QRegularExpression(QStringLiteral("<w:%1Reference [^>]*w:id=\"(\\d+)\"").arg(kind)).globalMatch(body); m.hasNext();) out << words.value(m.next().captured(1).toInt());
        return out;
    }
    static QStringList manyExpected(int n, int filler, int lastExtra = 0)
    {
        QStringList out;
        for (int i = 1; i <= n; ++i) out << manyNoteText(i, filler) + QString(i == n ? lastExtra : 0, QLatin1Char('y'));
        return out;
    }
    // A tracked or untracked cut of 65 or more references pastes every one of the notes with its own words (the 65th and later ones were pasted empty).
    void aCutOfManyNotesPastesEveryNotesWords_data()
    {
        QTest::addColumn<bool>("endnote");
        QTest::addColumn<bool>("tracking");
        QTest::newRow("footnotes tracked") << false << true;
        QTest::newRow("footnotes untracked") << false << false;
        QTest::newRow("endnotes tracked") << true << true;
        QTest::newRow("endnotes untracked") << true << false;
    }
    void aCutOfManyNotesPastesEveryNotesWords()
    {
        QFETCH(bool, endnote);
        QFETCH(bool, tracking);
        const int n = 70;
        const QStringList expected = manyExpected(n, 30);
        ManyNotesWindow m(manyNotesDoc(n, endnote, 30), n, tracking);
        m.cutAndPasteAfter();
        // In the session, before any save.
        QCOMPARE(sessionNoteWords(*m.doc, endnote, 3 * n), expected);
        const QByteArray saved = savedByWindow(m.w);
        QCOMPARE(packageProblem(saved), QString());
        QCOMPARE(savedNoteWords(saved, endnote), expected);
        auto reopened = open(saved);
        QVERIFY(reopened);
        QCOMPARE(sessionNoteWords(*reopened, endnote, 3 * n), expected);
    }

    // The most a copy keeps is a total of characters over all the notes; a selection at it is copied whole, and one character over it is refused with a notice and nothing cut. Each part is its
    // own function (each builds windows of eighty notes at the limit).
    static int noteCharactersAtBare(bool endnote, int n)
    {
        int bare = 0;
        ManyNotesWindow m(manyNotesDoc(n, endnote, 0), n, false);
        m.selectReferences();
        const Clip clip = copySelection(*m.doc, m.w.view()->cursor());
        if (clip.notesTooLarge) return -1;
        for (const QVector<office::wml::Block> &blocks : clip.notes)
            for (const office::wml::Block &b : blocks)
                for (const office::wml::Inline &in : b.para.content) bare += int(in.text.size() + in.display.size());
        return bare;
    }
    void cutAtTheLimitIsKeptWhole(bool endnote, bool tracking)
    {
        const int n = 80;
        // What the 80 notes come to with no filler (the notes' own overhead), to fill them up to the limit exactly.
        const int bare = noteCharactersAtBare(endnote, n);
        QVERIFY2(bare > 0 && (kMostCopiedNoteChars - bare) % n == 0, qPrintable(QString::number(bare)));
        const int filler = (kMostCopiedNoteChars - bare) / n;
        const QStringList expected = manyExpected(n, filler);
        ManyNotesWindow m(manyNotesDoc(n, endnote, filler), n, tracking);
        m.cutAndPasteAfter();
        QCOMPARE(sessionNoteWords(*m.doc, endnote, 3 * n), expected);
        const QByteArray saved = savedByWindow(m.w);
        QCOMPARE(packageProblem(saved), QString());
        QCOMPARE(savedNoteWords(saved, endnote), expected);
        QCOMPARE(sessionNoteWords(*open(saved), endnote, 3 * n), expected);
    }
    void aCutOfFootnotesAtTheLimitIsKeptWholeTracked() { cutAtTheLimitIsKeptWhole(false, true); }
    void aCutOfFootnotesAtTheLimitIsKeptWholeUntracked() { cutAtTheLimitIsKeptWhole(false, false); }
    void aCutOfEndnotesAtTheLimitIsKeptWholeTracked() { cutAtTheLimitIsKeptWhole(true, true); }
    void aCutOfEndnotesAtTheLimitIsKeptWholeUntracked() { cutAtTheLimitIsKeptWhole(true, false); }
    void oneCharacterOverTheLimitRefusesTheCommand(const char *command, bool endnote, bool tracking)
    {
        const int n = 80;
        const int bare = noteCharactersAtBare(endnote, n);
        QVERIFY2(bare > 0 && (kMostCopiedNoteChars - bare) % n == 0, qPrintable(QString::number(bare)));
        const int filler = (kMostCopiedNoteChars - bare) / n;
        const QStringList expected = manyExpected(n, filler, 1);
        ManyNotesWindow m(manyNotesDoc(n, endnote, filler, 1), n, tracking);
        const QString before = m.doc->story()->toPlainText();
        const QByteArray savedBefore = savedByWindow(m.w);
        QApplication::clipboard()->setText(QStringLiteral("kept on the clipboard"));
        QSignalSpy said(m.w.view(), &PageView::notice);
        m.selectReferences();
        QTRY_VERIFY(m.w.act(command)->isEnabled());
        m.w.act(command)->trigger();
        QCOMPARE(said.size(), 1);
        QVERIFY2(said.first().first().toString().contains(QLatin1String("too long")), qPrintable(said.first().first().toString()));
        QCOMPARE(QApplication::clipboard()->text(), QStringLiteral("kept on the clipboard"));
        QCOMPARE(m.doc->story()->toPlainText(), before);
        QCOMPARE(sessionNoteWords(*m.doc, endnote, 3 * n), expected);
        QCOMPARE(savedByWindow(m.w), savedBefore);
    }
    void aCutOneCharacterOverTheNoteLimitIsRefused_data() { aCutOfManyNotesPastesEveryNotesWords_data(); }
    void aCutOneCharacterOverTheNoteLimitIsRefused()
    {
        QFETCH(bool, endnote);
        QFETCH(bool, tracking);
        oneCharacterOverTheLimitRefusesTheCommand("edit.cut", endnote, tracking);
    }
    void aCopyOneCharacterOverTheNoteLimitIsRefused_data() { aCutOfManyNotesPastesEveryNotesWords_data(); }
    void aCopyOneCharacterOverTheNoteLimitIsRefused()
    {
        QFETCH(bool, endnote);
        QFETCH(bool, tracking);
        oneCharacterOverTheLimitRefusesTheCommand("edit.copy", endnote, tracking);
    }

    // Deleted endnotes: one Accept All or Reject All settles every mark, in the session and in the saved file opened again, for one, eight, and thirty references (marks were left behind from eight on).
    void deletedEndnotesAreAllSettledByOneAcceptAllOrRejectAll_data()
    {
        QTest::addColumn<int>("n");
        QTest::addColumn<bool>("accept");
        for (const int n : {1, 8, 30}) {
            QTest::newRow(qPrintable(QStringLiteral("%1 accepted").arg(n))) << n << true;
            QTest::newRow(qPrintable(QStringLiteral("%1 rejected").arg(n))) << n << false;
        }
    }
    void deletedEndnotesAreAllSettledByOneAcceptAllOrRejectAll()
    {
        QFETCH(int, n);
        QFETCH(bool, accept);
        ManyNotesWindow m(manyNotesDoc(n, true, 5), n, true);
        m.selectReferences();
        QTRY_VERIFY(m.w.act("edit.cut")->isEnabled());
        QTest::keyClick(m.w.view(), Qt::Key_Delete);
        QVERIFY(documentRevisionCount(*m.doc) > 0);
        const QByteArray saved = savedByWindow(m.w);
        QVERIFY(marksInEveryPart(saved) >= 2 * n);   // (the reference's deletion, and each note's paragraph mark and words)
        // In the session, one pass settles all.
        QVERIFY((accept ? acceptAll(*m.doc) : rejectAll(*m.doc)) > 0);
        QCOMPARE(documentRevisionCount(*m.doc), 0);
        const QByteArray settledLive = savedByWindow(m.w);
        QCOMPARE(marksInEveryPart(settledLive), 0);
        QCOMPARE(packageProblem(settledLive), QString());
        QCOMPARE(referencesOf(settledLive, true), accept ? 0 : n);
        // In the file opened again, the same.
        auto reopened = open(saved);
        QVERIFY(reopened);
        QVERIFY((accept ? acceptAll(*reopened) : rejectAll(*reopened)) > 0);
        QCOMPARE(documentRevisionCount(*reopened), 0);
        const QByteArray settled = reopened->toDocx();
        QCOMPARE(marksInEveryPart(settled), 0);
        QCOMPARE(packageProblem(settled), QString());
        QCOMPARE(referencesOf(settled, true), accept ? 0 : n);
        if (!accept) QCOMPARE(savedNoteWords(settled, true), manyExpected(n, 5));
    }

    // Read Mode changes nothing: Bold, Italic, Cut, Paste, typing, Delete, and the Find pane's Replace All leave the text, a header, and a note as they were (Bold, Italic, and Replace used to go through).
    void readModeRefusesEveryChangeInTheTextAHeaderAndANote()
    {
        StoryParts p;
        p.body = para(run("a cat sat"));
        p.header = para(run("cat head"));
        p.footnote = para(run("cat note"));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(makeDocxWithStories(p)), QString());
        WriteDoc *doc = w.document();
        QApplication::clipboard()->setText(QStringLiteral("pasted"));
        const QByteArray before = savedByWindow(w);
        w.act("view.readMode")->trigger();
        QVERIFY(w.readMode());
        const quint64 steps = doc->nextStepSerial();
        auto attempt = [&](const QString &where) {
            for (const char *id : {"fmt.bold", "fmt.italic", "edit.cut", "edit.paste"}) {
                QAction *a = w.act(QString::fromLatin1(id));
                if (a->isEnabled()) a->trigger();
            }
            QTest::keyClicks(w.view(), QStringLiteral("Z"));
            QTest::keyClick(w.view(), Qt::Key_Delete);
            QTest::keyClick(w.view(), Qt::Key_Backspace);
            QCOMPARE(doc->nextStepSerial(), steps);
            Q_UNUSED(where)
        };
        {
            QTextCursor c(doc->story());
            c.setPosition(2);
            c.setPosition(5, QTextCursor::KeepAnchor);
            w.view()->setCursor(c);
            attempt(QStringLiteral("body"));
        }
        QVERIFY(w.view()->enterHeaderFooter(0, false));
        {
            QTextCursor c = w.view()->cursor();
            c.setPosition(0);
            c.setPosition(3, QTextCursor::KeepAnchor);
            w.view()->setCursor(c);
            attempt(QStringLiteral("header"));
        }
        w.view()->leaveHeaderFooter();
        QVERIFY(w.view()->openNoteAt(doc->footnoteReferences(2).first()));
        {
            QTextCursor c = w.view()->cursor();
            c.setPosition(c.position() + 1);
            c.setPosition(c.position() + 3, QTextCursor::KeepAnchor);
            w.view()->setCursor(c);
            attempt(QStringLiteral("note"));
        }
        w.showFindPane();
        WriteFindPane *pane = w.findPane();
        QVERIFY(pane);
        pane->findBox()->setText(QStringLiteral("cat"));
        pane->replaceBox()->setText(QStringLiteral("dog"));
        pane->replaceAll();
        QCOMPARE(doc->nextStepSerial(), steps);
        QCOMPARE(savedByWindow(w), before);
        // Leaving Read Mode gives the window back as it was, and the text can be changed again.
        w.act("view.readMode")->trigger();
        QVERIFY(!w.readMode() && !w.isReadOnly());
    }

    // Read Mode holds the text, not the file: Save writes what was typed and clears the modified mark, Save As works, and a document open for reading only is still refused its own file.
    void readModeStillSavesAndAnOrdinaryReadOnlyDocumentIsStillRefused()
    {
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("a.docx"));
        {
            QFile f(path);
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(makeDocx(para(run("hello"))));
        }
        const auto textOf = [](const QString &p) { QFile f(p); return f.open(QIODevice::ReadOnly) ? open(f.readAll())->story()->toPlainText() : QString(); };
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        QVERIFY(w.openFile(path));
        QTextCursor c(w.document()->story());
        c.setPosition(0);
        w.view()->setCursor(c);
        QTest::keyClicks(w.view(), QStringLiteral("Z"));
        QVERIFY(w.isModified());
        w.act("view.readMode")->trigger();
        QVERIFY(w.readMode());
        w.act("file.save")->trigger();
        QVERIFY(!w.isModified());
        QVERIFY2(textOf(path).startsWith(QLatin1String("Zhello")), qPrintable(textOf(path)));
        QTest::keyClicks(w.view(), QStringLiteral("Q"));
        QVERIFY(w.readMode() && w.document()->story()->toPlainText().startsWith(QLatin1String("Zhello")));
        const QString other = dir.filePath(QStringLiteral("b.docx"));
        QVERIFY(w.saveTo(other, false));
        QVERIFY(textOf(other).startsWith(QLatin1String("Zhello")));
        // A document opened for reading only, in Read Mode or not, is never written over its own file.
        for (const bool inReadMode : {false, true}) {
            WriteWindow r;
            r.setNotifier([](const QString &, const QString &) {});
            r.show();
            QVERIFY(r.openFile(path, OpenHow::ReadOnly));
            if (inReadMode) r.act("view.readMode")->trigger();
            QVERIFY(!r.saveTo(path, false));
            QVERIFY(r.saveTo(dir.filePath(QStringLiteral("c.docx")), false));
        }
    }

    // Nothing else can end Read Mode: releasing protection, turning off Always Open Read-Only, and Mark as Final are done inside it and still no change can be made; leaving gives the state they asked for.
    void readModeIsNotClearedByProtectionAlwaysReadOnlyOrMarkAsFinal_data()
    {
        QTest::addColumn<int>("how");
        QTest::newRow("protection released") << 0;
        QTest::newRow("always read-only off") << 1;
        QTest::newRow("marked final") << 2;
    }
    void readModeIsNotClearedByProtectionAlwaysReadOnlyOrMarkAsFinal()
    {
        QFETCH(int, how);
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("a.docx"));
        {
            WriteWindow a;
            a.setNotifier([](const QString &, const QString &) {});
            a.setDocument(open(makeDocx(para(run("hello")))), QString());
            if (how == 0) a.document()->setProtection(office::wml::makeDocumentProtection(QStringLiteral("readOnly"), QString()));
            QVERIFY(a.saveTo(path, false));
            if (how == 1) {
                a.setAlwaysOpenReadOnly(true);
                QVERIFY(a.saveTo(path, false));
            }
        }
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        QVERIFY(w.openFile(path));
        QCOMPARE(w.isReadOnly(), how != 2);
        w.act("view.readMode")->trigger();
        QVERIFY(w.readMode());
        const auto refused = [&] {
            const QString was = w.document()->story()->toPlainText();
            QTextCursor c(w.document()->story());
            c.setPosition(0);
            w.view()->setCursor(c);
            QTest::keyClicks(w.view(), QStringLiteral("Q"));
            return w.document()->story()->toPlainText() == was;
        };
        QVERIFY(refused());
        if (how == 0) w.document()->setProtection(std::nullopt);
        else if (how == 1) w.setAlwaysOpenReadOnly(false);
        else w.setMarkedFinal(true);
        QVERIFY(w.readMode() && w.isReadOnly());
        QVERIFY(refused());
        w.act("view.readMode")->trigger();
        QVERIFY(!w.readMode());
        QCOMPARE(w.isReadOnly(), how == 2);
        QCOMPARE(refused(), how == 2);
    }

    // The ids of the endnote references in the text and of the notes in the notes part of a saved package, each sorted.
    static void endnoteIdsOf(const QByteArray &zip, QStringList *refs, QStringList *notes)
    {
        refs->clear();
        notes->clear();
        for (auto m = QRegularExpression(QStringLiteral("<w:endnoteReference [^>]*w:id=\"(-?\\d+)\"")).globalMatch(QString::fromUtf8(documentXml(zip))); m.hasNext();) *refs << m.next().captured(1);
        for (auto m = QRegularExpression(QStringLiteral("<w:endnote w:id=\"(-?\\d+)\"")).globalMatch(QString::fromUtf8(partXml(zip, "/word/endnotes.xml"))); m.hasNext();) *notes << m.next().captured(1);
        refs->sort();
        notes->sort();
    }

    // Deleted endnotes settled one at a time (Next Change, then Accept or Reject): each step takes exactly the marks of one endnote, none is left at the end, and every reference has one note and every note one reference.
    void deletedEndnotesAreSettledOneAtATimeByAcceptOrReject_data()
    {
        QTest::addColumn<bool>("accept");
        QTest::addColumn<bool>("reopened");
        QTest::newRow("accepted in the session") << true << false;
        QTest::newRow("rejected in the session") << false << false;
        QTest::newRow("accepted after reopening") << true << true;
        QTest::newRow("rejected after reopening") << false << true;
    }
    void deletedEndnotesAreSettledOneAtATimeByAcceptOrReject()
    {
        QFETCH(bool, accept);
        QFETCH(bool, reopened);
        const int n = 8;
        ManyNotesWindow m(manyNotesDoc(n, true, 5), n, true);
        m.deleteReference(1, n);
        const QByteArray saved = savedByWindow(m.w);
        std::unique_ptr<ManyNotesWindow> again;
        if (reopened) again.reset(new ManyNotesWindow(saved, n, false));
        ManyNotesWindow &use = reopened ? *again : m;
        const int marks = marksInEveryPart(saved);
        QVERIFY(marks >= 2 * n && marks % n == 0);
        QTextCursor c(use.doc->story());
        c.setPosition(0);
        use.w.view()->setCursor(c);
        int left = marks;
        for (int step = 0; step < n; ++step) {
            if (step == 0) {
                QTRY_VERIFY(use.w.act("review.nextChange")->isEnabled());   // (the window learns of the changes a moment after they are made)
                use.w.act("review.nextChange")->trigger();   // (the first change is picked; after that, resolving one goes on to the next)
            }
            use.w.act(accept ? "review.accept" : "review.reject")->trigger();
            const QByteArray now = savedByWindow(use.w);
            const int marksNow = marksInEveryPart(now);
            QVERIFY2(left - marksNow == marks / n, qPrintable(QStringLiteral("step %1: %2 to %3 of %4").arg(step).arg(left).arg(marksNow).arg(marks)));
            left = marksNow;
            QStringList refs, notes;
            endnoteIdsOf(now, &refs, &notes);
            QCOMPARE(refs, notes);
            QCOMPARE(refs.size(), accept ? n - step - 1 : n);
            QCOMPARE(packageProblem(now), QString());
        }
        QCOMPARE(left, 0);
        QCOMPARE(documentRevisionCount(*use.doc), 0);
    }

    // Accept All Changes Shown and Reject All Changes Shown, with one reviewer chosen, settle that reviewer's deleted endnotes in one step and leave the other reviewer's marked.
    void shownDeletedEndnotesOfOneReviewerAreSettledAndTheOthersStayMarked_data()
    {
        QTest::addColumn<bool>("accept");
        QTest::newRow("accepted") << true;
        QTest::newRow("rejected") << false;
    }
    void shownDeletedEndnotesOfOneReviewerAreSettledAndTheOthersStayMarked()
    {
        QFETCH(bool, accept);
        const int n = 8;
        ManyNotesWindow m(manyNotesDoc(n, true, 5), n, true);
        m.doc->setReviewer(QStringLiteral("Zed"), QString());
        m.deleteReference(1, 4);
        m.doc->setReviewer(QStringLiteral("Amy"), QString());
        m.deleteReference(5, 8);
        const QByteArray both = savedByWindow(m.w);
        QVERIFY(count(documentXml(both), "w:author=\"Zed\"") > 0 && count(documentXml(both), "w:author=\"Amy\"") > 0);
        m.w.act("review.reviewingPane")->trigger();
        ReviewPane *pane = m.w.reviewPane();
        QVERIFY(pane);
        pane->showPage(ReviewPane::Changes);
        pane->refresh();
        const int zed = pane->personBox()->findText(QStringLiteral("Zed"));
        QVERIFY(zed >= 0);
        pane->personBox()->setCurrentIndex(zed);
        pane->refresh();
        m.w.act(accept ? "review.acceptShown" : "review.rejectShown")->trigger();
        const QByteArray now = savedByWindow(m.w);
        QCOMPARE(packageProblem(now), QString());
        int zedMarks = 0, amyMarks = 0;
        office::Package p;
        p.read(now);
        for (const QString &name : p.partNames()) {
            zedMarks += count(p.part(name), "w:author=\"Zed\"");
            amyMarks += count(p.part(name), "w:author=\"Amy\"");
        }
        QCOMPARE(zedMarks, 0);
        QVERIFY(amyMarks > 0);
        QStringList refs, notes;
        endnoteIdsOf(now, &refs, &notes);
        QCOMPARE(refs, notes);
        QCOMPARE(refs.size(), accept ? n / 2 : n);
    }

    // A tracked cut and paste of many note references does work in step with their number (it was in step with the square of it: 300 footnote references took half a minute).
    void aTrackedCutAndPasteOfManyNotesDoesWorkInStepWithTheirNumber_data()
    {
        QTest::addColumn<bool>("endnote");
        QTest::newRow("footnotes") << false;
        QTest::newRow("endnotes") << true;
    }
    void aTrackedCutAndPasteOfManyNotesDoesWorkInStepWithTheirNumber()
    {
        QFETCH(bool, endnote);
        qint64 work[2] = {0, 0};
        int index = 0;
        for (const int n : {50, 200}) {
            ManyNotesWindow m(manyNotesDoc(n, endnote, 5), n, true);
            m.selectReferences();
            QTRY_VERIFY(m.w.act("edit.cut")->isEnabled());
            const int before = int(m.doc->story()->toPlainText().count(QChar::ObjectReplacementCharacter));
            resetNoteWorkForTest();
            m.cutAndPasteAfter();
            work[index++] = noteWorkForTest();
            // (The references cut stay in the text as deleted ones, and the pasted ones are as many.)
            QVERIFY(int(m.doc->story()->toPlainText().count(QChar::ObjectReplacementCharacter)) >= before + n);
        }
        QVERIFY2(work[0] > 0 && work[1] < work[0] * 6, qPrintable(QStringLiteral("%1 then %2 for four times the references").arg(work[0]).arg(work[1])));
    }

    // A tracked cut of footnotes tells the pages their notes changed once for the whole cut, not once for each note (each told the pages to lay the footnote area out again: the work was the notes
    // times their words, a cut of 80 notes of 2,500 characters took half a minute). Counted: the times the notes changed, and the words they held each time.
    void trackedCutNoteWork(int n, int filler, int *told, qint64 *work)
    {
        ManyNotesWindow m(manyNotesDoc(n, false, filler), n, true);
        m.selectReferences();
        QTRY_VERIFY(m.w.act("edit.cut")->isEnabled());
        QSignalSpy changed(m.doc, &WriteDoc::noteChanged);
        m.w.act("edit.cut")->trigger();
        *told = int(changed.count());
        *work = qint64(*told) * n * (filler + 5);
    }
    void aTrackedCutOfManyFootnotesTellsThePagesOnceNotOncePerNote()
    {
        int told[3] = {0, 0, 0};
        qint64 few = 0, many = 0, manyLong = 0;
        trackedCutNoteWork(20, 625, &told[0], &few);
        trackedCutNoteWork(80, 625, &told[1], &many);
        trackedCutNoteWork(80, 2490, &told[2], &manyLong);
        QVERIFY2(few > 0 && many < few * 6, qPrintable(QStringLiteral("%1 then %2 for four times the notes").arg(few).arg(many)));
        QVERIFY2(told[1] >= 1 && told[1] <= 3 && told[2] >= 1 && told[2] <= 3, qPrintable(QStringLiteral("%1 and %2").arg(told[1]).arg(told[2])));
        QVERIFY(manyLong > 0);
    }
    // (And the cut is still one step: one Undo takes back every note's marks.)
    void aTrackedCutOfFootnotesIsOneUndoStep()
    {
        ManyNotesWindow m(manyNotesDoc(10, false, 40), 10, true);
        m.selectReferences();
        QTRY_VERIFY(m.w.act("edit.cut")->isEnabled());
        m.w.act("edit.cut")->trigger();
        QVERIFY(m.doc->undo());
        QCOMPARE(sessionNoteWords(*m.doc, false, 30), manyExpected(10, 40));
        QCOMPARE(count(savedByWindow(m.w).isEmpty() ? QByteArray() : partXml(savedByWindow(m.w), "/word/footnotes.xml"), "<w:del "), 0);
    }

    // A pasted note that holds a link and a simple field: with Track Changes on the insertions are inside the link and the field, never the link or the field inside an insertion (an insertion holds runs).
    static bool wrapperInsideInsertion(const QByteArray &part)
    {
        QXmlStreamReader r(part);
        QStringList open;
        while (!r.atEnd()) {
            r.readNext();
            if (r.isStartElement()) {
                const QString name = r.name().toString();
                if ((name == QLatin1String("hyperlink") || name == QLatin1String("fldSimple")) && open.contains(QLatin1String("ins"))) return true;
                open.push_back(name);
            } else if (r.isEndElement() && !open.isEmpty()) {
                open.removeLast();
            }
        }
        return false;
    }
    void aPastedNoteWithALinkAndAFieldHasItsInsertionsInsideThemAndSettlesWhole_data() { aCutOfManyNotesPastesEveryNotesWords_data(); }
    void aPastedNoteWithALinkAndAFieldHasItsInsertionsInsideThemAndSettlesWhole()
    {
        QFETCH(bool, endnote);
        QFETCH(bool, tracking);
        const QByteArray note = para("<w:r><w:rPr><w:b/></w:rPr><w:t xml:space=\"preserve\">BOLD </w:t></w:r><w:hyperlink w:anchor=\"bm1\"><w:r><w:t>LINK</w:t></w:r></w:hyperlink><w:fldSimple w:instr=\" PAGE \"><w:r><w:t>7</w:t></w:r></w:fldSimple>" + run(" tail"));
        ManyNotesWindow m(manyNotesDoc(2, endnote, 0, 0, 2, note), 2, tracking);
        m.cutAndPasteAfter();
        const QByteArray saved = savedByWindow(m.w);
        const QByteArray part = partXml(saved, endnote ? "/word/endnotes.xml" : "/word/footnotes.xml");
        QVERIFY2(!wrapperInsideInsertion(part), qPrintable(QString::fromUtf8(part).simplified().remove(QRegularExpression(QStringLiteral(" w:(author|date|id)=\"[^\"]*\"")))));
        QCOMPARE(count(part, "<w:hyperlink"), tracking ? 4 : 2);   // (with Track Changes on, the cut notes stay as deleted ones)
        QCOMPARE(count(part, "<w:fldSimple") + count(part, "w:fldCharType=\"begin\""), tracking ? 4 : 2);   // (a pasted simple field is the runs of a complex one while it is inside an insertion)
        QCOMPARE(packageProblem(saved), QString());
        if (tracking) QVERIFY(count(part, "<w:ins ") >= 4);
        for (const bool accept : {true, false}) {
            auto reopened = open(saved);
            QVERIFY(reopened);
            if (tracking) QVERIFY((accept ? acceptAll(*reopened) : rejectAll(*reopened)) > 0);
            const QByteArray done = reopened->toDocx();
            QCOMPARE(marksInEveryPart(done), 0);
            QCOMPARE(packageProblem(done), QString());
            const QByteArray settled = partXml(done, endnote ? "/word/endnotes.xml" : "/word/footnotes.xml");
            QCOMPARE(count(settled, "<w:hyperlink"), 2);   // (the notes that stand keep their link and field, and the words)
            QCOMPARE(count(settled, "<w:fldSimple") + count(settled, "w:fldCharType=\"begin\""), 2);
            QVERIFY(wordsOfPart(settled).contains(QLatin1String("LINK")));
        }
    }

    // A note deleted with its reference is two changes in the list (as the reference program lists them): the reference, and the note's words (and its paragraph mark with them).
    void aDeletedFootnotesWordsAreListedBesideItsReference()
    {
        int listed[2] = {0, 0};
        for (const bool endnote : {false}) {   // (an endnote's words are not in the text's story once its reference is deleted: see the report)
            StoryParts parts;
            parts.body = para(run("body"));
            (endnote ? parts.endnote : parts.footnote) = para(run(" Note text"));
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocxWithStories(parts)), QString());
            WriteDoc *doc = w.document();
            QVERIFY(doc);
            doc->setReviewer(QStringLiteral("Zed"), QString());
            doc->setTrackChanges(true);
            const QVector<int> at = endnote ? doc->endnoteReferences(2) : doc->footnoteReferences(2);
            QVERIFY(!at.isEmpty());
            QTextCursor del(doc->story());
            del.setPosition(at.first());
            del.setPosition(at.first() + 1, QTextCursor::KeepAnchor);
            removeSelection(*doc, del);
            const QVector<StoryRevision> all = documentRevisions(*doc);
            QStringList what;
            for (const StoryRevision &r : all) what << QStringLiteral("%1@%2[%3-%4]").arg(r.revision.kind).arg(r.story == doc->story() ? QStringLiteral("text") : QStringLiteral("note")).arg(r.revision.from).arg(r.revision.to);
            // The reference, and the note's words as a deletion of their own (the paragraph's mark with them).
            bool words = false;
            for (const StoryRevision &r : all) {
                QTextCursor c(r.story);
                c.setPosition(r.revision.from);
                c.setPosition(std::min(r.revision.to + 1, r.story->characterCount() - 1), QTextCursor::KeepAnchor);
                words = words || (r.revision.isDeletion() && c.selectedText().contains(QLatin1String("Note text")));
            }
            QVERIFY2(words && all.size() >= 2 && documentRevisionCount(*doc) == all.size(), qPrintable(QLatin1String(endnote ? "endnote " : "footnote ") + what.join(QLatin1Char(' '))));
            listed[endnote] = int(all.size());
            QString problem = inSessionProblem(*doc, 2, endnote ? 1 : 2);
            QVERIFY2(problem.isEmpty(), qPrintable(problem));
        }
        QVERIFY(listed[0] >= 2);
    }

    // Three pages; the first page, the even pages, and the other pages each have a header of their own (parts header1: ordinary, header2: first, header3: even).
    static QByteArray makeDocxWithThreeHeaders()
    {
        const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
        const QString type = QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.");
        const QByteArray ns = QByteArray(kNs);
        office::PackageWriter w;
        const QByteArray brk = "<w:p><w:r><w:br w:type=\"page\"/></w:r></w:p>";
        const QByteArray body = para(run("one")) + brk + para(run("two")) + brk + para(run("three")) +
                                "<w:sectPr><w:headerReference w:type=\"default\" r:id=\"rIdH1\"/><w:headerReference w:type=\"first\" r:id=\"rIdH2\"/><w:headerReference w:type=\"even\" r:id=\"rIdH3\"/><w:titlePg/></w:sectPr>";
        w.addPart(QStringLiteral("/word/document.xml"), xml("<w:document " + ns + "><w:body>" + body + "</w:body></w:document>"), type + QStringLiteral("document.main+xml"));
        w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
        const char *const words[] = {"ordinary", "firstpage", "evenpage"};
        for (int i = 0; i < 3; ++i) {
            const QString name = QStringLiteral("/word/header%1.xml").arg(i + 1);
            w.addPart(name, xml("<w:hdr " + ns + ">" + para(run(words[i])) + "</w:hdr>"), type + QStringLiteral("header+xml"));
            w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdH%1").arg(i + 1), rel + QStringLiteral("header"), name);
        }
        w.addPart(QStringLiteral("/word/settings.xml"), xml("<w:settings " + ns + "><w:evenAndOddHeaders/></w:settings>"), type + QStringLiteral("settings+xml"));
        w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("settings"), QStringLiteral("/word/settings.xml"));
        return w.finish();
    }

    // With a different first page and different odd and even pages, an edit of the header of each kind of page is recorded once, in the part of that header and no other.
    void anEditOfTheFirstPageHeaderAndTheEvenPageHeaderIsRecordedOnceInItsOwnPart()
    {
        for (const bool tracking : {true, false}) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.resize(900, 700);
            w.show();
            w.setDocument(open(makeDocxWithThreeHeaders()), QString());
            WriteDoc *doc = w.document();
            QVERIFY(doc && doc->differentOddEven() && doc->differentFirstPage(0));
            doc->setReviewer(QStringLiteral("Zed"), QString());
            doc->setTrackChanges(tracking);
            // (page 0: the first page's header; page 1: the second page, an even one; page 2: an odd page that is not the first)
            const struct { int page; const char *part, *word; } kinds[] = {{0, "/word/header2.xml", "firstpage"}, {1, "/word/header3.xml", "evenpage"}, {2, "/word/header1.xml", "ordinary"}};
            for (const auto &k : kinds) {
                const QByteArray before = savedByWindow(w);
                QVERIFY2(w.view()->enterHeaderFooter(k.page, false), k.part);
                QTextCursor c = w.view()->cursor();
                QCOMPARE(c.document()->toPlainText().trimmed(), QString::fromLatin1(k.word));
                c.setPosition(0);
                insertText(*doc, c, QStringLiteral("X"));
                w.view()->leaveHeaderFooter();
                const QByteArray saved = savedByWindow(w);
                for (const auto &other : kinds) {
                    const QByteArray was = partXml(before, other.part), now = partXml(saved, other.part);
                    if (other.part == k.part) {
                        QVERIFY2(wordsOfPart(now).contains(QLatin1Char('X')), k.part);
                        QCOMPARE(count(now, "<w:ins "), tracking ? 1 : 0);
                    } else {
                        QCOMPARE(now, was);   // (the other headers are as they were)
                    }
                }
            }
            if (!tracking) continue;
            QString problem = inSessionProblem(*doc, 3, 3);
            QVERIFY2(problem.isEmpty(), qPrintable(problem));
            QVERIFY(packageProblem(savedByWindow(w)).isEmpty());
        }
    }

    // Show Markup and the reviewer chosen in the Reviewing pane decide which changes "Accept All Changes Shown" takes, in the headers, footers, and notes as in the text.
    void theReviewerChosenAndShowMarkupDecideWhichChangesOfHeadersFootersAndNotesAreShown()
    {
        StoryParts p;
        p.body = para(run("plain text"));
        p.header = para(inserted(33, "headin", "Ann"));
        p.footer = para(inserted(37, "footin", "Bob"));
        p.footnote = para(inserted(35, "notein", "Ann"));
        p.endnote = para(inserted(39, "endin", "Bob"));
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocxWithStories(p)), QString());
        WriteDoc *doc = w.document();
        QVERIFY(doc);
        w.act(QStringLiteral("review.reviewingPane"))->trigger();
        ReviewPane *pane = w.reviewPane();
        QVERIFY(pane);
        pane->showPage(ReviewPane::Changes);
        pane->refresh();
        QCOMPARE(pane->changeList()->topLevelItemCount(), 4);
        const int ann = pane->personBox()->findText(QStringLiteral("Ann"));
        QVERIFY(ann >= 0);
        pane->personBox()->setCurrentIndex(ann);
        pane->refresh();
        QCOMPARE(pane->changeList()->topLevelItemCount(), 2);   // (the header's and the note's)
        // Show Markup: with insertions and deletions off nothing is shown, and Accept All Changes Shown takes nothing.
        w.act(QStringLiteral("review.show.insdel"))->trigger();
        w.act(QStringLiteral("review.acceptShown"))->trigger();
        QCOMPARE(documentRevisionCount(*doc), 4);
        w.act(QStringLiteral("review.show.insdel"))->trigger();
        // Ann's are shown: the header's and the note's go, Bob's footer and endnote stay marked, in the file as well.
        w.act(QStringLiteral("review.acceptShown"))->trigger();
        QCOMPARE(documentRevisionCount(*doc), 2);
        const QByteArray saved = savedByWindow(w);
        QVERIFY2(count(partXml(saved, "/word/header1.xml"), "<w:ins ") == 0 && count(partXml(saved, "/word/footnotes.xml"), "<w:ins ") == 0, "Ann's are settled");
        QVERIFY2(count(partXml(saved, "/word/footer1.xml"), "<w:ins ") == 1 && count(partXml(saved, "/word/endnotes.xml"), "<w:ins ") == 1, "Bob's stay");
        QVERIFY(doc->undo());
        QCOMPARE(documentRevisionCount(*doc), 4);
        // Rejecting what is shown for Ann takes her insertions out and leaves Bob's.
        w.act(QStringLiteral("review.rejectShown"))->trigger();
        QCOMPARE(documentRevisionCount(*doc), 2);
        const QByteArray rejected = savedByWindow(w);
        QVERIFY2(!wordsOfPart(partXml(rejected, "/word/header1.xml")).contains(QLatin1String("headin")) && wordsOfPart(partXml(rejected, "/word/footer1.xml")).contains(QLatin1String("footin")), "reject shown");
    }

    // A document that is read-only: the window's commands refuse in a header and a note as in the text, and nothing is changed or recorded.
    void inAReadOnlyDocumentTheCommandsRefuseInHeadersAndNotesAsInTheText()
    {
        StoryParts p;
        p.body = para(run("plain body"));
        p.header = para(run("headtext"));
        p.footnote = para(run("notetext"));
        for (const bool track : {true, false}) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocxWithStories(p)), QString());
            WriteDoc *doc = w.document();
            doc->setReviewer(QStringLiteral("Zed"), QString());
            doc->setTrackChanges(track);
            const QByteArray before = savedByWindow(w);
            w.setReadOnly(true);
            quint64 steps = doc->nextStepSerial();
            QStringList applied;   // (what made a step of the history though the document is read-only)
            auto watch = [&](const QString &what) {
                if (doc->nextStepSerial() != steps) applied << what;
                steps = doc->nextStepSerial();
            };
            {
                // The text, as the control: the same commands are refused there.
                QTextCursor t(doc->story());
                t.setPosition(0);
                t.setPosition(2, QTextCursor::KeepAnchor);
                w.view()->setCursor(t);
                for (const char *id : {"edit.cut", "fmt.bold"})
                    if (w.act(id)->isEnabled()) w.act(id)->trigger();
                QTest::keyClicks(w.view(), QStringLiteral("Z"));
                watch(QStringLiteral("the text"));
            }
            QVERIFY(w.view()->enterHeaderFooter(0, false));
            steps = doc->nextStepSerial();   // (entering is no edit)
            QTextCursor c = w.view()->cursor();
            c.setPosition(0);
            c.setPosition(4, QTextCursor::KeepAnchor);
            w.view()->setCursor(c);
            for (const char *id : {"edit.cut", "edit.paste", "fmt.bold", "fmt.italic"}) {
                QVERIFY2(w.act(id), id);
                if (w.act(id)->isEnabled()) w.act(id)->trigger();
                watch(QStringLiteral("header ") + QLatin1String(id));
            }
            QTest::keyClicks(w.view(), QStringLiteral("Z"));
            watch(QStringLiteral("header typing"));
            QTest::keyClick(w.view(), Qt::Key_Delete);
            watch(QStringLiteral("header Delete"));
            QTest::keyClick(w.view(), Qt::Key_Backspace);
            watch(QStringLiteral("header Backspace"));
            w.view()->leaveHeaderFooter();
            watch(QStringLiteral("leaving the header"));
            QVERIFY(w.view()->openNoteAt(doc->footnoteReferences(2).first()));
            QVERIFY(w.view()->inNote());
            steps = doc->nextStepSerial();
            QTest::keyClicks(w.view(), QStringLiteral("Q"));
            watch(QStringLiteral("note typing"));
            QTest::keyClick(w.view(), Qt::Key_Backspace);
            watch(QStringLiteral("note Backspace"));
            QVERIFY2(applied.isEmpty(), qPrintable(applied.join(QLatin1String(", "))));
            const QByteArray after = savedByWindow(w);
            QCOMPARE(partXml(after, "/word/header1.xml"), partXml(before, "/word/header1.xml"));
            QCOMPARE(partXml(after, "/word/footnotes.xml"), partXml(before, "/word/footnotes.xml"));
            QCOMPARE(marksInEveryPart(after), 0);
        }
    }

    // Saved as an .odt (which has no place for a change's mark in a header or a footer) the words of an insertion there stay as plain text, and Check Compatibility says so; a note keeps its marks.
    void checkCompatibilityNamesTheTrackedChangesInHeadersAndFootersThatAnOdtCannotHold()
    {
        for (const bool inHeader : {true, false}) {
            StoryParts p;
            p.body = para(run("plain"));
            if (inHeader) p.header = para(inserted(33, "headin"));
            else p.footnote = para(inserted(35, "notein"));
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocxWithStories(p)), QString());
            const QStringList lost = w.incompatibilities();
            bool says = false;
            for (const QString &line : lost) says = says || line.contains(QLatin1String("tracked changes in headers"));
            QVERIFY2(says == inHeader, qPrintable(lost.join(QLatin1Char('|'))));
            QString error;
            QStringList notKept;
            const QByteArray odt = w.document()->toOdt(&error, &notKept);
            QMap<QString, QByteArray> parts;
            QVERIFY(!odt.isEmpty() && jp::readZip(odt, parts));
            const QByteArray content = parts.value(QStringLiteral("content.xml")), styles = parts.value(QStringLiteral("styles.xml"));
            if (inHeader) {
                QVERIFY2(styles.contains("headin") || content.contains("headin"), "the header's words are in the file");
                QVERIFY2(!styles.contains("text:insertion"), "no change region in the styles part");
                QVERIFY2(!content.contains("text:insertion"), qPrintable(QString::fromUtf8(content.mid(std::max<qsizetype>(0, content.indexOf("text:insertion") - 300), 700))));
            } else {
                QVERIFY2(content.contains("text:insertion") && content.contains("notein"), "a note keeps its mark");
            }
        }
    }

    // The ids of the marks (insertions, deletions, and changes of looks) of every part of a package, in order of the parts.
    static QVector<int> revisionIdsInEveryPart(const QByteArray &zip)
    {
        office::Package p;
        p.read(zip);
        QStringList names = p.partNames();
        names.sort();
        QVector<int> ids;
        static const QRegularExpression mark(QStringLiteral("<w:(?:ins|del|rPrChange|pPrChange) [^>]*w:id=\"(\\d+)\""));
        for (const QString &name : std::as_const(names))
            if (name.startsWith(QLatin1String("/word/")) && name.endsWith(QLatin1String(".xml")))
                for (auto m = mark.globalMatch(QString::fromUtf8(p.part(name))); m.hasNext();) ids.push_back(m.next().captured(1).toInt());
        return ids;
    }

    // A note deleted as the reference program marks it (its own files): the reference run in one deletion; in the note, the mark of its paragraph deleted, and the number mark and the words in ONE
    // deletion. Accept All takes reference and note out of the file; Reject All gives both back with no mark.
    void aNoteDeletedByAnotherPersonIsMarkedAsTheOtherProgramMarksIt()
    {
        for (const bool endnote : {false, true}) {
            const QByteArray refMark = endnote ? "<w:endnoteRef/>" : "<w:footnoteRef/>";
            StoryParts parts;
            const QByteArray note = para(QByteArray("<w:r><w:rPr><w:rStyle w:val=\"NoteRef\"/></w:rPr>") + refMark + "</w:r>" + run(" Note text"));
            (endnote ? parts.endnote : parts.footnote) = note;
            const char *part = endnote ? "/word/endnotes.xml" : "/word/footnotes.xml";
            const QByteArray refTag = endnote ? "endnoteReference" : "footnoteReference";
            auto doc = open(makeDocxWithStories(parts));
            QVERIFY(doc);
            doc->setReviewer(QStringLiteral("Zed"), QString());
            doc->setTrackChanges(true);
            const QVector<int> refs = endnote ? doc->endnoteReferences(2) : doc->footnoteReferences(2);
            QVERIFY(!refs.isEmpty());
            QTextCursor del(doc->story());
            del.setPosition(refs.first());
            del.setPosition(refs.first() + 1, QTextCursor::KeepAnchor);
            removeSelection(*doc, del);
            const QByteArray saved = doc->toDocx();
            QVERIFY2(QRegularExpression(QStringLiteral("<w:del [^>]*><w:r>(?:<w:rPr>.*?</w:rPr>)?<w:%1 ").arg(QString::fromLatin1(refTag))).match(QString::fromUtf8(documentXml(saved))).hasMatch(), documentXml(saved).constData());
            const QByteArray notes = partXml(saved, part);
            QVERIFY2(notes.contains("<w:pPr><w:rPr><w:del "), notes.constData());
            QVERIFY2(QRegularExpression(QStringLiteral("<w:del [^>]*><w:r>(?:<w:rPr>.*?</w:rPr>)?%1</w:r><w:r>(?:<w:rPr>.*?</w:rPr>)?<w:delText[^>]*> Note text</w:delText></w:r></w:del>").arg(QString::fromLatin1(refMark))).match(QString::fromUtf8(notes)).hasMatch(), notes.constData());
            // One counter: the ids are different in every part.
            QVector<int> ids = revisionIdsInEveryPart(saved);
            std::sort(ids.begin(), ids.end());
            QVERIFY2(std::adjacent_find(ids.begin(), ids.end()) == ids.end() && ids.size() >= 3, "ids repeat");
            auto accepted = open(saved), rejected = open(saved);
            QVERIFY(accepted && rejected);
            QVERIFY(acceptAll(*accepted) >= 1);
            QVERIFY(rejectAll(*rejected) >= 1);
            QVERIFY2(!documentXml(accepted->toDocx()).contains(refTag) && !wordsOfPart(partXml(accepted->toDocx(), part)).contains(QStringLiteral("Note text")), "accepted");
            QVERIFY2(documentXml(rejected->toDocx()).contains(refTag) && wordsOfPart(partXml(rejected->toDocx(), part)) == QStringLiteral(" Note text") && marksInEveryPart(rejected->toDocx()) == 0, "rejected");
        }
    }

    // A note one person inserted and another deleted: the insertion is outside and the deletion inside, on the reference run and in the note, and the note's paragraph mark has only the deletion;
    // Accept All and Reject All both take the reference and the note out.
    void aNoteOnePersonInsertedAndAnotherDeletedNestsTheDeletionInTheInsertionAndEitherSettlingRemovesIt()
    {
        for (const bool endnote : {false, true}) {
            const char *refTag = endnote ? "endnoteReference" : "footnoteReference";
            const char *part = endnote ? "/word/endnotes.xml" : "/word/footnotes.xml";
            QByteArray saved;
            {
                WriteWindow w;
                w.setNotifier([](const QString &, const QString &) {});
                w.show();
                w.setDocument(open(makeDocx(para(run("alpha beta")))), QString());
                w.document()->setReviewer(QStringLiteral("Ann"), QString());
                w.document()->setTrackChanges(true);
                QTextCursor c(w.document()->story());
                c.setPosition(5);
                w.view()->setCursor(c);
                w.act(QString::fromLatin1(endnote ? "refs.endnote" : "refs.footnote"))->trigger();
                QTextCursor inNote = w.view()->cursor();
                insertText(*w.document(), inNote, QStringLiteral("Typed"));
                saved = savedByWindow(w);
            }
            // (One insertion around the number and the words, and no mark on the paragraph mark.)
            QVERIFY2(!partXml(saved, part).contains("<w:rPr><w:ins "), partXml(saved, part).constData());
            auto doc = open(saved);
            QVERIFY(doc);
            doc->setReviewer(QStringLiteral("Bob"), QString());
            doc->setTrackChanges(true);
            const int id = endnote ? doc->citedEndnotes().value(0) : doc->citedFootnotes().value(0);
            QVERIFY(id > 0);
            const QVector<int> refs = endnote ? doc->endnoteReferences(id) : doc->footnoteReferences(id);
            QVERIFY(!refs.isEmpty());
            QTextCursor del(doc->story());
            del.setPosition(refs.first());
            del.setPosition(refs.first() + 1, QTextCursor::KeepAnchor);
            removeSelection(*doc, del);
            const QByteArray both = doc->toDocx();
            QVERIFY2(QRegularExpression(QStringLiteral("<w:ins [^>]*><w:del [^>]*><w:r>(?:<w:rPr>.*?</w:rPr>)?<w:%1 ").arg(QString::fromLatin1(refTag))).match(QString::fromUtf8(documentXml(both))).hasMatch(), documentXml(both).constData());
            const QByteArray notes = partXml(both, part);
            QVERIFY2(notes.contains("<w:rPr><w:del ") && !notes.contains("<w:rPr><w:ins ") && notes.contains("<w:ins ") && QString::fromUtf8(notes).contains(QRegularExpression(QStringLiteral("<w:ins [^>]*><w:del "))), notes.constData());
            auto accepted = open(both), rejected = open(both);
            QVERIFY(accepted && rejected);
            acceptAll(*accepted);
            rejectAll(*rejected);
            for (auto *d : {accepted.get(), rejected.get()}) {
                const QByteArray out = d->toDocx();
                QVERIFY2(!documentXml(out).contains(refTag) && !wordsOfPart(partXml(out, part)).contains(QStringLiteral("Typed")) && marksInEveryPart(out) == 0, documentXml(out).constData());
            }
        }
    }

    void theRevisionIdsOfEveryPartOfADocumentWithChangesInHeaderFooterAndNotesAreDifferent()
    {
        StoryParts parts;
        parts.header = para(run("head"));
        parts.footer = para(run("foot"));
        parts.footnote = para(run("note"));
        parts.endnote = para(run("endn"));
        parts.body = para(run("alpha beta"));
        auto doc = open(makeDocxWithStories(parts));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed"), QString());
        doc->setTrackChanges(true);
        QTextCursor c = inParagraph(*doc, "alpha");
        insertText(*doc, c, QStringLiteral("X"));
        for (const char *word : {"head", "foot", "note", "endn"}) {
            int at = 0;
            QTextDocument *story = storyWithWord(*doc, QString::fromLatin1(word), &at);
            QVERIFY(story);
            QTextCursor e(story);
            e.setPosition(at);
            insertText(*doc, e, QStringLiteral("N"));
        }
        QVector<int> ids = revisionIdsInEveryPart(doc->toDocx());
        QVERIFY(ids.size() >= 5);
        std::sort(ids.begin(), ids.end());
        QVERIFY2(std::adjacent_find(ids.begin(), ids.end()) == ids.end(), "ids repeat");
    }

    void theCommandsThatTrackNotesAndHeadersAreNamedRecordedByThePolicy()
    {
        for (const char *id : {"refs.footnote", "refs.endnote"}) QCOMPARE(trackPolicyOf(QString::fromLatin1(id)), TrackPolicy::Tracked);
        for (const char *id : {"insert.header", "insert.footer"}) QCOMPARE(trackPolicyOf(QString::fromLatin1(id)), TrackPolicy::Neutral);
    }

    static ParagraphRun runParagraphCommand(const QString &id, const QByteArray &body, const char *at, bool tracking, const char *to = nullptr)
    {
        ParagraphRun r;
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocxNumbered(body)), QString());
        WriteDoc *doc = w.document();
        doc->setReviewer(QStringLiteral("Zed"), QString());
        doc->setTrackChanges(tracking);
        QTextCursor c = inParagraph(*doc, at);
        if (to) c.setPosition(inParagraph(*doc, to).block().position() + 1, QTextCursor::KeepAnchor);
        w.view()->setCursor(c);
        w.refreshNow();
        r.before = documentXml(doc->toDocx());
        w.statusBar()->clearMessage();
        w.act(id)->trigger();
        r.notice = w.statusBar()->currentMessage();
        r.after = documentXml(doc->toDocx());
        r.saved = savedByWindow(w);
        r.marks = count(r.after, "<w:pPrChange ");
        r.oneUndo = doc->undo() && documentXml(doc->toDocx()) == r.before && !doc->canUndo();
        return r;
    }

    // The five claims of a paragraph change that is recorded: the record is made and the status bar does not say it was not; one Undo takes the change and its record together; the saved .docx
    // keeps it; Reject All gives the bytes from before; Accept All leaves no marks (and keeps the change).
    static void checkRecordedParagraphChange(const ParagraphRun &r, int paragraphs, const char *what)
    {
        QVERIFY2(r.after != r.before, what);
        QVERIFY2(r.notice != untrackedNoticeText(), what);
        QCOMPARE(r.marks, paragraphs);
        QVERIFY2(r.oneUndo, what);
        auto kept = open(r.saved);
        QVERIFY2(kept, what);
        kept->setReviewer(QStringLiteral("Ann"), QStringLiteral("A"));
        QCOMPARE(revisionCount(kept->story()), paragraphs);
        QCOMPARE(revisionsIn(kept->story()).value(0).kind, Revision::ParagraphFormat);
        QCOMPARE(rejectAll(*kept), paragraphs);
        QVERIFY2(documentXml(kept->toDocx()) == r.before, qPrintable(QString::fromUtf8(documentXml(kept->toDocx()))));
        auto accepted = open(r.saved);
        QVERIFY2(accepted, what);
        QCOMPARE(acceptAll(*accepted), paragraphs);
        const QByteArray x = documentXml(accepted->toDocx());
        QVERIFY2(!x.contains("pPrChange") && x == [&] { auto again = open(r.saved); acceptAll(*again); return documentXml(again->toDocx()); }() && x != r.before, what);
    }

    void increaseAndDecreaseIndentWithTrackingAreRecordedAndSettleAsOneChange()
    {
        const QByteArray plain = para(run("alpha")) + para(run("beta"));
        const QByteArray indented = para(run("alpha"), "<w:ind w:left=\"1440\"/>") + para(run("beta"));
        const ParagraphRun more = runParagraphCommand(QStringLiteral("para.indentInc"), plain, "alpha", true);
        checkRecordedParagraphChange(more, 1, "increase");
        const ParagraphRun less = runParagraphCommand(QStringLiteral("para.indentDec"), indented, "alpha", true);
        checkRecordedParagraphChange(less, 1, "decrease");
        // Two paragraphs selected: a record each, and one Undo.
        const ParagraphRun two = runParagraphCommand(QStringLiteral("para.indentInc"), plain, "alpha", true, "beta");
        checkRecordedParagraphChange(two, 2, "two paragraphs");
    }

    void indentWithTrackingOffRecordsNothingAndSaysNothing()
    {
        for (const char *id : {"para.indentInc", "para.indentDec"}) {
            const ParagraphRun r = runParagraphCommand(QString::fromLatin1(id), para(run("alpha"), "<w:ind w:left=\"1440\"/>"), "alpha", false);
            QVERIFY2(r.after != r.before && marksIn(r.after) == 0 && r.notice != untrackedNoticeText() && r.oneUndo, id);
        }
    }

    // The ruler, the Paragraph box, and the fields of Layout > Paragraph set the indents through the paragraph-format command, which records them (the window's Increase and Decrease Indent are the
    // ones that did not).
    void indentsSetThroughTheParagraphCommandAreRecordedToo()
    {
        auto doc = open(makeDocx(para(run("alpha"))));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed"), QString());
        const QByteArray before = documentXml(doc->toDocx());
        doc->setTrackChanges(true);
        QTextCursor c = inParagraph(*doc, "alpha");
        QSignalSpy said(doc.get(), &WriteDoc::untrackedChange);
        setIndents(*doc, c, 36, 18, -18);
        QCOMPARE(said.count(), 0);
        QCOMPARE(count(documentXml(doc->toDocx()), "<w:pPrChange "), 1);
        QCOMPARE(rejectAll(*doc), 1);
        QVERIFY(documentXml(doc->toDocx()) == before);
    }

    // Bullets and Numbering turn a list on over plain paragraphs and off over its own; None takes the list away; Level changes the level: each is recorded with the old list in the paragraph's record,
    // so Reject gives the paragraph its old list (and its place in the numbers) back, byte for byte.
    void listCommandsWithTrackingAreRecordedWithTheOldList()
    {
        const QByteArray plain = para(run("alpha")) + para(run("beta"));
        const QByteArray numbered = para(run("alpha"), numPr(1, 0)) + para(run("beta"), numPr(1, 0));
        struct Case {
            const char *id, *name;
            QByteArray body;
            const char *to;
            int marks;
        };
        const QVector<Case> cases = {{"para.bullets", "bullets on", plain, nullptr, 1},
                                     {"para.numbers", "numbering on", plain, "beta", 2},
                                     {"para.numbers", "numbering off", numbered, nullptr, 1},
                                     {"para.bullets", "numbered to bulleted", numbered, nullptr, 1},
                                     {"list.numberNone", "numbers none", numbered, "beta", 2},
                                     {"list.level.2", "level two", numbered, nullptr, 1},
                                     {"para.indentInc", "promote", numbered, nullptr, 1},
                                     {"para.indentDec", "demote", para(run("alpha"), numPr(1, 1)) + para(run("beta")), nullptr, 1}};
        for (const Case &k : cases) {
            const ParagraphRun r = runParagraphCommand(QString::fromLatin1(k.id), k.body, "alpha", true, k.to);
            checkRecordedParagraphChange(r, k.marks, k.name);
        }
        // The old list comes back: the first paragraph is in list 1 at level 0 again after Reject, whatever it was made.
        const ParagraphRun r = runParagraphCommand(QStringLiteral("para.bullets"), numbered, "alpha", true);
        auto kept = open(r.saved);
        QVERIFY(kept);
        QVERIFY(listOf(savedParagraphs(*kept)[0]) != QStringLiteral("1/0"));
        rejectAll(*kept);
        QCOMPARE(listOf(savedParagraphs(*kept)[0]), QStringLiteral("1/0"));
        QVERIFY(kept->story()->begin().textList());
    }

    void listCommandsWithTrackingOffRecordNothingAndSayNothing()
    {
        for (const char *id : {"para.bullets", "para.numbers", "list.level.2", "list.bulletNone"}) {
            const ParagraphRun r = runParagraphCommand(QString::fromLatin1(id), para(run("alpha"), numPr(1, 0)) + para(run("beta")), "alpha", false);
            QVERIFY2(r.after != r.before && marksIn(r.after) == 0 && r.notice != untrackedNoticeText() && r.oneUndo, id);
        }
    }

    // The list a numbers-look change made is kept by the save while a paragraph's record names it as the old list: after the save and a reopen, Reject gives the paragraph that list back.
    void aLookMadeListNamedOnlyByARecordIsKeptBySaveSoRejectGivesItBack()
    {
        auto doc = open(makeDocxNumbered(para(run("alpha"), numPr(1, 0))));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed"), QString());
        const QTextBlock first = doc->story()->begin();
        doc->selectNumbers(first.blockFormat().intProperty(prop::NumId), 0);
        changeNumbersLook(*doc, [](QTextCharFormat &f) { f.setFontWeight(QFont::Bold); });
        doc->clearNumberSelection();
        const QString looked = listOf(savedParagraphs(*doc)[0]);
        QVERIFY2(looked != QStringLiteral("1/0") && looked != QStringLiteral("-"), qPrintable(looked));
        const QByteArray before = documentXml(doc->toDocx());
        doc->setTrackChanges(true);
        QTextCursor c = inParagraph(*doc, "alpha");
        clearList(*doc, c);
        QCOMPARE(count(documentXml(doc->toDocx()), "<w:pPrChange "), 1);
        QCOMPARE(listOf(savedParagraphs(*doc)[0].section(QStringLiteral("<w:pPrChange "), 0, 0)), QStringLiteral("-"));
        auto kept = open(doc->toDocx());
        QVERIFY(kept);
        kept->setReviewer(QStringLiteral("Ann"), QStringLiteral("A"));
        QCOMPARE(rejectAll(*kept), 1);
        QCOMPARE(listOf(savedParagraphs(*kept)[0]), looked);
        QVERIFY(kept->story()->begin().textList());
        QVERIFY2(documentXml(kept->toDocx()) == before, qPrintable(QString::fromUtf8(documentXml(kept->toDocx()))));
    }

    // Set Numbering Value changes every later item of the list at once: the old state of each could only be given back one paragraph at a time, which would split the list, so it is made as it is with
    // Track Changes off and says so: no record on any item, however many follow, and nothing for Reject or Accept to do.
    void setNumberingValueWithTrackingIsMadeUnrecordedAndSaysSoForAListOfManyItems()
    {
        QByteArray body;
        for (int i = 0; i < 250; ++i) body += para(run("item " + QByteArray::number(i)), numPr(1, 0));
        auto doc = open(makeDocxNumbered(body));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed"), QString());
        const QByteArray before = documentXml(doc->toDocx());
        doc->setTrackChanges(true);
        QTextCursor c = inParagraph(*doc, "item 2");
        QSignalSpy said(doc.get(), &WriteDoc::untrackedChange);
        QVERIFY(setNumberingValue(*doc, c, false, 5));
        QCOMPARE(said.count(), 1);
        const QByteArray after = documentXml(doc->toDocx());
        QVERIFY(after != before);
        QCOMPARE(count(after, "<w:pPrChange "), 0);
        auto kept = open(doc->toDocx());
        QVERIFY(kept);
        kept->setReviewer(QStringLiteral("Ann"), QStringLiteral("A"));
        QCOMPARE(rejectAll(*kept), 0);
        QVERIFY(documentXml(kept->toDocx()) == after);
        QCOMPARE(acceptAll(*kept), 0);
        QVERIFY(documentXml(kept->toDocx()) == after);
        QVERIFY(doc->undo() && documentXml(doc->toDocx()) == before && !doc->canUndo());
    }

    // What each item of the body's lists shows (its number or bullet; empty for a paragraph that is in no list).
    static QStringList shownNumbers(WriteDoc &doc)
    {
        QStringList out;
        for (QTextBlock b = doc.story()->begin(); b.isValid(); b = b.next())
            out << (b.textList() ? (b.blockFormat().stringProperty(tp::BulletChar).isEmpty() ? b.textList()->itemText(b) : b.blockFormat().stringProperty(tp::BulletChar)) : QString());
        return out;
    }

    // Paragraphs of a selection that had different lists (a numbered one, a bulleted one, none): Reject gives each its own back, and the bytes of the file from before.
    void aSelectionOfParagraphsWithDifferentOldListsRejectsToEachOwnList()
    {
        const QByteArray body = para(run("alpha"), numPr(1, 0)) + para(run("beta"), numPr(2, 0)) + para(run("gamma"));
        const ParagraphRun r = runParagraphCommand(QStringLiteral("para.numbers"), body, "alpha", true, "gamma");
        QVERIFY(r.after != r.before);
        QVERIFY(r.marks >= 2);
        QVERIFY(r.notice != untrackedNoticeText());
        auto kept = open(r.saved);
        QVERIFY(kept);
        kept->setReviewer(QStringLiteral("Ann"), QStringLiteral("A"));
        QCOMPARE(rejectAll(*kept), r.marks);
        const QStringList paragraphs = savedParagraphs(*kept);
        QCOMPARE(paragraphs.size(), 3);
        QCOMPARE(listOf(paragraphs[0]), QStringLiteral("1/0"));
        QCOMPARE(listOf(paragraphs[1]), QStringLiteral("2/0"));
        QCOMPARE(listOf(paragraphs[2]), QStringLiteral("-"));
        QVERIFY(documentXml(kept->toDocx()) == r.before);
    }

    // A paragraph that already holds a record keeps the old properties of the first change: a second command adds no record, and Reject goes back to the state from before the first.
    void aSecondListOrIndentChangeOfARecordedParagraphRejectsToTheFirstState()
    {
        auto doc = open(makeDocxNumbered(para(run("alpha")) + para(run("beta"))));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed"), QString());
        const QByteArray before = documentXml(doc->toDocx());
        doc->setTrackChanges(true);
        QTextCursor c = inParagraph(*doc, "alpha");
        QSignalSpy said(doc.get(), &WriteDoc::untrackedChange);
        toggleList(*doc, c, true);
        const QByteArray middle = documentXml(doc->toDocx());
        QCOMPARE(count(middle, "<w:pPrChange "), 1);
        changeIndent(*doc, c, 36);
        setListLevel(*doc, c, 2);
        const QByteArray last = documentXml(doc->toDocx());
        QVERIFY(last != middle);
        QCOMPARE(count(last, "<w:pPrChange "), 1);
        QCOMPARE(said.count(), 0);
        auto kept = open(doc->toDocx());
        QVERIFY(kept);
        kept->setReviewer(QStringLiteral("Ann"), QStringLiteral("A"));
        QCOMPARE(rejectAll(*kept), 1);
        QVERIFY2(documentXml(kept->toDocx()) == before, qPrintable(QString::fromUtf8(documentXml(kept->toDocx()))));
    }

    // A paragraph holding another person's tracked insertion gets its record beside the insertion: Reject All takes both back, Accept All keeps the words and the list with no mark left.
    void aListMadeOverAnotherPersonsInsertionKeepsBothRecords()
    {
        auto doc = open(makeDocxNumbered(para(run("keep ") + inserted(30, "new ")) + para(run("beta"))));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed"), QString());
        doc->setTrackChanges(true);
        QTextCursor c = inParagraph(*doc, "keep");
        toggleList(*doc, c, true);
        const QByteArray after = documentXml(doc->toDocx());
        QCOMPARE(count(after, "<w:pPrChange "), 1);
        QCOMPARE(count(after, "<w:ins "), 1);
        auto rejected = open(doc->toDocx());
        auto accepted = open(doc->toDocx());
        QVERIFY(rejected && accepted);
        QVERIFY(rejectAll(*rejected) >= 2);
        const QByteArray gone = documentXml(rejected->toDocx());
        QVERIFY2(!gone.contains("pPrChange") && !gone.contains("<w:ins ") && !gone.contains("new ") && !gone.contains("<w:numPr>"), gone.constData());
        QVERIFY(acceptAll(*accepted) >= 2);
        const QByteArray kept = documentXml(accepted->toDocx());
        QVERIFY2(!kept.contains("pPrChange") && !kept.contains("<w:ins ") && kept.contains("new ") && kept.contains("<w:numPr>"), kept.constData());
    }

    // The numbers the items after a changed one show: taking one item out of a list shifts the rest up, and Reject gives every number back (in the file saved and reopened too).
    void theNumbersOfTheItemsAfterAChangedOneComeBackWithReject()
    {
        auto doc = open(makeDocxNumbered(para(run("alpha"), numPr(1, 0)) + para(run("beta"), numPr(1, 0)) + para(run("gamma"), numPr(1, 0)) + para(run("delta"), numPr(1, 0))));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed"), QString());
        const QStringList was = shownNumbers(*doc);
        QCOMPARE(was.size(), 4);
        QVERIFY(!was[1].isEmpty() && was[2] != was[3]);
        doc->setTrackChanges(true);
        QTextCursor c = inParagraph(*doc, "beta");
        clearList(*doc, c);
        const QStringList during = shownNumbers(*doc);
        QVERIFY(during[1].isEmpty());
        QCOMPARE(during[2], was[1]);
        QCOMPARE(during[3], was[2]);
        auto kept = open(doc->toDocx());
        QVERIFY(kept);
        kept->setReviewer(QStringLiteral("Ann"), QStringLiteral("A"));
        QCOMPARE(shownNumbers(*kept), during);
        QCOMPARE(rejectAll(*kept), 1);
        QCOMPARE(shownNumbers(*kept), was);
        QCOMPARE(rejectAll(*doc), 1);
        QCOMPARE(shownNumbers(*doc), was);
    }

    // In a header, a footer, or a note a list or an indent command is made as it is with Track Changes off, with no record, and the document says so (the list style too).
    void listAndIndentCommandsInAHeaderMakeNoRecordAndSaySo()
    {
        for (int which = 0; which < 4; ++which) {
            StoryParts p;
            p.body = para(run("body"));
            p.header = para(run("head"));
            auto doc = open(makeDocxWithStories(p));
            QVERIFY(doc);
            doc->setReviewer(QStringLiteral("Zed"), QString());
            QString style;
            if (which == 3) {
                style = saveListStyle(*doc, QStringLiteral("my list"), multilevelPresets().at(0).def);
                QVERIFY(!style.isEmpty());
            }
            const QByteArray before = partXml(doc->toDocx(), "/word/header1.xml");
            doc->setTrackChanges(true);
            QTextDocument *header = doc->editableHeaderFooter(0, false, 0);
            QVERIFY(header);
            QTextCursor c(header);
            c.setPosition(1);
            QSignalSpy said(doc.get(), &WriteDoc::untrackedChange);
            if (which == 0) changeIndent(*doc, c, 36);
            else if (which == 1) toggleList(*doc, c, true);
            else if (which == 2) applyListLevel(*doc, c, numberLevel(QStringLiteral("decimal"), QStringLiteral("%1.")));
            else QVERIFY(applyListStyle(*doc, c, style));
            const QByteArray after = partXml(doc->toDocx(), "/word/header1.xml");
            QVERIFY2(after != before, qPrintable(QString::number(which)));
            QCOMPARE(count(after, "<w:pPrChange "), 0);
            QVERIFY2(said.count() == 1, qPrintable(QStringLiteral("command %1 said %2 times").arg(which).arg(said.count())));
        }
    }

    // The same commands of the core, and the ones the window gives no name: a bullet from the gallery and a multilevel list with no style in it. A multilevel list that is linked
    // to a style changes the style, which is not recorded: it is made as it is with Track Changes off, and says so.
    void listGalleryAndNumberingStartWithTrackingAreRecordedAndALinkedMultilevelListSaysItIsNot()
    {
        const QByteArray numbered = para(run("alpha"), numPr(1, 0)) + para(run("beta"), numPr(1, 0)) + para(run("gamma"));
        using Command = std::function<void(WriteDoc &, QTextCursor &)>;
        const QVector<std::pair<const char *, Command>> commands = {
            {"bullet", [](WriteDoc &d, QTextCursor &c) { applyListLevel(d, c, bulletLevel(QStringLiteral("*"), QString())); }},
            {"number format", [](WriteDoc &d, QTextCursor &c) { applyListLevel(d, c, numberLevel(QStringLiteral("upperRoman"), QStringLiteral("%1."))); }},
            {"multilevel", [](WriteDoc &d, QTextCursor &c) { applyMultilevelList(d, c, multilevelPresets().value(0).def); }},
        };
        for (const auto &command : commands) {
            auto doc = open(makeDocxNumbered(numbered));
            QVERIFY(doc);
            doc->setReviewer(QStringLiteral("Zed"), QString());
            const QByteArray before = documentXml(doc->toDocx());
            doc->setTrackChanges(true);
            QTextCursor c = inParagraph(*doc, "beta");
            QSignalSpy said(doc.get(), &WriteDoc::untrackedChange);
            command.second(*doc, c);
            const QByteArray after = documentXml(doc->toDocx());
            QVERIFY2(after != before, command.first);
            QVERIFY2(said.count() == 0 && count(after, "<w:pPrChange ") >= 1, command.first);
            QVERIFY2(doc->undo() && documentXml(doc->toDocx()) == before && !doc->canUndo(), command.first);
            QVERIFY2(doc->redo(), command.first);
            QVERIFY2(rejectAll(*doc) >= 1 && documentXml(doc->toDocx()) == before, command.first);
        }
        // A level linked to a style: made, not recorded, and the document says so.
        office::wml::AbstractNum def = multilevelPresets().value(0).def;
        def.levels[0].pStyle = QStringLiteral("Heading1");
        auto doc = open(makeDocxNumbered(para(run("alpha")) + para(run("beta"))));
        QVERIFY(doc);
        doc->setTrackChanges(true);
        QTextCursor c = inParagraph(*doc, "beta");
        QSignalSpy said(doc.get(), &WriteDoc::untrackedChange);
        applyMultilevelList(*doc, c, def);
        QCOMPARE(said.count(), 1);
        QCOMPARE(count(documentXml(doc->toDocx()), "<w:pPrChange "), 0);
    }

    // Saved as .odt, which keeps a change of a paragraph's formatting only as it stands now: the indent and the list that a person's commands recorded are written in their new state, no change is
    // written for them, and the save names the change that can no longer be rejected (the note is the .odt writer's own, proved for any record of a paragraph's properties in tst_write_odt.cpp).
    void indentAndListRecordsSavedAsOdtAreAppliedAndNamed()
    {
        auto doc = open(makeDocxNumbered(para(run("alpha")) + para(run("beta")) + para(run("gamma"))));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed"), QString());
        doc->setTrackChanges(true);
        QTextCursor c = inParagraph(*doc, "alpha");
        changeIndent(*doc, c, 36);
        c = inParagraph(*doc, "beta");
        toggleList(*doc, c, true);
        QCOMPARE(count(documentXml(doc->toDocx()), "<w:pPrChange "), 2);
        QString err;
        QStringList notes;
        const QByteArray odt = doc->toOdt(&err, &notes);
        QVERIFY2(!odt.isEmpty(), qPrintable(err));
        QVERIFY2(notes.filter(QStringLiteral("tracked changes to paragraph formatting (saved as they stand now)")).size() == 1, qPrintable(notes.join(QLatin1Char('|'))));
        auto back = WriteDoc::fromFile(odt, &err);
        QVERIFY2(back, qPrintable(err));
        QCOMPARE(revisionCount(back->story()), 0);
        QVERIFY(back->story()->findBlockByNumber(0).blockFormat().leftMargin() > 0);
        QVERIFY(back->story()->findBlockByNumber(1).textList());
        QVERIFY(!back->story()->findBlockByNumber(2).textList());
    }

    // Typed "1. " at the start of a paragraph makes a list as it does with Track Changes off (the "1." taken out is a tracked deletion), and the list is recorded as a change of the paragraph's properties.
    void aListMadeByTypingWithTrackingOnIsMadeAndRecorded()
    {
        auto doc = open(makeDocx(para(run("item"))));
        QVERIFY(doc);
        doc->setTrackChanges(true);
        QTextCursor c(doc->story());
        c.setPosition(0);
        QSignalSpy said(doc.get(), &WriteDoc::untrackedChange);
        AutoOptions options;
        options.format = true;
        for (const QString &key : {QStringLiteral("1"), QStringLiteral("."), QStringLiteral(" ")}) typeText(*doc, c, key, options);
        QVERIFY(documentXml(doc->toDocx()).contains("<w:numPr>"));
        QVERIFY(documentXml(doc->toDocx()).contains("<w:pPrChange "));
        QCOMPARE(said.count(), 0);
    }

    // ---------------------------------------------------------------- fixes after the review (nested tables, locked tracking, change ids, own rows, commands that were refused)
    static QByteArray innerTable(const char *a, const char *b, const QByteArray &firstCell = QByteArray())
    {
        return tableOf({{QByteArray(), {cellOf({}, firstCell.isEmpty() ? para(run(a)) : firstCell)}}, {QByteArray(), {cellOf({}, para(run(b)))}}}, 1);
    }

    // A table of two rows whose row 0 holds a table of two rows (in its first cell, or its second, or between two paragraphs of its first cell); the second row is words.
    static QByteArray nestedDoc(bool nestedFirst, bool deeper = false, bool middle = false)
    {
        const QByteArray tableIn = deeper ? innerTable("n1", "n2", tableOf({{QByteArray(), {cellOf({}, para(run("deep")))}}}, 1)) : innerTable("n1", "n2");
        const QByteArray inner = cellOf({}, middle ? para(run("m1")) + tableIn + para(run("m2")) : tableIn);
        const QByteArray words = cellOf({}, para(run("a2")));
        return para(run("before")) + tableOf({{QByteArray(), nestedFirst ? QVector<QByteArray>{inner, words} : QVector<QByteArray>{words, inner}}, {QByteArray(), {cellOf({}, para(run("b1"))), cellOf({}, para(run("b2")))}}}, 2);
    }

    // What the Reviewing pane of a window that holds the file lists.
    static int paneCountOf(const QByteArray &docx)
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(open(docx), QString());
        w.act(QStringLiteral("review.reviewingPane"))->trigger();
        ReviewPane *pane = w.reviewPane();
        if (!pane) return -1;
        pane->showPage(ReviewPane::Changes);
        pane->refresh();
        return pane->changeList()->topLevelItemCount();
    }

    static QStringList revisionIdsIn(const QByteArray &x)
    {
        QStringList ids;
        static const QRegularExpression re(QStringLiteral("<w:(?:ins|del|moveFrom|moveTo)\\s[^>]*w:id=\"(\\d+)\""));
        for (auto it = re.globalMatch(QString::fromLatin1(x)); it.hasNext();) ids << it.next().captured(1);
        return ids;
    }

    static void verifyIdsAreUnique(const QByteArray &x, int atLeast)
    {
        const QStringList ids = revisionIdsIn(x);
        QVERIFY2(ids.size() >= atLeast, qPrintable(ids.join(QLatin1Char(' '))));
        QVERIFY2(QSet<QString>(ids.begin(), ids.end()).size() == ids.size(), qPrintable(ids.join(QLatin1Char(' '))));
    }

    // Rows deleted with Track Changes on, where a row holds a table: the rows the person chose, and every row of the tables in them, carry the deletion; Accept All takes every one out, Reject All gives
    // the file back, and Undo gives it back in one step.
    void rowsThatHoldANestedTableAreMarkedAtTheirOwnLevelAndEveryNestedRowToo()
    {
        struct Case {
            const char *name;
            bool nestedFirst, deeper, table;
            const char *caret;
            int rows, marks;   // the rows in the file, and the rows that carry a deletion after the command
            int listed;        // the changes the file lists: one for each row the person chose (and not each row in them)
            bool middle = false;
        };
        const Case cases[] = {{"row, table in the first cell", true, false, false, "a2", 4, 3, 1},    {"row, table in the second cell", false, false, false, "a2", 4, 3, 1},
                              {"row, two levels", true, true, false, "a2", 5, 4, 1},                  {"row in the nested table", true, false, false, "n1", 4, 1, 1},
                              {"whole table", true, false, true, "b1", 4, 4, 2},                      {"whole table, table in the second cell", false, false, true, "b1", 4, 4, 2},
                              {"whole table, two levels", false, true, true, "b1", 5, 5, 2},
                              {"row, table between two paragraphs", true, false, false, "a2", 4, 3, 1, true},
                              {"row, table in the middle, two levels", true, true, false, "a2", 5, 4, 1, true},
                              {"whole table, table in the middle", true, false, true, "b1", 4, 4, 2, true}};
        for (const Case &k : cases) {
            auto doc = open(makeDocx(nestedDoc(k.nestedFirst, k.deeper, k.middle)));
            QVERIFY2(doc, k.name);
            const QByteArray saved = documentXml(doc->toDocx());
            QVERIFY2(rowsOf(saved) == k.rows, k.name);
            doc->setTrackChanges(true);
            QTextCursor c = inParagraph(*doc, k.caret);
            if (k.table) deleteTable(*doc, c);
            else deleteTableRows(*doc, c);
            const QByteArray marked = documentXml(doc->toDocx());
            QVERIFY2(rowsOf(marked) == k.rows, k.name);
            QVERIFY2(count(marked, "<w:trPr><w:del ") == k.marks, qPrintable(QStringLiteral("%1: %2 marks").arg(QLatin1String(k.name)).arg(count(marked, "<w:trPr><w:del "))));
            verifyIdsAreUnique(marked, k.marks);
            if (QTest::currentTestFailed()) return;
            // The outer row of a table that holds a table is marked (the row the person chose is the first one in the file that carries a mark).
            if (!k.table && !k.deeper && QLatin1String(k.caret) == QLatin1String("a2")) QVERIFY2(marked.indexOf("<w:trPr><w:del ") < marked.indexOf("n1"), k.name);
            // Saved and read back: the file lists one change for each row the person chose (as the reference lists them), and the Reviewing pane agrees.
            auto again = open(doc->toDocx());
            QVERIFY2(again, k.name);
            const QVector<Revision> listed = revisionsIn(again->story());
            QVERIFY2(listed.size() == k.listed, qPrintable(QStringLiteral("%1: %2 listed").arg(QLatin1String(k.name)).arg(listed.size())));
            QVERIFY2(revisionCount(again->story()) == k.listed, k.name);
            QVERIFY2(paneCountOf(doc->toDocx()) == k.listed, k.name);
            for (const Revision &r : listed) QVERIFY2(r.kind == Revision::RowDeleted, k.name);
            // Resolving the listed changes one by one does what Accept All and Reject All do.
            {
                auto one = open(doc->toDocx());
                QVERIFY2(one && resolveRevisions(*one, one->story(), revisionsIn(one->story()), false) == k.listed, k.name);
                auto all = open(doc->toDocx());
                rejectAll(*all);
                QVERIFY2(documentXml(one->toDocx()) == documentXml(all->toDocx()), k.name);
                auto two = open(doc->toDocx());
                QVERIFY2(two && resolveRevisions(*two, two->story(), revisionsIn(two->story()), true) == k.listed, k.name);
                auto allA = open(doc->toDocx());
                acceptAll(*allA);
                QVERIFY2(documentXml(two->toDocx()) == documentXml(allA->toDocx()), k.name);
                QVERIFY2(revisionCount(two->story()) == 0 && revisionCount(one->story()) == 0, qPrintable(QStringLiteral("%1: %2 left after accepting, %3 after rejecting").arg(QLatin1String(k.name)).arg(revisionCount(two->story())).arg(revisionCount(one->story()))));
            }
            // Reject All gives the file back, byte for byte.
            rejectAll(*again);
            QVERIFY2(documentXml(again->toDocx()) == saved, k.name);
            // Accept All takes out every row that was marked, with what was in it: no empty cells and no orphan rows are left behind.
            acceptAll(*doc);
            const QByteArray accepted = documentXml(doc->toDocx());
            QVERIFY2(!accepted.contains("<w:del ") && !accepted.contains("<w:ins "), k.name);
            QVERIFY2(rowsOf(accepted) == k.rows - k.marks, qPrintable(QStringLiteral("%1: %2 rows left").arg(QLatin1String(k.name)).arg(rowsOf(accepted))));
            const int cellsLeft = count(accepted, "<w:tc>") + count(accepted, "<w:tc ");
            QVERIFY2(cellsLeft == (k.table ? 0 : QLatin1String(k.caret) == QLatin1String("n1") ? 5 : 2), qPrintable(QStringLiteral("%1: %2 cells left").arg(QLatin1String(k.name)).arg(cellsLeft)));
            if (k.table) QVERIFY2(!accepted.contains("<w:tbl>"), k.name);
            if (!k.table && QLatin1String(k.caret) == QLatin1String("a2")) QVERIFY2(!accepted.contains("n1") && !accepted.contains("a2") && !accepted.contains("m1") && !accepted.contains("deep") && accepted.contains("b1"), k.name);
            // Undo: the accepting, then the deleting, one step each.
            QVERIFY2(doc->undo() && doc->undo(), k.name);
            QVERIFY2(documentXml(doc->toDocx()) == saved && !doc->canUndo(), k.name);
        }
    }

    // A document whose protection locks Track Changes on: Accept and Reject can't be used, so a command that leaves tracked rows wrong is not refused (it is made, as with Track Changes off, and the
    // status bar says it was not recorded). The same where the document is held read only.
    void inADocumentWhereTheMarksCannotBeResolvedNoTableCommandIsRefusedForGood()
    {
        for (const char *kind : {"trackedChanges", "readOnly"}) {
            for (int which = 0; which < int(refusedCommands().size()); ++which) {
                auto doc = open(makeDocx(twoByTwoTable()));
                QVERIFY(doc);
                doc->setReviewer(QStringLiteral("Zed"), QString());
                doc->setProtection(office::wml::makeDocumentProtection(QString::fromLatin1(kind), QString()));
                doc->setTrackChanges(true);
                QTextCursor first = inParagraph(*doc, "a1");
                insertTableRow(*doc, first, true);   // (a row that is tracked)
                const QByteArray marked = documentXml(doc->toDocx());
                QCOMPARE(count(marked, "<w:trPr><w:ins "), 1);
                const auto commands = refusedCommands();
                QTextCursor c = inParagraph(*doc, "b1");
                QSignalSpy said(doc.get(), &WriteDoc::untrackedChange);
                doc->tableNotice.clear();
                commands[which].second(*doc, c);
                QVERIFY2(documentXml(doc->toDocx()) != marked, commands[which].first);
                QVERIFY2(doc->tableNotice.isEmpty(), commands[which].first);
                QVERIFY2(said.count() == 1, commands[which].first);
                QVERIFY2(doc->undo(), commands[which].first);
                QVERIFY2(documentXml(doc->toDocx()) == marked, commands[which].first);
            }
        }
    }

    // Every revision mark that a row command writes has an id of its own.
    void everyMarkOfARowCommandHasAnIdOfItsOwn()
    {
        const QByteArray threeRows = para(run("before")) + tableOf({{QByteArray(), {cellOf({}, para(run("p1"))), cellOf({}, para(run("p2")))}}, {QByteArray(), {cellOf({}, para(run("q1"))), cellOf({}, para(run("q2")))}},
                                                                     {QByteArray(), {cellOf({}, para(run("r1"))), cellOf({}, para(run("r2")))}}}, 2);
        {   // Delete Rows on three rows
            auto doc = open(makeDocx(threeRows));
            QVERIFY(doc);
            doc->setTrackChanges(true);
            QTextCursor c = inParagraph(*doc, "p1");
            c.setPosition(inParagraph(*doc, "r2").position(), QTextCursor::KeepAnchor);
            deleteTableRows(*doc, c);
            const QByteArray x = documentXml(doc->toDocx());
            QCOMPARE(count(x, "<w:trPr><w:del "), 3);
            verifyIdsAreUnique(x, 9);
        }
        {   // Delete Table
            auto doc = open(makeDocx(threeRows));
            doc->setTrackChanges(true);
            QTextCursor c = inParagraph(*doc, "q2");
            deleteTable(*doc, c);
            verifyIdsAreUnique(documentXml(doc->toDocx()), 9);
        }
        {   // A table made, and a row put in it
            auto doc = open(makeDocx(para(run("one")) + para(run("two"))));
            doc->setTrackChanges(true);
            QTextCursor c = inParagraph(*doc, "one", 3);
            NewTable table;
            table.rows = 3;
            table.columns = 2;
            QVERIFY(insertTable(*doc, c, table));
            QTextCursor in = inParagraph(*doc, "two", 1);
            in.setPosition(doc->story()->findBlockByNumber(1).position());
            insertTableRow(*doc, in, true);
            verifyIdsAreUnique(documentXml(doc->toDocx()), 4);
        }
        {   // A table that holds tables
            auto doc = open(makeDocx(nestedDoc(true, true)));
            doc->setTrackChanges(true);
            QTextCursor c = inParagraph(*doc, "a2");
            deleteTableRows(*doc, c);
            verifyIdsAreUnique(documentXml(doc->toDocx()), 4);
        }
    }

    // Deleting rows that include a row the same person inserted (with Track Changes on): that row just goes, as it does when all the rows chosen are theirs, and the others are marked deleted.
    void rowsDeletedAroundARowTheSamePersonInsertedTakeThatRowOutForGood()
    {
        const QByteArray threeRows = para(run("before")) + tableOf({{QByteArray(), {cellOf({}, para(run("p1"))), cellOf({}, para(run("p2")))}}, {QByteArray(), {cellOf({}, para(run("q1"))), cellOf({}, para(run("q2")))}},
                                                                     {QByteArray(), {cellOf({}, para(run("r1"))), cellOf({}, para(run("r2")))}}}, 2);
        for (const bool wholeTable : {false, true}) {
            auto doc = open(makeDocx(threeRows));
            QVERIFY(doc);
            doc->setReviewer(QStringLiteral("Zed"), QString());
            const QByteArray saved = documentXml(doc->toDocx());
            doc->setTrackChanges(true);
            QTextCursor at = inParagraph(*doc, "q1");
            insertTableRow(*doc, at, true);   // (a row of the person's own between q and r)
            const QByteArray inserted = documentXml(doc->toDocx());
            QCOMPARE(rowsOf(inserted), 4);
            QCOMPARE(count(inserted, "<w:trPr><w:ins "), 1);
            QTextCursor c = inParagraph(*doc, wholeTable ? "p1" : "q1");
            c.setPosition(inParagraph(*doc, "r2").position(), QTextCursor::KeepAnchor);
            deleteTableRows(*doc, c);
            const QByteArray marked = documentXml(doc->toDocx());
            QCOMPARE(rowsOf(marked), 3);
            QCOMPARE(count(marked, "<w:trPr><w:ins "), 0);
            QCOMPARE(count(marked, "<w:trPr><w:del "), wholeTable ? 3 : 2);
            verifyIdsAreUnique(marked, 2);
            auto again = open(doc->toDocx());
            QVERIFY(again);
            rejectAll(*again);
            QVERIFY2(documentXml(again->toDocx()) == saved, qPrintable(documentXml(again->toDocx())));
            acceptAll(*doc);
            QCOMPARE(rowsOf(documentXml(doc->toDocx())), wholeTable ? 0 : 1);
            // Undo: the accepting, the deleting (which also took the row out), and the insertion, one step each.
            QVERIFY(doc->undo());
            QVERIFY(doc->undo());
            QVERIFY2(documentXml(doc->toDocx()) == inserted, qPrintable(documentXml(doc->toDocx())));
            QVERIFY(doc->undo());
            QVERIFY2(documentXml(doc->toDocx()) == saved, qPrintable(documentXml(doc->toDocx())));
            QVERIFY(!doc->canUndo());
        }
    }

    // Delete Cells, Shift Up of the window, with Track Changes on: made as with it off, and the status bar says it was not recorded; turned down only where it would take part of a tracked row.
    void deleteCellsShiftUpOfTheWindowWorkWithTrackingOnAndSaySoUnlessARowIsTracked()
    {
        for (const char *id : {"table.deleteCellsUp"}) {
            QByteArray result[2];
            for (const bool tracking : {true, false}) {
                WriteWindow w;
                w.setNotifier([](const QString &, const QString &) {});
                w.show();
                w.setDocument(open(makeDocx(twoByTwoTable())), QString());
                WriteDoc *doc = w.document();
                doc->setTrackChanges(tracking);
                const QByteArray saved = documentXml(doc->toDocx());
                w.view()->setCursor(inParagraph(*doc, "b1"));
                w.refreshNow();
                QVERIFY2(w.act(QString::fromLatin1(id))->isEnabled(), id);
                w.statusBar()->clearMessage();
                w.act(QString::fromLatin1(id))->trigger();
                result[tracking ? 0 : 1] = documentXml(doc->toDocx());
                QVERIFY2(result[tracking ? 0 : 1] != saved, id);
                QVERIFY2((w.statusBar()->currentMessage() == untrackedNoticeText()) == tracking, qPrintable(w.statusBar()->currentMessage()));
                QVERIFY2(doc->undo() && documentXml(doc->toDocx()) == saved, id);
            }
            QVERIFY2(result[0] == result[1], id);
        }
        // (A row with a tracked mark: turned down, with the reason, and nothing changed.)
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(twoByTwoTable())), QString());
        WriteDoc *doc = w.document();
        doc->setTrackChanges(true);
        QTextCursor first = inParagraph(*doc, "a1");
        insertTableRow(*doc, first, true);
        const QByteArray marked = documentXml(doc->toDocx());
        w.view()->setCursor(inParagraph(*doc, "b1"));
        w.refreshNow();
        w.act(QStringLiteral("table.deleteCellsUp"))->trigger();
        QCOMPARE(w.statusBar()->currentMessage(), trackedRowsText());
        QVERIFY(documentXml(doc->toDocx()) == marked);
    }

    // Sort of the window with Track Changes on: made as with it off, nothing is marked, and the status bar says it was not recorded; turned down only where it would take part of a tracked row.
    void sortOfTheWindowWorksWithTrackingOnAndSaysSoUnlessARowIsTracked()
    {
        const QByteArray lines = para(run("pear")) + para(run("apple")) + para(run("fig"));
        QByteArray result[2];
        for (const bool tracking : {true, false}) {
            WriteWindow w;
            w.setNotifier([](const QString &, const QString &) {});
            w.show();
            w.setDocument(open(makeDocx(lines)), QString());
            WriteDoc *doc = w.document();
            doc->setTrackChanges(tracking);
            const QByteArray saved = documentXml(doc->toDocx());
            QTextCursor all(doc->story());
            all.select(QTextCursor::Document);
            w.view()->setCursor(all);
            w.refreshNow();
            w.statusBar()->clearMessage();
            withDialog([&] { w.act(QStringLiteral("para.sort"))->trigger(); }, QStringLiteral("sortDialog"), [](QDialog *) {});
            result[tracking ? 0 : 1] = documentXml(doc->toDocx());
            QVERIFY(result[tracking ? 0 : 1] != saved);
            QVERIFY2(result[tracking ? 0 : 1].indexOf("apple") < result[tracking ? 0 : 1].indexOf("fig") && result[tracking ? 0 : 1].indexOf("fig") < result[tracking ? 0 : 1].indexOf("pear"), "sorted");
            QVERIFY2((w.statusBar()->currentMessage() == untrackedNoticeText()) == tracking, qPrintable(w.statusBar()->currentMessage()));
            QVERIFY(!result[tracking ? 0 : 1].contains("<w:ins ") && !result[tracking ? 0 : 1].contains("<w:del "));
            QVERIFY(doc->undo() && documentXml(doc->toDocx()) == saved);
        }
        QVERIFY(result[0] == result[1]);
        // A table with a row that is tracked: the rows are not sorted, and the status bar says why.
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(twoByTwoTable())), QString());
        WriteDoc *doc = w.document();
        doc->setTrackChanges(true);
        QTextCursor first = inParagraph(*doc, "a1");
        insertTableRow(*doc, first, true);
        const QByteArray marked = documentXml(doc->toDocx());
        w.view()->setCursor(inParagraph(*doc, "b1"));
        w.refreshNow();
        SortOptions o;
        SortKey key;
        key.descending = true;
        o.keys = {key};
        QCOMPARE(w.sortSelection(o), 0);
        QCOMPARE(w.statusBar()->currentMessage(), trackedRowsText());
        QVERIFY(documentXml(doc->toDocx()) == marked);
    }

    // The contents commands that give text a level are one step of Undo with Track Changes on.
    void addTextToTheContentsIsOneUndoStepWithTrackingOn()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        const QByteArray body = makeDocx(para(run("alpha beta")) + para(run("gamma")));
        for (const char *id : {"refs.addText.1", "refs.addText.2", "refs.addText.3", "refs.addText.none"}) {
            const Ran on = runCommand(w, QString::fromLatin1(id), true, 0, body);
            QVERIFY2(on.enabled && on.after != on.before, id);
            QVERIFY2(on.undos == 1, qPrintable(QStringLiteral("%1: %2 steps").arg(QLatin1String(id)).arg(on.undos)));
        }
    }

    // ---------------------------------------------------------------- markup of tracked rows, as the reference program writes it (its own files rebuilt here by hand)
    static QVector<Revision> changesOf(WriteDoc &doc) { return revisionsIn(doc.story()); }

    static QByteArray markedParagraph(const char *tag, int id, const QByteArray &words = QByteArray(), const char *author = "Ann")
    {
        return para(words, "<w:rPr><w:" + QByteArray(tag) + rev(id, author) + "/></w:rPr>");
    }

    // A tracked row insert or delete writes the row's mark, and a mark on the paragraph of every cell, and the words are wrapped; the row is one change.
    void aTrackedRowCarriesAMarkOnEveryCellParagraphAndIsOneChange()
    {
        auto doc = open(makeDocx(twoByTwoTable()));
        QVERIFY(doc);
        doc->setReviewer(QStringLiteral("Zed"), QString());
        doc->setTrackChanges(true);
        QTextCursor c = inParagraph(*doc, "a1");
        insertTableRow(*doc, c, true);
        QByteArray x = documentXml(doc->toDocx());
        QCOMPARE(count(x, "<w:trPr><w:ins "), 1);
        QCOMPARE(count(x, "<w:rPr><w:ins "), 2);   // (the paragraph of each of the two new cells)
        QCOMPARE(changesOf(*doc).size(), 1);
        verifyIdsAreUnique(x, 3);
        QTextCursor d = inParagraph(*doc, "b1");
        deleteTableRows(*doc, d);
        x = documentXml(doc->toDocx());
        QCOMPARE(count(x, "<w:trPr><w:del "), 1);
        QCOMPARE(count(x, "<w:rPr><w:del "), 2);
        QCOMPARE(count(x, "<w:delText"), 2);
        QCOMPARE(changesOf(*doc).size(), 2);   // (the inserted row, and the deleted row)
        verifyIdsAreUnique(x, 7);
    }

    // What the reference writes for a deleted row: the row's mark, a mark on each cell paragraph (an empty cell is a bare paragraph with only its mark), wrapped words, and records of the old properties
    // of the table, its grid, its rows, and its cells. Accept All takes the row out; Reject All gives it back; neither leaves a record behind. The row is one change.
    void aDeletedRowAsAnotherProgramWritesItIsOneChangeAndLeavesNoRecordBehind()
    {
        const char *date = "2026-01-02T03:04:05Z";
        auto rec = [&](const char *name, int id, const QByteArray &inner) { return "<w:" + QByteArray(name) + " w:id=\"" + QByteArray::number(id) + "\" w:author=\"Ann\" w:date=\"" + date + "\">" + inner + "</w:" + name + ">"; };
        const QByteArray shd = "<w:tcPrChange w:id=\"%1\" w:author=\"Ann\" w:date=\"2026-01-02T03:04:05Z\"><w:tcPr><w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"auto\"/></w:tcPr></w:tcPrChange>";
        QByteArray table = tableOf({{QByteArray(), {cellOf(QByteArray(shd).replace("%1", "20"), para(run("R1C1"))), cellOf(QByteArray(shd).replace("%1", "21"), para(run("R1C2")))}},
                                    {"<w:del" + rev(6) + "/>", {cellOf(QByteArray(shd).replace("%1", "22"), markedParagraph("del", 8, "<w:del" + rev(9) + "><w:r><w:delText>R2C1 words</w:delText></w:r></w:del>")),
                                                                 cellOf(QByteArray(shd).replace("%1", "23"), markedParagraph("del", 11))}}},
                                   2, "<w:tblW w:w=\"0\" w:type=\"auto\"/>" + rec("tblPrChange", 0, "<w:tblPr><w:tblW w:w=\"9360\" w:type=\"dxa\"/></w:tblPr>"));
        table.replace("</w:tblGrid>", rec("tblGridChange", 1, "<w:tblGrid><w:gridCol w:w=\"1000\"/><w:gridCol w:w=\"1000\"/></w:tblGrid>") + "</w:tblGrid>");
        table.replace("<w:tr>", "<w:tr><w:tblPrEx>" + rec("tblPrExChange", 2, "<w:tblPrEx/>") + "</w:tblPrEx>");
        const QByteArray file = makeDocx(para(run("before")) + table);
        {
            auto doc = open(file);
            QVERIFY(doc);
            int rows = 0, other = 0;
            for (const Revision &r : changesOf(*doc)) {
                rows += r.kind == Revision::RowDeleted;
                other += r.kind == Revision::Deletion || r.kind == Revision::MarkDeleted;
            }
            QCOMPARE(rows, 1);
            QCOMPARE(other, 0);   // (the words and the paragraph marks are the row's)
        }
        {
            auto doc = open(file);
            acceptAll(*doc);
            const QByteArray x = documentXml(doc->toDocx());
            QCOMPARE(rowsOf(x), 1);
            QVERIFY2(!x.contains("Change") && !x.contains("<w:del") && !x.contains("R2C1"), x.constData());
            QVERIFY(x.contains("R1C1"));
        }
        {
            auto doc = open(file);
            rejectAll(*doc);
            const QByteArray x = documentXml(doc->toDocx());
            QCOMPARE(rowsOf(x), 2);
            QVERIFY2(!x.contains("Change") && !x.contains("<w:del") && !x.contains("delText"), x.constData());
            QVERIFY2(x.contains("<w:t xml:space=\"preserve\">R2C1 words</w:t>") || x.contains(">R2C1 words<"), x.constData());
        }
    }

    // A row that one person inserted and another deleted carries both marks, and Accept All and Reject All both take it out.
    void aRowOnePersonInsertedAndAnotherDeletedCarriesBothMarksAndGoesWithEither()
    {
        auto doc = open(makeDocx(twoByTwoTable()));
        QVERIFY(doc);
        const QByteArray saved = documentXml(doc->toDocx());
        doc->setReviewer(QStringLiteral("Ann"), QString());
        doc->setTrackChanges(true);
        QTextCursor c = inParagraph(*doc, "a1");
        insertTableRow(*doc, c, true);
        doc->setReviewer(QStringLiteral("Bob"), QString());
        QTextCursor in;
        for (QTextBlock b = doc->story()->begin(); b.isValid(); b = b.next())
            if (b.text().isEmpty() && cellKeyOf(b) && b.previous().text() == QLatin1String("a2")) in = QTextCursor(b);
        deleteTableRows(*doc, in);
        const QByteArray x = documentXml(doc->toDocx());
        QVERIFY2(x.contains("<w:trPr><w:ins ") && x.contains("<w:del "), x.constData());
        QCOMPARE(count(x, "<w:trPr><w:ins "), 1);
        QVERIFY2(x.contains("w:author=\"Ann\"") && x.contains("w:author=\"Bob\""), x.constData());
        QCOMPARE(count(x, "<w:rPr><w:ins "), 2);
        QCOMPARE(count(x, "/><w:del w:id"), 3);   // (the row's mark and the mark of each cell paragraph, each beside the insertion)
        verifyIdsAreUnique(x, 6);
        for (const bool accept : {true, false}) {
            auto again = open(doc->toDocx());
            QVERIFY(again);
            if (accept) acceptAll(*again);
            else rejectAll(*again);
            const QByteArray y = documentXml(again->toDocx());
            QCOMPARE(rowsOf(y), 2);
            QVERIFY2(!y.contains("<w:ins ") && !y.contains("<w:del "), y.constData());
            if (!accept) QVERIFY2(y == saved, y.constData());
        }
    }

    // A row in a vertical merge is deleted with no record (no other program records it): it is made, and the status bar says so.
    void aRowInAVerticalMergeIsDeletedWithoutARecordAndSaysSo()
    {
        const QByteArray body = para(run("before")) + tableOf({{QByteArray(), {cellOf("<w:vMerge w:val=\"restart\"/>", para(run("m1"))), cellOf({}, para(run("x1")))}},
                                                               {QByteArray(), {cellOf("<w:vMerge/>", para(QByteArray())), cellOf({}, para(run("x2")))}},
                                                               {QByteArray(), {cellOf({}, para(run("y1"))), cellOf({}, para(run("y2")))}}}, 2);
        for (const char *caret : {"x2", "m1", "y1"}) {
            QByteArray result[2];
            for (const bool tracking : {true, false}) {
                auto doc = open(makeDocx(body));
                QVERIFY(doc);
                const QByteArray saved = documentXml(doc->toDocx());
                doc->setTrackChanges(tracking);
                QSignalSpy said(doc.get(), &WriteDoc::untrackedChange);
                QTextCursor c = inParagraph(*doc, caret);
                deleteTableRows(*doc, c);
                const QByteArray x = documentXml(doc->toDocx());
                result[tracking ? 0 : 1] = x;
                const bool merged = QLatin1String(caret) != QLatin1String("y1");
                if (merged) {
                    QVERIFY2(x != saved && marksIn(x) == 0, caret);
                    QCOMPARE(said.count(), tracking ? 1 : 0);
                    // The rows next to it are untouched: they carry no mark, and still hold their words (the row above the merge, the row below it).
                    QVERIFY2(count(x, "<w:trPr><w:del ") == 0 && count(x, "<w:trPr><w:ins ") == 0, caret);
                    // (The caret in the cell that is joined down takes both rows of the merge, as it does with Track Changes off.)
                    const bool both = QLatin1String(caret) == QLatin1String("m1");
                    QVERIFY2(x.contains("y1") && x.contains("y2") && (both || x.contains("x1")) && (both ? !x.contains("x2") : true), caret);
                    QCOMPARE(rowsOf(x), both ? 1 : 2);
                    // The merge that is left is consistent: the file reads back, lists no change, and every continuing cell has a cell above it that starts the merge.
                    auto again = open(doc->toDocx());
                    QVERIFY2(again && revisionCount(again->story()) == 0, caret);
                    if (QLatin1String(caret) == QLatin1String("x2")) QVERIFY2(count(x, "<w:vMerge/>") == 0 || count(x, "<w:vMerge w:val=\"restart\"/>") > 0, caret);
                    QVERIFY2(documentXml(again->toDocx()) == x, caret);
                    QVERIFY2(doc->undo() && documentXml(doc->toDocx()) == saved && !doc->canUndo(), caret);
                } else if (tracking) {
                    QCOMPARE(count(x, "<w:trPr><w:del "), 1);   // (a row outside the merge is tracked)
                    QCOMPARE(said.count(), 0);
                    QVERIFY2(x.indexOf("<w:trPr><w:del ") > x.indexOf("x2"), "only the last row carries the mark");
                    QCOMPARE(revisionsIn(doc->story()).size(), 1);
                }
            }
            if (QLatin1String(caret) != QLatin1String("y1")) QVERIFY2(result[0] == result[1], caret);   // (as with Track Changes off)
        }
    }

    // A table that holds more tables than are marked at once (200) is left as it is, and says why; with exactly 200 every one is marked, and Accept All and Reject All and Undo work.
    void rowsHoldingTooManyTablesAreNotMarkedAndSayWhy()
    {
        for (const int tables : {200, 201}) {
            QByteArray inner;
            for (int i = 0; i < tables; ++i) inner += tableOf({{QByteArray(), {cellOf({}, para(run("n")))}}}, 1);
            auto doc = open(makeDocx(para(run("before")) + tableOf({{QByteArray(), {cellOf({}, inner + para(run("last"))), cellOf({}, para(run("a2")))}}, {QByteArray(), {cellOf({}, para(run("b1"))), cellOf({}, para(run("b2")))}}}, 2)));
            QVERIFY(doc);
            const QByteArray saved = documentXml(doc->toDocx());
            QCOMPARE(rowsOf(saved), tables + 2);
            doc->setTrackChanges(true);
            QTextCursor c = inParagraph(*doc, "a2");
            deleteTableRows(*doc, c);
            const QByteArray marked = documentXml(doc->toDocx());
            if (tables > 200) {
                QVERIFY2(marked == saved, qPrintable(QStringLiteral("nothing was changed: %1 marks, notice [%2]").arg(count(marked, "<w:trPr><w:del ")).arg(doc->tableNotice)));
                QVERIFY(!doc->tableNotice.isEmpty());
                QVERIFY(!doc->canUndo());
                continue;
            }
            QVERIFY2(doc->tableNotice.isEmpty(), qPrintable(doc->tableNotice));
            QCOMPARE(count(marked, "<w:trPr><w:del "), 201);   // (the row the person chose and the row of each of the 200 tables in it)
            verifyIdsAreUnique(marked, 201);
            auto again = open(doc->toDocx());
            QVERIFY(again);
            QCOMPARE(revisionsIn(again->story()).size(), 1);
            rejectAll(*again);
            QVERIFY2(documentXml(again->toDocx()) == saved, qPrintable(QStringLiteral("%1 deletions left, %2 rows").arg(count(documentXml(again->toDocx()), "<w:del ")).arg(rowsOf(documentXml(again->toDocx())))));
            acceptAll(*doc);
            const QByteArray accepted = documentXml(doc->toDocx());
            QCOMPARE(rowsOf(accepted), 1);
            QVERIFY(doc->undo() && doc->undo());
            QVERIFY(documentXml(doc->toDocx()) == saved && !doc->canUndo());
        }
    }

    // ---------------------------------------------------------------- A column put in by a person with Track Changes on

    // A table of rows of cells that have their own widths: each row is a list of {width, extra properties, text}; the grid is `grid`.
    static QByteArray columnTable(const QVector<int> &grid, const QVector<QVector<ColCell>> &rows)
    {
        QByteArray out = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid>";
        for (int g : grid) out += "<w:gridCol w:w=\"" + QByteArray::number(g) + "\"/>";
        out += "</w:tblGrid>";
        for (const QVector<ColCell> &row : rows) {
            out += "<w:tr>";
            for (const ColCell &c : row) out += "<w:tc><w:tcPr><w:tcW w:w=\"" + QByteArray::number(c.width) + "\" w:type=\"dxa\"/>" + c.extra + "</w:tcPr>" + para(*c.text ? run(c.text) : QByteArray()) + "</w:tc>";
            out += "</w:tr>";
        }
        return out + "</w:tbl>" + para(run("after"));
    }
    static QByteArray plainColumns() { return columnTable({1000, 2000, 3000}, {{{1000, {}, "a1"}, {2000, {}, "b1"}, {3000, {}, "c1"}}, {{1000, {}, "a2"}, {2000, {}, "b2"}, {3000, {}, "c2"}}}); }
    // The second cell of the first row joins the second and third columns.
    static QByteArray acrossColumns()
    {
        return columnTable({1000, 2000, 3000}, {{{1000, {}, "a1"}, {5000, "<w:gridSpan w:val=\"2\"/>", "b1"}}, {{1000, {}, "a2"}, {2000, {}, "b2"}, {3000, {}, "c2"}}});
    }
    // The first cell of the first row goes down through the second row.
    static QByteArray downColumns()
    {
        return columnTable({1000, 2000, 3000}, {{{1000, "<w:vMerge w:val=\"restart\"/>", "a1"}, {2000, {}, "b1"}, {3000, {}, "c1"}}, {{1000, "<w:vMerge/>", ""}, {2000, {}, "b2"}, {3000, {}, "c2"}}});
    }
    static void setUpColumnWindow(WriteWindow &w, const QByteArray &body, bool tracking = true)
    {
        w.setNotifier([](const QString &, const QString &) {});
        w.show();
        w.setDocument(open(makeDocx(body)), QString());
        w.document()->setReviewer(QStringLiteral("Ann"), QStringLiteral("A"));
        w.document()->setTrackChanges(tracking);
    }
    static int gridColumnsInRecord(const QByteArray &xml)
    {
        const qsizetype at = xml.indexOf("<w:tblGridChange");
        if (at < 0) return -1;
        return count(xml.mid(at, xml.indexOf("</w:tblGridChange>", at) - at), "<w:gridCol ");
    }
    static int insertedCells(WriteDoc &doc)
    {
        int n = 0;
        for (const Revision &r : revisionsIn(doc.story())) n += r.kind == Revision::CellInserted;
        return n;
    }
    // Makes the change with `make`, then checks what is recorded, and that Reject (through the window, on the saved file) gives back the file's bytes and Accept keeps the column.
    void columnChecks(const QByteArray &body, const char *where, int cellsMarked, int gridWas, int columnsNow, const std::function<void(WriteWindow &)> &make)
    {
        WriteWindow w;
        setUpColumnWindow(w, body, false);
        WriteDoc *doc = w.document();
        const QByteArray before = documentXml(doc->toDocx());
        doc->setTrackChanges(true);
        w.view()->setCursor(inParagraph(*doc, where));
        w.refreshNow();
        make(w);
        QVERIFY2(doc->tableNotice.isEmpty(), qPrintable(doc->tableNotice));
        QCOMPARE(insertedCells(*doc), cellsMarked);
        const QByteArray saved = savedByWindow(w);
        const QByteArray xml = documentXml(saved);
        QCOMPARE(count(xml, "<w:cellIns "), cellsMarked);
        QCOMPARE(gridColumnsInRecord(xml), gridWas);
        QCOMPARE(savedTables(xml)[0].columns, columnsNow);
        QVERIFY2(savedTables(xml)[0].valid(), xml.constData());
        // (one step)
        QVERIFY(doc->undo());
        QVERIFY2(documentXml(doc->toDocx()) == before && !doc->canUndo(), documentXml(doc->toDocx()).constData());
        // A saved copy that is opened again keeps the marks, and settles from them.
        {
            WriteWindow again;
            again.setNotifier([](const QString &, const QString &) {});
            again.show();
            again.setDocument(open(saved), QString());
            QCOMPARE(insertedCells(*again.document()), cellsMarked);
            again.act(QStringLiteral("review.rejectAll"))->trigger();
            const QByteArray rejected = documentXml(savedByWindow(again));
            QVERIFY2(rejected == before, qPrintable(QString::fromUtf8(rejected) + "\n\n" + QString::fromUtf8(before)));
        }
        {
            WriteWindow again;
            again.setNotifier([](const QString &, const QString &) {});
            again.show();
            again.setDocument(open(saved), QString());
            again.act(QStringLiteral("review.acceptAll"))->trigger();
            const QByteArray accepted = documentXml(savedByWindow(again));
            QVERIFY2(!accepted.contains("Change") && !accepted.contains("cellIns"), accepted.constData());
            QCOMPARE(savedTables(accepted)[0].columns, columnsNow);
            QVERIFY2(savedTables(accepted)[0].valid(), accepted.constData());
        }
    }

    void aColumnPutInWithTrackingOnIsRecordedAndRejectGivesBackTheTable()
    {
        columnChecks(plainColumns(), "b1", 2, 3, 4, [](WriteWindow &w) { w.act(QStringLiteral("table.insertRight"))->trigger(); });
        columnChecks(plainColumns(), "a2", 2, 3, 4, [](WriteWindow &w) { w.act(QStringLiteral("table.insertLeft"))->trigger(); });
        columnChecks(plainColumns(), "c1", 2, 3, 4, [](WriteWindow &w) { w.act(QStringLiteral("table.insertRight"))->trigger(); });   // (after the last)
    }

    void aColumnPutInInsideACellJoinedAcrossIsRecordedAndRejectGivesBackTheTable()
    {
        // Inside the second row's second cell: the first row's joined cell is a column wider and has no new cell (the other cell's change says what it was).
        columnChecks(acrossColumns(), "b2", 1, 3, 4, [](WriteWindow &w) { w.act(QStringLiteral("table.insertRight"))->trigger(); });
        // Before the joined cell's first column: each row has a cell put in.
        columnChecks(acrossColumns(), "b2", 2, 3, 4, [](WriteWindow &w) { w.act(QStringLiteral("table.insertLeft"))->trigger(); });
    }

    void aColumnPutInBesideACellJoinedDownIsRecordedAndRejectGivesBackTheTable()
    {
        columnChecks(downColumns(), "b1", 2, 3, 4, [](WriteWindow &w) { w.act(QStringLiteral("table.insertLeft"))->trigger(); });
        columnChecks(downColumns(), "a1", 2, 3, 4, [](WriteWindow &w) { w.act(QStringLiteral("table.insertRight"))->trigger(); });
        columnChecks(downColumns(), "a1", 2, 3, 4, [](WriteWindow &w) { w.act(QStringLiteral("table.insertLeft"))->trigger(); });
    }

    void severalColumnsPutInTogetherAreRecordedAndSettleTogether()
    {
        columnChecks(plainColumns(), "b1", 6, 3, 6, [](WriteWindow &w) {
            QTextCursor c = w.view()->cursor();
            insertTableColumns(*w.document(), c, true, 3);
        });
        columnChecks(acrossColumns(), "b2", 6, 3, 6, [](WriteWindow &w) {
            QTextCursor c = w.view()->cursor();
            insertTableColumns(*w.document(), c, false, 3);
        });
    }

    // Cells pasted as new columns (their own command, which puts the columns in first) are recorded as columns put in, and Reject takes them out with their words.
    void cellsPastedAsNewColumnsAreRecordedAsColumnsPutIn()
    {
        WriteWindow w;
        setUpColumnWindow(w, plainColumns(), false);
        WriteDoc *doc = w.document();
        const QByteArray before = documentXml(doc->toDocx());
        doc->setTrackChanges(true);
        office::wml::ClipTable clip;
        clip.rows.push_back(QStringList{QStringLiteral("p1"), QStringLiteral("q1")});
        clip.rows.push_back(QStringList{QStringLiteral("p2"), QStringLiteral("q2")});
        QTextCursor c = inParagraph(*doc, "b1");
        QVERIFY(pasteCellsAsColumns(*doc, c, clip));
        const QByteArray saved = savedByWindow(w);
        QCOMPARE(count(documentXml(saved), "<w:cellIns "), 4);
        QCOMPARE(gridColumnsInRecord(documentXml(saved)), 3);
        QCOMPARE(savedTables(documentXml(saved))[0].columns, 5);
        auto again = open(saved);
        QVERIFY(again);
        rejectAll(*again);
        QVERIFY2(documentXml(again->toDocx()) == before, documentXml(again->toDocx()).constData());
    }

    // ---- Rejecting and accepting a column put in (review fixes)

    // A table that arrives in a file with a third column: `marked[r]` says whether row r has its third cell marked as put in; the grid's record keeps `gridWas` columns; `third[r]` is the
    // third cell's paragraph (empty: a plain one); `first[r]` is the first cell's paragraph (empty: a plain one).
    static QByteArray arrivedColumns(const QVector<bool> &marked, int gridWas, const QVector<QByteArray> &third = {}, const QVector<QByteArray> &first = {})
    {
        QByteArray grid = "<w:gridCol w:w=\"2000\"/><w:gridCol w:w=\"2000\"/><w:gridCol w:w=\"2000\"/>", was;
        for (int i = 0; i < gridWas; ++i) was += "<w:gridCol w:w=\"2000\"/>";
        QByteArray out = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid>" + grid + "<w:tblGridChange w:id=\"50\"><w:tblGrid>" + was + "</w:tblGrid></w:tblGridChange></w:tblGrid>";
        auto cell = [](const QByteArray &props, const QByteArray &content) { return "<w:tc><w:tcPr><w:tcW w:w=\"2000\" w:type=\"dxa\"/>" + props + "</w:tcPr>" + content + "</w:tc>"; };
        for (int r = 0; r < marked.size(); ++r) {
            const QByteArray name = QByteArray::number(r + 1);
            out += "<w:tr>" + cell({}, r < first.size() && !first[r].isEmpty() ? first[r] : para(run(("a" + name).constData()))) + cell({}, para(run(("b" + name).constData())));
            out += cell(marked[r] ? revTag("cellIns", 60 + r) : QByteArray(), r < third.size() && !third[r].isEmpty() ? third[r] : para(run(("c" + name).constData()))) + "</w:tr>";
        }
        return out + "</w:tbl>" + para(run("after"));
    }
    static QByteArray reopenedAfter(const QByteArray &body, bool accept, bool tracking, QString *notice = nullptr, int *revisionsLeft = nullptr)
    {
        auto doc = open(makeDocx(body));
        if (!doc) return QByteArray();
        doc->setReviewer(QStringLiteral("Ann"), QStringLiteral("A"));
        doc->setTrackChanges(tracking);
        accept ? acceptAll(*doc) : rejectAll(*doc);
        if (notice) *notice = doc->tableNotice;
        if (revisionsLeft) *revisionsLeft = documentRevisionCount(*doc);
        return documentXml(doc->toDocx());
    }

    // The trigger: a table with an inserted row and an inserted column, Track Changes on, Reject All.
    void rejectingAColumnWithTrackingOnInATableThatAlsoHasAnInsertedRowGivesBackTheTable()
    {
        WriteWindow w;
        setUpColumnWindow(w, plainColumns(), false);
        WriteDoc *doc = w.document();
        const QByteArray before = documentXml(doc->toDocx());
        doc->setTrackChanges(true);
        w.view()->setCursor(inParagraph(*doc, "a1"));
        w.refreshNow();
        w.act(QStringLiteral("table.insertBelow"))->trigger();
        w.view()->setCursor(inParagraph(*doc, "b1"));
        w.refreshNow();
        w.act(QStringLiteral("table.insertRight"))->trigger();
        const QByteArray marked = savedByWindow(w);
        QCOMPARE(count(documentXml(marked), "<w:cellIns "), 3);
        auto again = open(marked);
        QVERIFY(again);
        again->setReviewer(QStringLiteral("Ann"), QStringLiteral("A"));
        again->setTrackChanges(true);
        rejectAll(*again);
        QVERIFY2(documentXml(again->toDocx()) == before, documentXml(again->toDocx()).constData());
    }

    // A cell of the column is in a content control that is locked: the column stays, with every one of its changes in the list, and the person is told.
    void aColumnWithALockedCellIsNotRejectedAndKeepsItsChanges()
    {
        const QByteArray locked = para("<w:sdt><w:sdtPr><w:lock w:val=\"sdtContentLocked\"/></w:sdtPr><w:sdtContent>" + run("L") + "</w:sdtContent></w:sdt>");
        const QByteArray body = arrivedColumns({true, true}, 2, {QByteArray(), locked});
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        const int changes = documentRevisionCount(*doc);
        QVERIFY(changes >= 3);
        rejectAll(*doc);
        QVERIFY2(!doc->tableNotice.isEmpty(), "the person is told");
        const QByteArray xml = documentXml(doc->toDocx());
        QCOMPARE(savedTables(xml)[0].columns, 3);
        QCOMPARE(count(xml, "<w:cellIns "), 2);
        QCOMPARE(documentRevisionCount(*doc), changes);
    }

    // A change inside a table inside the table does not stop the column from going as a column.
    void aColumnGoesWholeInATableThatHasAChangeInATableInsideIt()
    {
        const QByteArray nested = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/><w:tblPrChange" + rev(70) + "><w:tblPr/></w:tblPrChange></w:tblPr><w:tblGrid><w:gridCol w:w=\"1000\"/></w:tblGrid><w:tr><w:tc><w:tcPr><w:tcW w:w=\"1000\" w:type=\"dxa\"/></w:tcPr>" +
                                  para(run("n")) + "</w:tc></w:tr></w:tbl>" + para(run("m"));
        for (const bool middle : {true, false}) {
            QByteArray body = arrivedColumns({true, true, true}, 2, {}, {QByteArray(), nested, QByteArray()});
            if (!middle) body = arrivedColumns({true, true, true}, 2, {}, {QByteArray(), QByteArray(), nested});
            const QByteArray xml = reopenedAfter(body, false, false);
            QVERIFY2(!xml.contains("cellIns") && !xml.contains("tblGridChange") && !xml.contains("tblPrChange"), xml.constData());
            const QVector<SavedTable> tables = savedTables(xml);
            QVERIFY2(tables.size() == 1 && tables[0].columns == 2 && tables[0].valid(), xml.constData());
        }
    }

    // A column of a table that arrives in a file with the most cells it can have is looked at in a few steps, and goes.
    void aColumnOfAVeryBigTableThatArrivesInAFileGoesInFewSteps()
    {
        const int rows = 100, columns = 256, marked = 10;
        QByteArray was, now;
        for (int i = 0; i < columns; ++i) now += "<w:gridCol w:w=\"100\"/>";
        for (int i = 0; i < columns - marked; ++i) was += "<w:gridCol w:w=\"100\"/>";
        QByteArray body = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid>" + now + "<w:tblGridChange w:id=\"50\"><w:tblGrid>" + was + "</w:tblGrid></w:tblGridChange></w:tblGrid>";
        for (int r = 0; r < rows; ++r) {
            body += "<w:tr>";
            for (int c = 0; c < columns; ++c)
                body += "<w:tc><w:tcPr><w:tcW w:w=\"100\" w:type=\"dxa\"/>" + (c >= columns - marked ? revTag("cellIns", 100 + r * marked + c - (columns - marked)) : QByteArray()) + "</w:tcPr><w:p/></w:tc>";
            body += "</w:tr>";
        }
        body += "</w:tbl>" + para(run("after"));
        const QByteArray xml = reopenedAfter(body, false, false);
        QVERIFY2(!xml.contains("cellIns") && !xml.contains("tblGridChange"), "settled");
        const QVector<SavedTable> tables = savedTables(xml);
        QVERIFY(tables.size() == 1 && tables[0].columns == columns - marked && tables[0].valid());
        const qint64 steps = columnSettleStepsForTest();
        QVERIFY2(steps > 0 && steps <= kMostColumnSettleStepsPerCell * rows * columns + kColumnSettleStepsAtLeast, qPrintable(QString::number(steps)));
        // Every column marked in every row: not a column that can go (the grid says none were there), looked at in no more steps.
        body.replace(">\", \"\"", ">");
        QByteArray all = body;
        all.replace("<w:tcPr><w:tcW w:w=\"100\" w:type=\"dxa\"/></w:tcPr>", "<w:tcPr><w:tcW w:w=\"100\" w:type=\"dxa\"/>" + revTag("cellIns", 90000) + "</w:tcPr>");
        reopenedAfter(all, false, false);
        QVERIFY(columnSettleStepsForTest() <= kMostColumnSettleStepsPerCell * rows * columns + kColumnSettleStepsAtLeast);
    }

    // A grid that holds the record of an earlier grid (one, two, or, in a damaged file, records inside records as deep as a file can go and keep its table) is read
    // whole: after a change that reads the table's start again from its bytes (a cell shaded), columns put in one after another leave a table that reads, with the
    // file's record kept as it was.
    void columnsPutInOneAfterAnotherKeepAGridThatHoldsARecordWhole()
    {
        for (const int records : {1, 2, 120}) {
            QByteArray held;
            for (int i = 0; i < records; ++i) held += "<w:tblGridChange w:id=\"" + QByteArray::number(50 + i) + "\"><w:tblGrid><w:gridCol w:w=\"1000\"/><w:gridCol w:w=\"2000\"/><w:gridCol w:w=\"3000\"/>";
            for (int i = 0; i < records; ++i) held += "</w:tblGrid></w:tblGridChange>";
            QByteArray body = plainColumns();
            body.replace("</w:tblGrid>", held + "</w:tblGrid>");
            WriteWindow w;
            setUpColumnWindow(w, body, false);
            WriteDoc *doc = w.document();
            QTextCursor shaded = inParagraph(*doc, "a2");
            setShading(*doc, shaded, QColor(255, 0, 0));
            doc->setTrackChanges(true);
            for (int i = 0; i < 2; ++i) {
                w.view()->setCursor(inParagraph(*doc, "b1"));
                w.refreshNow();
                w.act(QStringLiteral("table.insertRight"))->trigger();
                QVERIFY2(doc->tableNotice.isEmpty(), qPrintable(doc->tableNotice));
            }
            const QByteArray saved = savedByWindow(w), xml = documentXml(saved);
            QVERIFY2(xml.contains(held), xml.constData());
            QCOMPARE(count(xml, "<w:tblGridChange "), records);
            QVector<SavedTable> tables = savedTables(xml);
            QVERIFY2(tables.size() == 1 && tables[0].columns == 5 && tables[0].valid(), xml.constData());
            QCOMPARE(tables[0].rows[0], (QStringList{QStringLiteral("a1"), QStringLiteral("b1"), QString(), QString(), QStringLiteral("c1")}));
            auto again = open(saved);
            QVERIFY(again);
            tables = savedTables(documentXml(again->toDocx()));
            QVERIFY(tables.size() == 1 && tables[0].columns == 5 && tables[0].valid());
        }
    }

    // A damaged file with records of the grid inside each other far deeper than any file goes opens, says so, and keeps the table's words.
    void aGridWithRecordsInsideRecordsFarDeeperThanAnyFileOpens()
    {
        const int records = 10000;
        QByteArray held;
        for (int i = 0; i < records; ++i) held += "<w:tblGridChange w:id=\"" + QByteArray::number(50 + i) + "\"><w:tblGrid><w:gridCol w:w=\"1000\"/>";
        for (int i = 0; i < records; ++i) held += "</w:tblGrid></w:tblGridChange>";
        QByteArray body = plainColumns();
        body.replace("</w:tblGrid>", held + "</w:tblGrid>");
        QString err;
        QStringList notes;
        auto doc = WriteDoc::fromDocx(makeDocx(body), &err, &notes);
        QVERIFY2(doc, qPrintable(err));
        QVERIFY(!notes.isEmpty());
        QVERIFY(doc->leftSomethingOut());
        const QString text = doc->story()->toPlainText();
        for (const char *word : {"a1", "b1", "c1", "a2", "b2", "c2", "after"}) QVERIFY2(text.contains(QLatin1String(word)), qPrintable(text));
        auto again = open(doc->toDocx());
        QVERIFY(again);
    }

    // Ann puts the column in, Bob types in one of its cells: rejecting only Ann's changes leaves the column, with Bob's words, and says why.
    void aColumnThatHoldsAnotherPersonsChangesIsNotRejectedWithOnlyTheFirstPersonsChanges()
    {
        const QByteArray bob = para("<w:ins" + rev(81, "Bob") + ">" + run("bob") + "</w:ins>");
        auto doc = open(makeDocx(arrivedColumns({true, true}, 2, {QByteArray(), bob})));
        QVERIFY(doc);
        QVector<Revision> hers;
        for (const Revision &r : revisionsIn(doc->story()))
            if (r.author == QLatin1String("Ann") || r.author.isEmpty()) hers.push_back(r);   // (the grid's record has no person)
        QVERIFY(!hers.isEmpty());
        resolveRevisions(*doc, doc->story(), hers, false);
        QVERIFY2(!doc->tableNotice.isEmpty(), "the person is told");
        const QByteArray xml = documentXml(doc->toDocx());
        QCOMPARE(savedTables(xml)[0].columns, 3);
        QCOMPARE(count(xml, "<w:cellIns "), 2);
        QVERIFY(xml.contains("bob"));
        // Her cells alone (not the grid's record, which has no person): the cell with his words stays, with her mark on it.
        {
            auto other = open(makeDocx(arrivedColumns({true, true}, 2, {QByteArray(), bob})));
            QVERIFY(other);
            QVector<Revision> only;
            for (const Revision &r : revisionsIn(other->story()))
                if (r.author == QLatin1String("Ann")) only.push_back(r);
            resolveRevisions(*other, other->story(), only, false);
            const QByteArray left = documentXml(other->toDocx());
            QVERIFY2(left.contains("bob") && count(left, "<w:cellIns ") == 1, left.constData());
            QVERIFY(!other->tableNotice.isEmpty());
        }
        // Everyone's changes rejected: the column goes, with the words.
        rejectAll(*doc);
        QCOMPARE(savedTables(documentXml(doc->toDocx()))[0].columns, 2);
        QVERIFY(!documentXml(doc->toDocx()).contains("bob"));
    }

    // One Undo gives back what Reject All or Accept All of a column put in did, marks and all.
    void undoingRejectOrAcceptOfColumnsPutInIsOneStep()
    {
        for (const bool accept : {false, true}) {
            WriteWindow w;
            setUpColumnWindow(w, plainColumns(), true);
            WriteDoc *doc = w.document();
            w.view()->setCursor(inParagraph(*doc, "b1"));
            w.refreshNow();
            QTextCursor c = w.view()->cursor();
            insertTableColumns(*doc, c, true, 3);
            const QByteArray marked = documentXml(doc->toDocx());
            QVERIFY(marked.contains("cellIns"));
            QVERIFY(accept ? acceptAll(*doc) > 0 : rejectAll(*doc) > 0);
            QVERIFY(documentXml(doc->toDocx()) != marked);
            QVERIFY(doc->undo());
            QVERIFY2(documentXml(doc->toDocx()) == marked, accept ? "accept" : "reject");
            QVERIFY(doc->redo());
            QVERIFY(doc->undo());
            QVERIFY2(documentXml(doc->toDocx()) == marked, accept ? "accept, again" : "reject, again");
        }
    }

    // A file with the column marked in only some rows is settled cell by cell, as before: the rows that are marked lose the cell.
    void aColumnMarkedInOnlySomeRowsOfAFileIsSettledCellByCell()
    {
        const QByteArray xml = reopenedAfter(arrivedColumns({true, false}, 2), false, false);
        const QVector<SavedTable> tables = savedTables(xml);
        QVERIFY2(tables.size() == 1, xml.constData());
        QCOMPARE(tables[0].rows[0], (QStringList{"a1", "b1"}));
        QCOMPARE(tables[0].rows[1], (QStringList{"a2", "b2", "c2"}));
        QVERIFY2(!xml.contains("cellIns"), xml.constData());
        const QByteArray accepted = reopenedAfter(arrivedColumns({true, false}, 2), true, false);
        QCOMPARE(savedTables(accepted)[0].rows[0], (QStringList{"a1", "b1", "c1"}));
        QVERIFY2(!accepted.contains("cellIns"), accepted.constData());
    }

    // A grid record that holds the grid as it is now (written by an earlier build) is not read as the old grid: nothing is taken out as a column, and every row keeps its cells.
    void aGridRecordThatHoldsTheNewGridIsSettledAsBefore()
    {
        const QByteArray body = arrivedColumns({true, true}, 3);
        const QByteArray accepted = reopenedAfter(body, true, false);
        QVERIFY2(!accepted.contains("Change") && !accepted.contains("cellIns"), accepted.constData());
        QCOMPARE(savedTables(accepted)[0].columns, 3);
        QVERIFY(savedTables(accepted)[0].valid());
        const QByteArray rejected = reopenedAfter(body, false, false);
        QVERIFY2(!rejected.contains("cellIns"), rejected.constData());
        // (As the old meaning has it: the cells go and the column stays as room the rows leave.)
        const QVector<SavedTable> tables = savedTables(rejected);
        QVERIFY2(tables.size() == 1 && tables[0].columns == 3 && tables[0].valid() && tables[0].rows[0] == QStringList({"a1", "b1"}), rejected.constData());
    }

    void aColumnPutInWithTrackingOffRecordsNothing()
    {
        WriteWindow w;
        setUpColumnWindow(w, plainColumns(), false);
        w.view()->setCursor(inParagraph(*w.document(), "b1"));
        w.refreshNow();
        w.act(QStringLiteral("table.insertRight"))->trigger();
        const QByteArray xml = documentXml(savedByWindow(w));
        QVERIFY2(!xml.contains("Change") && !xml.contains("cellIns"), xml.constData());
        QCOMPARE(savedTables(xml)[0].columns, 4);
        QCOMPARE(documentRevisionCount(*w.document()), 0);
    }

    // The most rows a tracked column marks: a taller table is refused whole, with a notice, and nothing is changed.
    void aColumnIsNotPutInAtTheLimitOfTrackedRows()
    {
        QVector<QVector<ColCell>> rows;
        for (int i = 0; i < 5001; ++i) rows.push_back({{1000, {}, "x"}});
        const QByteArray body = columnTable({1000}, rows);
        WriteWindow w;
        setUpColumnWindow(w, body, false);
        WriteDoc *doc = w.document();
        const QByteArray before = documentXml(doc->toDocx());
        doc->setTrackChanges(true);
        QTextCursor c(doc->story());
        c.setPosition(doc->story()->begin().position() + 1);
        insertTableColumn(*doc, c, true);
        QVERIFY(!doc->tableNotice.isEmpty());
        QVERIFY2(documentXml(doc->toDocx()) == before && !doc->canUndo(), "nothing is changed");
        // (The same table with Track Changes off takes the column.)
        doc->setTrackChanges(false);
        insertTableColumn(*doc, c, true);
        QCOMPARE(savedTables(documentXml(doc->toDocx()))[0].columns, 2);
    }

    // ---- a person's change of a section's properties is recorded (core/sectionrecord.cpp)

    // A one-section document with its own margins (twentieths of a point; nothing of the machine's paper or printer is read).
    std::unique_ptr<WriteDoc> sectionDocument(bool tracking)
    {
        auto doc = open(makeDocx(para(run("one")) + "<w:sectPr><w:pgSz w:w=\"12240\" w:h=\"15840\"/><w:pgMar w:top=\"1000\" w:right=\"1100\" w:bottom=\"1200\" w:left=\"1300\" w:header=\"600\" w:footer=\"650\" w:gutter=\"0\"/></w:sectPr>"));
        if (!doc) return nullptr;
        doc->setReviewer(QStringLiteral("Zed"), QString());
        doc->setTrackChanges(tracking);
        return doc;
    }

    static void changeMargins(WriteDoc &doc, double left, double top)
    {
        const SectionSetup before = pageSetupOf(doc.sectionProps(0), doc.differentOddEven());
        SectionSetup after = before;
        after.left = left;
        after.top = top;
        QCOMPARE(applyPageSetup(doc, 0, PageSetupScope::ThisSection, before, after), 1);
    }

    static void verifyOldMargins(const WriteDoc &doc)
    {
        const office::wml::SectionProps p = doc.sectionProps(0);
        QCOMPARE(p.top, 1000);
        QCOMPARE(p.right, 1100);
        QCOMPARE(p.bottom, 1200);
        QCOMPARE(p.left, 1300);
        QCOMPARE(p.header, 600);
        QCOMPARE(p.footer, 650);
        QCOMPARE(p.pageW, 12240);
    }

    void changingMarginsWithTrackingOnRecordsOneChangeAndRejectingRestoresEveryOldValue()
    {
        auto doc = sectionDocument(true);
        QVERIFY(doc);
        changeMargins(*doc, 100, 50);
        QCOMPARE(doc->sectionProps(0).left, 2000);
        QCOMPARE(doc->sectionProps(0).top, 1000);
        const QVector<Revision> list = revisionsIn(doc->story());
        QCOMPARE(list.size(), 1);
        QCOMPARE(list[0].kind, Revision::SectionFormat);
        QCOMPARE(list[0].author, QStringLiteral("Zed"));
        QCOMPARE(documentRevisionCount(*doc), 1);
        QCOMPARE(rejectAll(*doc), 1);
        verifyOldMargins(*doc);
        QCOMPARE(documentRevisionCount(*doc), 0);
        QVERIFY2(!documentXml(doc->toDocx()).contains("sectPrChange"), "the record is gone");
    }

    void acceptingASectionRecordKeepsTheNewValuesAndRemovesTheRecord()
    {
        auto doc = sectionDocument(true);
        QVERIFY(doc);
        changeMargins(*doc, 100, 50);
        QCOMPARE(acceptAll(*doc), 1);
        QCOMPARE(doc->sectionProps(0).left, 2000);
        QCOMPARE(doc->sectionProps(0).top, 1000);
        QCOMPARE(documentRevisionCount(*doc), 0);
        QVERIFY(!documentXml(doc->toDocx()).contains("sectPrChange"));
    }

    void twoChangesToTheSameSectionBeforeSettlingKeepTheOriginalValuesInOneRecord()
    {
        auto doc = sectionDocument(true);
        QVERIFY(doc);
        changeMargins(*doc, 100, 50);
        changeMargins(*doc, 30, 20);
        QCOMPARE(doc->sectionProps(0).left, 600);
        const QByteArray x = documentXml(doc->toDocx());
        QCOMPARE(x.count("<w:sectPrChange"), 1);
        QCOMPARE(revisionsIn(doc->story()).size(), 1);
        QCOMPARE(rejectAll(*doc), 1);
        verifyOldMargins(*doc);
    }

    void changingASectionWithTrackingOffRecordsNothing()
    {
        auto doc = sectionDocument(false);
        QVERIFY(doc);
        changeMargins(*doc, 100, 50);
        QCOMPARE(doc->sectionProps(0).left, 2000);
        QCOMPARE(documentRevisionCount(*doc), 0);
        QVERIFY(!documentXml(doc->toDocx()).contains("sectPrChange"));
    }

    void aRecordedSectionChangeSurvivesSaveAndOpenAndStillRejects()
    {
        auto doc = sectionDocument(true);
        QVERIFY(doc);
        changeMargins(*doc, 100, 50);
        auto again = open(doc->toDocx());
        QVERIFY(again);
        QCOMPARE(documentRevisionCount(*again), 1);
        QCOMPARE(again->sectionProps(0).left, 2000);
        QCOMPARE(rejectAll(*again), 1);
        verifyOldMargins(*again);
    }

    void oneUndoTakesBackASectionChangeAndItsRecordTogether()
    {
        auto doc = sectionDocument(true);
        QVERIFY(doc);
        changeMargins(*doc, 100, 50);
        QCOMPARE(documentRevisionCount(*doc), 1);
        QVERIFY(doc->undo());
        verifyOldMargins(*doc);
        QCOMPARE(documentRevisionCount(*doc), 0);
        QVERIFY(!documentXml(doc->toDocx()).contains("sectPrChange"));
    }

    void columnsAndAMarginPresetAndTheRibbonsOrientationAreRecordedAndRejectedToo()
    {
        auto doc = sectionDocument(true);
        QVERIFY(doc);
        ColumnSetup cols;
        cols.count = 2;
        QCOMPARE(applyToSections(*doc, 0, false, [cols](office::wml::SectionProps *p) { setColumnSetup(p, cols); }), 1);
        QCOMPARE(doc->sectionProps(0).cols, 2);
        QCOMPARE(documentRevisionCount(*doc), 1);
        QVERIFY(applyMarginPreset(*doc, *marginPreset(QStringLiteral("narrow"))) > 0);
        QCOMPARE(documentXml(doc->toDocx()).count("<w:sectPrChange"), 1);
        QCOMPARE(rejectAll(*doc), 1);
        verifyOldMargins(*doc);
        QCOMPARE(doc->sectionProps(0).cols, 1);
        // The Layout tab's Landscape button.
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(sectionDocument(true), QString());
        w.act(QStringLiteral("layout.landscape"))->trigger();
        QCOMPARE(w.document()->sectionProps(0).pageW, 15840);
        QCOMPARE(documentRevisionCount(*w.document()), 1);
        QCOMPARE(rejectAll(*w.document()), 1);
        QCOMPARE(w.document()->sectionProps(0).pageW, 12240);
        QCOMPARE(w.document()->sectionProps(0).orient.isEmpty() || w.document()->sectionProps(0).orient == QStringLiteral("portrait"), true);
    }

    // The document-wide settings that the margin presets and Page Setup also change (mirror margins, different odd and even pages) are not recorded, and the window says so.
    void turningMirrorMarginsOnWithTrackingOnSaysTheSettingWasNotRecorded()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(sectionDocument(true), QString());
        w.statusBar()->clearMessage();
        w.act(QStringLiteral("layout.margins.mirrored"))->trigger();
        QVERIFY(w.document()->mirrorMargins());
        QCOMPARE(w.statusBar()->currentMessage(), untrackedNoticeText());
        QCOMPARE(documentRevisionCount(*w.document()), 1);   // (the section's margins are recorded; the setting is not)
        QCOMPARE(rejectAll(*w.document()), 1);
        QVERIFY(w.document()->mirrorMargins());
    }

    void aPresetThatTurnsMirrorMarginsOffSaysSoAndOneThatChangesOnlyTheSectionDoesNot()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(sectionDocument(false), QString());
        w.document()->setMirrorMargins(true);
        w.document()->setTrackChanges(true);
        w.statusBar()->clearMessage();
        w.act(QStringLiteral("layout.margins.wide"))->trigger();
        QVERIFY(!w.document()->mirrorMargins());
        QCOMPARE(w.statusBar()->currentMessage(), untrackedNoticeText());
        QCOMPARE(documentRevisionCount(*w.document()), 1);
        // A covered preset under the same prefix, with nothing else to change, records and says nothing.
        w.setDocument(sectionDocument(true), QString());
        w.statusBar()->clearMessage();
        w.act(QStringLiteral("layout.margins.narrow"))->trigger();
        QVERIFY(w.statusBar()->currentMessage().isEmpty());
        QCOMPARE(documentRevisionCount(*w.document()), 1);
        QCOMPARE(w.document()->sectionProps(0).left, 720);
        QCOMPARE(rejectAll(*w.document()), 1);
        verifyOldMargins(*w.document());
    }

    void pageSetupThatTurnsOnDifferentOddAndEvenPagesWithTrackingOnSaysTheSettingWasNotRecorded()
    {
        WriteWindow w;
        w.setNotifier([](const QString &, const QString &) {});
        w.resize(900, 700);
        w.show();
        w.setDocument(sectionDocument(true), QString());
        WriteDoc *doc = w.document();
        const SectionSetup before = pageSetupOf(doc->sectionProps(0), doc->differentOddEven());
        SectionSetup after = before;
        after.differentOddEven = true;
        w.statusBar()->clearMessage();
        QVERIFY(applyPageSetup(*doc, 0, PageSetupScope::ThisSection, before, after) > 0);
        QVERIFY(doc->differentOddEven());
        QCOMPARE(w.statusBar()->currentMessage(), untrackedNoticeText());
        QCOMPARE(documentRevisionCount(*doc), 0);   // (nothing of the section changed: no record)
    }

    void changingASectionBackToItsEarlierPropertiesLeavesTheRecordAndRejectingItDoesNoHarm()
    {
        auto doc = sectionDocument(true);
        QVERIFY(doc);
        changeMargins(*doc, 100, 50);
        changeMargins(*doc, 1300 / 20.0, 1000 / 20.0);
        verifyOldMargins(*doc);
        QCOMPARE(documentRevisionCount(*doc), 1);   // (the record stays: it holds the same properties the section has)
        QCOMPARE(rejectAll(*doc), 1);
        verifyOldMargins(*doc);
        QCOMPARE(documentRevisionCount(*doc), 0);
        QVERIFY(!documentXml(doc->toDocx()).contains("sectPrChange"));
    }

    // ---------------------------------------------------------------- A column or cells taken out by a person with Track Changes on

    static int deletedCells(WriteDoc &doc)
    {
        int n = 0;
        for (const Revision &r : revisionsIn(doc.story())) n += r.kind == Revision::CellDeleted;
        return n;
    }
    // A table that arrives in a file with a third column: `marked[r]` says whether row r has its third cell marked as deleted; `third[r]` and `first[r]` are the paragraphs of the third and first
    // cells (empty: a plain one).
    static QByteArray arrivedDeleted(const QVector<bool> &marked, const QVector<QByteArray> &third = {}, const QVector<QByteArray> &first = {}, const char *who = "Ann")
    {
        QByteArray out = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"2000\"/><w:gridCol w:w=\"2000\"/><w:gridCol w:w=\"2000\"/></w:tblGrid>";
        auto cell = [](const QByteArray &props, const QByteArray &content) { return "<w:tc><w:tcPr><w:tcW w:w=\"2000\" w:type=\"dxa\"/>" + props + "</w:tcPr>" + content + "</w:tc>"; };
        for (int r = 0; r < marked.size(); ++r) {
            const QByteArray name = QByteArray::number(r + 1);
            out += "<w:tr>" + cell({}, r < first.size() && !first[r].isEmpty() ? first[r] : para(run(("a" + name).constData()))) + cell({}, para(run(("b" + name).constData())));
            out += cell(marked[r] ? revTag("cellDel", 60 + r, who) : QByteArray(), r < third.size() && !third[r].isEmpty() ? third[r] : para(run(("c" + name).constData()))) + "</w:tr>";
        }
        return out + "</w:tbl>" + para(run("after"));
    }

    // Deletes the columns of the cells from `from` to `to` ("" for the one cell) with the window's command, and checks what is recorded: the cells stay with a mark each, the grid is as it was, one Undo
    // takes it back, and the saved file read again settles from the marks: Reject All gives the bytes back, Accept All takes the columns out and leaves the rows `rowsAfter`.
    void deleteColumnChecks(const QByteArray &body, const char *from, const char *to, int cellsMarked, int columnsGone, const QVector<QStringList> &rowsAfter)
    {
        WriteWindow w;
        setUpColumnWindow(w, body, false);
        WriteDoc *doc = w.document();
        const QByteArray before = documentXml(doc->toDocx());
        const SavedTable table = savedTables(before)[0];
        doc->setTrackChanges(true);
        QTextCursor c = inParagraph(*doc, from);
        if (*to) c.setPosition(inParagraph(*doc, to).block().position() + 1, QTextCursor::KeepAnchor);
        w.view()->setCursor(c);
        w.refreshNow();
        QVERIFY(w.act(QStringLiteral("table.deleteColumns"))->isEnabled());
        w.statusBar()->clearMessage();
        w.act(QStringLiteral("table.deleteColumns"))->trigger();
        QVERIFY2(doc->tableNotice.isEmpty(), qPrintable(doc->tableNotice));
        QVERIFY2(w.statusBar()->currentMessage() != untrackedNoticeText(), "it was recorded");
        QCOMPARE(deletedCells(*doc), cellsMarked);
        const QByteArray saved = savedByWindow(w);
        const QByteArray xml = documentXml(saved);
        QCOMPARE(count(xml, "<w:cellDel "), cellsMarked);
        QVERIFY2(!xml.contains("tblGridChange"), "the grid is as it was until the change is accepted");
        const SavedTable now = savedTables(xml)[0];
        QCOMPARE(now.columns, table.columns);
        QCOMPARE(now.rows, table.rows);   // (every cell and its words are still there)
        QVERIFY2(now.valid(), xml.constData());
        // (one step)
        QVERIFY(doc->undo());
        QVERIFY2(documentXml(doc->toDocx()) == before && !doc->canUndo(), documentXml(doc->toDocx()).constData());
        {
            WriteWindow again;
            again.setNotifier([](const QString &, const QString &) {});
            again.show();
            again.setDocument(open(saved), QString());
            QCOMPARE(deletedCells(*again.document()), cellsMarked);   // (the marks are in the saved file)
            again.act(QStringLiteral("review.rejectAll"))->trigger();
            const QByteArray rejected = documentXml(savedByWindow(again));
            QVERIFY2(rejected == before, qPrintable(QString::fromUtf8(rejected) + "\n\n" + QString::fromUtf8(before)));
        }
        {
            WriteWindow again;
            again.setNotifier([](const QString &, const QString &) {});
            again.show();
            again.setDocument(open(saved), QString());
            again.act(QStringLiteral("review.acceptAll"))->trigger();
            const QByteArray accepted = documentXml(savedByWindow(again));
            QVERIFY2(!accepted.contains("Change") && !accepted.contains("cellDel"), accepted.constData());
            const SavedTable after = savedTables(accepted)[0];
            QCOMPARE(after.columns, table.columns - columnsGone);
            QVERIFY2(after.valid(), accepted.constData());
            QCOMPARE(after.rows, rowsAfter);
        }
    }

    void aColumnDeletedWithTrackingOnStaysAsDeletedCellsAndRejectGivesBackTheTable()
    {
        deleteColumnChecks(plainColumns(), "b1", "", 2, 1, {{"a1", "c1"}, {"a2", "c2"}});
        deleteColumnChecks(plainColumns(), "a2", "", 2, 1, {{"b1", "c1"}, {"b2", "c2"}});
        deleteColumnChecks(plainColumns(), "c1", "", 2, 1, {{"a1", "b1"}, {"a2", "b2"}});
    }

    // A cell joined across the column is not a deleted cell: it stays, one column narrower once the change is accepted.
    void aColumnDeletedInsideACellJoinedAcrossLeavesThatCellUnmarkedAndNarrowerOnceAccepted()
    {
        deleteColumnChecks(acrossColumns(), "b2", "", 1, 1, {{"a1", "b1"}, {"a2", "c2"}});
        deleteColumnChecks(acrossColumns(), "c2", "", 1, 1, {{"a1", "b1"}, {"a2", "b2"}});
    }

    // A cell joined down is marked in each of its rows (the first and the rows it goes on through).
    void aColumnDeletedThroughACellJoinedDownMarksEveryRowsCell()
    {
        deleteColumnChecks(downColumns(), "a1", "", 2, 1, {{"b1", "c1"}, {"b2", "c2"}});
        deleteColumnChecks(downColumns(), "b1", "", 2, 1, {{"a1", "c1"}, {"", "c2"}});
    }

    void severalColumnsDeletedTogetherAreMarkedAndSettleTogether()
    {
        deleteColumnChecks(plainColumns(), "b1", "c1", 4, 2, {{"a1"}, {"a2"}});
        deleteColumnChecks(acrossColumns(), "b2", "c2", 3, 2, {{"a1"}, {"a2"}});
    }

    // Delete Cells (shift left) is recorded with the same mark; accepting it takes the cell out and the rest of the row moves left.
    void cellsDeletedWithShiftLeftAreMarkedAsDeletedCells()
    {
        WriteWindow w;
        setUpColumnWindow(w, plainColumns(), false);
        WriteDoc *doc = w.document();
        const QByteArray before = documentXml(doc->toDocx());
        doc->setTrackChanges(true);
        w.view()->setCursor(inParagraph(*doc, "b1"));
        w.refreshNow();
        QVERIFY(w.act(QStringLiteral("table.deleteCells"))->isEnabled());
        w.statusBar()->clearMessage();
        w.act(QStringLiteral("table.deleteCells"))->trigger();
        QVERIFY2(w.statusBar()->currentMessage() != untrackedNoticeText(), "it was recorded");
        QCOMPARE(deletedCells(*doc), 1);
        const QByteArray saved = savedByWindow(w);
        QCOMPARE(count(documentXml(saved), "<w:cellDel "), 1);
        QCOMPARE(savedTables(documentXml(saved))[0].rows, savedTables(before)[0].rows);
        QVERIFY(doc->undo());
        QVERIFY2(documentXml(doc->toDocx()) == before && !doc->canUndo(), "one step");
        auto rejected = open(saved);
        QVERIFY(rejected);
        rejected->setReviewer(QStringLiteral("Ann"), QStringLiteral("A"));
        rejectAll(*rejected);
        QVERIFY2(documentXml(rejected->toDocx()) == before, documentXml(rejected->toDocx()).constData());
        auto accepted = open(saved);
        QVERIFY(accepted);
        acceptAll(*accepted);
        const QByteArray xml = documentXml(accepted->toDocx());
        QVERIFY2(!xml.contains("cellDel") && !xml.contains("b1"), xml.constData());
        const SavedTable table = savedTables(xml)[0];
        QCOMPARE(table.rows[0], (QStringList{"a1", "c1"}));
        QCOMPARE(table.rows[1], (QStringList{"a2", "b2", "c2"}));
        QVERIFY2(table.valid(), xml.constData());
    }

    void aColumnOrCellsDeletedWithTrackingOffRecordNothing()
    {
        for (const char *id : {"table.deleteColumns", "table.deleteCells"}) {
            WriteWindow w;
            setUpColumnWindow(w, plainColumns(), false);
            w.view()->setCursor(inParagraph(*w.document(), "b1"));
            w.refreshNow();
            w.act(QString::fromLatin1(id))->trigger();
            const QByteArray xml = documentXml(savedByWindow(w));
            QVERIFY2(!xml.contains("Change") && !xml.contains("cellDel") && !xml.contains("b1"), id);
            QCOMPARE(documentRevisionCount(*w.document()), 0);
        }
    }

    // Backspace, Delete, and Cut on selected cells do not take out columns or cells (they empty the cells, the words recorded as deleted words), so there is no column to record.
    void deleteAndCutOnSelectedColumnsEmptyTheCellsAndKeepTheColumns()
    {
        for (const bool cut : {false, true}) {
            WriteWindow w;
            setUpColumnWindow(w, plainColumns(), true);
            WriteDoc *doc = w.document();
            QTextCursor c = inParagraph(*doc, "b1");
            c.setPosition(inParagraph(*doc, "b2").block().position() + 1, QTextCursor::KeepAnchor);
            w.view()->setCursor(c);
            w.refreshNow();
            if (cut) w.act(QStringLiteral("edit.cut"))->trigger();
            else removeSelection(*doc, c);
            const QByteArray xml = documentXml(savedByWindow(w));
            QCOMPARE(savedTables(xml)[0].columns, 3);
            QCOMPARE(count(xml, "<w:cellDel "), 0);
            QCOMPARE(savedTables(xml)[0].rows.size(), 2);
        }
    }

    // Marks in only some rows of a file: settled cell by cell, as before.
    void aDeletedColumnMarkedInOnlySomeRowsOfAFileIsSettledCellByCell()
    {
        const QByteArray accepted = reopenedAfter(arrivedDeleted({true, false}), true, false);
        const QVector<SavedTable> tables = savedTables(accepted);
        QVERIFY2(tables.size() == 1, accepted.constData());
        QCOMPARE(tables[0].rows[0], (QStringList{"a1", "b1"}));
        QCOMPARE(tables[0].rows[1], (QStringList{"a2", "b2", "c2"}));
        QVERIFY2(!accepted.contains("cellDel"), accepted.constData());
        const QByteArray rejected = reopenedAfter(arrivedDeleted({true, false}), false, false);
        QCOMPARE(savedTables(rejected)[0].rows[0], (QStringList{"a1", "b1", "c1"}));
        QVERIFY2(!rejected.contains("cellDel"), rejected.constData());
    }

    // A file that marks the whole column: Accept takes it out as a column, whatever the rows hold.
    void aDeletedColumnOfAFileIsTakenOutWholeByAccept()
    {
        const QByteArray xml = reopenedAfter(arrivedDeleted({true, true, true}), true, false);
        const QVector<SavedTable> tables = savedTables(xml);
        QVERIFY2(tables.size() == 1 && tables[0].columns == 2 && tables[0].valid(), xml.constData());
        QCOMPARE(tables[0].rows[2], (QStringList{"a3", "b3"}));
        QVERIFY2(!xml.contains("cellDel") && !xml.contains("c1"), xml.constData());
    }

    // A cell of the column is in a content control that is locked: the column stays, with every one of its changes in the list, and the person is told.
    void aDeletedColumnWithALockedCellIsNotAcceptedAndKeepsItsChanges()
    {
        const QByteArray locked = para("<w:sdt><w:sdtPr><w:lock w:val=\"sdtContentLocked\"/></w:sdtPr><w:sdtContent>" + run("L") + "</w:sdtContent></w:sdt>");
        auto doc = open(makeDocx(arrivedDeleted({true, true}, {QByteArray(), locked})));
        QVERIFY(doc);
        const int changes = documentRevisionCount(*doc);
        QVERIFY(changes >= 2);
        acceptAll(*doc);
        QVERIFY2(!doc->tableNotice.isEmpty(), "the person is told");
        const QByteArray xml = documentXml(doc->toDocx());
        QCOMPARE(savedTables(xml)[0].columns, 3);
        QCOMPARE(count(xml, "<w:cellDel "), 2);
        QCOMPARE(documentRevisionCount(*doc), changes);
        QVERIFY(xml.contains("c1") && xml.contains(">L<"));
    }

    // A change inside a table inside the table does not stop the column from going as a column.
    void aDeletedColumnGoesWholeInATableThatHasAChangeInATableInsideIt()
    {
        const QByteArray nested = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/><w:tblPrChange" + rev(70) + "><w:tblPr/></w:tblPrChange></w:tblPr><w:tblGrid><w:gridCol w:w=\"1000\"/></w:tblGrid><w:tr><w:tc><w:tcPr><w:tcW w:w=\"1000\" w:type=\"dxa\"/></w:tcPr>" +
                                  para(run("n")) + "</w:tc></w:tr></w:tbl>" + para(run("m"));
        for (const bool middle : {true, false}) {
            const QByteArray body = middle ? arrivedDeleted({true, true, true}, {}, {QByteArray(), nested, QByteArray()}) : arrivedDeleted({true, true, true}, {}, {QByteArray(), QByteArray(), nested});
            const QByteArray xml = reopenedAfter(body, true, false);
            QVERIFY2(!xml.contains("cellDel") && !xml.contains("tblPrChange"), xml.constData());
            const QVector<SavedTable> tables = savedTables(xml);
            QVERIFY2(tables.size() == 1 && tables[0].columns == 2 && tables[0].valid(), xml.constData());
        }
        // (A table inside the cells that go is gone with them, its change with it.)
        const QByteArray inside = arrivedDeleted({true, true}, {QByteArray(), nested});
        const QByteArray xml = reopenedAfter(inside, true, false);
        QVERIFY2(!xml.contains("cellDel") && !xml.contains("tblPrChange") && !xml.contains(">n<"), xml.constData());
        QCOMPARE(savedTables(xml)[0].columns, 2);
    }

    // A table that arrives in a file with the most cells it can have is looked at in a few steps, and the columns go.
    void aDeletedColumnOfAVeryBigTableThatArrivesInAFileGoesInFewSteps()
    {
        const int rows = 100, columns = 256, marked = 10;
        QByteArray grid;
        for (int i = 0; i < columns; ++i) grid += "<w:gridCol w:w=\"100\"/>";
        QByteArray body = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid>" + grid + "</w:tblGrid>";
        for (int r = 0; r < rows; ++r) {
            body += "<w:tr>";
            for (int c = 0; c < columns; ++c)
                body += "<w:tc><w:tcPr><w:tcW w:w=\"100\" w:type=\"dxa\"/>" + (c >= columns - marked ? revTag("cellDel", 100 + r * marked + c - (columns - marked)) : QByteArray()) + "</w:tcPr><w:p/></w:tc>";
            body += "</w:tr>";
        }
        body += "</w:tbl>" + para(run("after"));
        const QByteArray xml = reopenedAfter(body, true, false);
        QVERIFY2(!xml.contains("cellDel"), "settled");
        const QVector<SavedTable> tables = savedTables(xml);
        QVERIFY(tables.size() == 1 && tables[0].columns == columns - marked && tables[0].valid());
        const qint64 steps = columnSettleStepsForTest();
        QVERIFY2(steps > 0 && steps <= kMostColumnSettleStepsPerCell * rows * columns + kColumnSettleStepsAtLeast, qPrintable(QString::number(steps)));
        // Every column marked in every row: no column can go (a row would be left with no cell), looked at in no more steps.
        QByteArray all = body;
        all.replace("<w:tcPr><w:tcW w:w=\"100\" w:type=\"dxa\"/></w:tcPr>", "<w:tcPr><w:tcW w:w=\"100\" w:type=\"dxa\"/>" + revTag("cellDel", 90000) + "</w:tcPr>");
        reopenedAfter(all, true, false);
        QVERIFY(columnSettleStepsForTest() <= kMostColumnSettleStepsPerCell * rows * columns + kColumnSettleStepsAtLeast);
    }

    // Ann takes the column out, Bob types in one of its cells: accepting only Ann's changes leaves the column, with Bob's words, and says why; everyone's changes accepted take it out.
    void aDeletedColumnThatHoldsAnotherPersonsChangesIsNotAcceptedWithOnlyTheFirstPersonsChanges()
    {
        const QByteArray bob = para("<w:ins" + rev(81, "Bob") + ">" + run("bob") + "</w:ins>");
        const QByteArray body = arrivedDeleted({true, true}, {QByteArray(), bob});
        {
            auto doc = open(makeDocx(body));
            QVERIFY(doc);
            QVector<Revision> hers;
            for (const Revision &r : revisionsIn(doc->story()))
                if (r.author == QLatin1String("Ann")) hers.push_back(r);
            QCOMPARE(hers.size(), 2);
            resolveRevisions(*doc, doc->story(), hers, true);
            QVERIFY2(!doc->tableNotice.isEmpty(), "the person is told");
            const QByteArray xml = documentXml(doc->toDocx());
            QCOMPARE(savedTables(xml)[0].columns, 3);
            QCOMPARE(count(xml, "<w:cellDel "), 2);
            QVERIFY(xml.contains("bob"));
            // (Everyone's changes, after that: the column goes with the words.)
            acceptAll(*doc);
            QCOMPARE(savedTables(documentXml(doc->toDocx()))[0].columns, 2);
            QVERIFY(!documentXml(doc->toDocx()).contains("bob"));
        }
        {
            // Rejecting only Ann's takes her marks off and leaves Bob's words where they are.
            auto doc = open(makeDocx(body));
            QVERIFY(doc);
            QVector<Revision> hers;
            for (const Revision &r : revisionsIn(doc->story()))
                if (r.author == QLatin1String("Ann")) hers.push_back(r);
            resolveRevisions(*doc, doc->story(), hers, false);
            const QByteArray xml = documentXml(doc->toDocx());
            QVERIFY2(!xml.contains("cellDel") && xml.contains("bob") && savedTables(xml)[0].columns == 3, xml.constData());
            QCOMPARE(documentRevisionCount(*doc), 1);
        }
    }

    // One Undo gives back what Accept All or Reject All of a deleted column did, marks and all.
    void undoingAcceptOrRejectOfADeletedColumnIsOneStep()
    {
        for (const bool accept : {false, true}) {
            WriteWindow w;
            setUpColumnWindow(w, plainColumns(), true);
            WriteDoc *doc = w.document();
            w.view()->setCursor(inParagraph(*doc, "b1"));
            w.refreshNow();
            w.act(QStringLiteral("table.deleteColumns"))->trigger();
            const QByteArray marked = documentXml(doc->toDocx());
            QVERIFY(marked.contains("cellDel"));
            QVERIFY(accept ? acceptAll(*doc) > 0 : rejectAll(*doc) > 0);
            QVERIFY(documentXml(doc->toDocx()) != marked);
            QVERIFY(doc->undo());
            QVERIFY2(documentXml(doc->toDocx()) == marked, accept ? "accept" : "reject");
            QVERIFY(doc->redo());
            QVERIFY(doc->undo());
            QVERIFY2(documentXml(doc->toDocx()) == marked, accept ? "accept, again" : "reject, again");
        }
    }

    // A column the same person put in with Track Changes on and then takes out before it is settled: its cells go for good, as rejecting their insertion would take them, and the person is not
    // asked to settle anything for it (nothing of the file is lost: the file never had it). A column someone else put in is not that person's to take: its cells stay, with both marks.
    void aColumnTheSamePersonPutInIsTakenOutForGoodWhenTheyDeleteIt()
    {
        WriteWindow w;
        setUpColumnWindow(w, plainColumns(), false);
        WriteDoc *doc = w.document();
        const QByteArray before = documentXml(doc->toDocx());
        doc->setTrackChanges(true);
        w.view()->setCursor(inParagraph(*doc, "b1"));
        w.refreshNow();
        w.act(QStringLiteral("table.insertRight"))->trigger();
        QCOMPARE(count(documentXml(doc->toDocx()), "<w:cellIns "), 2);
        // The new column is the third: the cell after "b1".
        QTextCursor c(doc->story());
        for (QTextBlock b = doc->story()->begin(); b.isValid(); b = b.next())
            if (b.text().isEmpty() && cellKeyOf(b) && b.previous().text() == QLatin1String("b1")) c.setPosition(b.position());
        QVERIFY(c.position() > 0);
        w.view()->setCursor(c);
        w.refreshNow();
        w.act(QStringLiteral("table.deleteColumns"))->trigger();
        const QByteArray xml = documentXml(doc->toDocx());
        QCOMPARE(count(xml, "<w:cellIns "), 0);
        QCOMPARE(count(xml, "<w:cellDel "), 0);
        QCOMPARE(savedTables(xml)[0].columns, 3);
        QCOMPARE(savedTables(xml)[0].rows, savedTables(before)[0].rows);
        QVERIFY2(savedTables(xml)[0].valid(), xml.constData());
        QVERIFY(doc->undo());   // (one step: the column is back, marked as put in)
        QCOMPARE(count(documentXml(doc->toDocx()), "<w:cellIns "), 2);
        // Someone else's column: the cells stay, marked as taken out too.
        auto other = open(makeDocx(arrivedColumns({true, true}, 2)));
        QVERIFY(other);
        other->setReviewer(QStringLiteral("Zed"), QStringLiteral("Z"));
        other->setTrackChanges(true);
        QTextCursor third = inParagraph(*other, "c1");
        deleteTableColumns(*other, third);
        const QByteArray both = documentXml(other->toDocx());
        QCOMPARE(count(both, "<w:cellIns "), 2);
        QCOMPARE(count(both, "<w:cellDel "), 2);
        QCOMPARE(savedTables(both)[0].columns, 3);
        QVERIFY(both.contains("c1") && both.contains("c2"));
        // Accepting everything takes the column out (the grid's record is accepted too).
        acceptAll(*other);
        const QByteArray done = documentXml(other->toDocx());
        QVERIFY2(!done.contains("Change") && !done.contains("cellIns") && !done.contains("cellDel"), done.constData());
        QCOMPARE(savedTables(done)[0].columns, 2);
        QVERIFY2(savedTables(done)[0].valid(), done.constData());
    }

    // A column of a table with an inserted row is recorded too (the row's cells are marked like the others).
    void aColumnDeletedInATableWithAnInsertedRowIsRecordedAndSettlesWithIt()
    {
        WriteWindow w;
        setUpColumnWindow(w, plainColumns(), false);
        WriteDoc *doc = w.document();
        const QByteArray before = documentXml(doc->toDocx());
        doc->setTrackChanges(true);
        w.view()->setCursor(inParagraph(*doc, "a1"));
        w.refreshNow();
        w.act(QStringLiteral("table.insertBelow"))->trigger();
        w.view()->setCursor(inParagraph(*doc, "b1"));
        w.refreshNow();
        w.act(QStringLiteral("table.deleteColumns"))->trigger();
        QVERIFY2(doc->tableNotice.isEmpty(), qPrintable(doc->tableNotice));
        const QByteArray marked = savedByWindow(w);
        QCOMPARE(count(documentXml(marked), "<w:cellDel "), 3);
        auto rejected = open(marked);
        QVERIFY(rejected);
        rejectAll(*rejected);
        QVERIFY2(documentXml(rejected->toDocx()) == before, documentXml(rejected->toDocx()).constData());
        auto accepted = open(marked);
        QVERIFY(accepted);
        acceptAll(*accepted);
        const SavedTable table = savedTables(documentXml(accepted->toDocx()))[0];
        QVERIFY2(table.columns == 2 && table.valid() && table.rows.size() == 3, documentXml(accepted->toDocx()).constData());
    }

    // In a document where the marks cannot be resolved (Track Changes locked on, or read only), a column or cells are taken out as with Track Changes off, and the status bar says so: nothing is
    // marked that the person could never settle.
    void aColumnOrCellsAreTakenOutAsWithTrackingOffWhereTheMarksCannotBeResolved()
    {
        for (const char *kind : {"trackedChanges", "readOnly"}) {
            for (const bool cells : {false, true}) {
                auto doc = open(makeDocx(plainColumns()));
                QVERIFY(doc);
                doc->setProtection(office::wml::makeDocumentProtection(QString::fromLatin1(kind), QString()));
                doc->setTrackChanges(true);
                const QByteArray before = documentXml(doc->toDocx());
                QTextCursor c = inParagraph(*doc, "b1");
                QSignalSpy said(doc.get(), &WriteDoc::untrackedChange);
                if (cells) deleteTableCellsShiftLeft(*doc, c);
                else deleteTableColumns(*doc, c);
                const QByteArray xml = documentXml(doc->toDocx());
                QVERIFY2(xml != before && !xml.contains("cellDel") && !xml.contains("b1"), kind);
                QCOMPARE(said.count(), 1);
                QVERIFY(doc->undo() && documentXml(doc->toDocx()) == before);
            }
        }
    }

    // The most rows a deleted column or deleted cells mark: a taller table is refused whole, with a notice, and nothing is changed.
    void aColumnOrCellsAreNotDeletedAtTheLimitOfTrackedRows()
    {
        QVector<QVector<ColCell>> rows;
        for (int i = 0; i < 5001; ++i) rows.push_back({{1000, {}, "x"}, {1000, {}, "y"}});
        const QByteArray body = columnTable({1000, 1000}, rows);
        for (const bool cells : {false, true}) {
            WriteWindow w;
            setUpColumnWindow(w, body, false);
            WriteDoc *doc = w.document();
            const QByteArray before = documentXml(doc->toDocx());
            doc->setTrackChanges(true);
            QTextCursor c(doc->story());
            c.setPosition(doc->story()->begin().position() + 1);
            if (cells) {
                c.setPosition(doc->story()->lastBlock().previous().previous().position() + 1, QTextCursor::KeepAnchor);   // (down the first column)
                QVERIFY(!deleteTableCellsShiftLeft(*doc, c));
            } else {
                deleteTableColumns(*doc, c);
            }
            QVERIFY(!doc->tableNotice.isEmpty());
            QVERIFY2(documentXml(doc->toDocx()) == before && !doc->canUndo(), "nothing is changed");
        }
        // (The same table with Track Changes off takes the column.)
        WriteWindow w;
        setUpColumnWindow(w, body, false);
        QTextCursor c(w.document()->story());
        c.setPosition(w.document()->story()->begin().position() + 1);
        deleteTableColumns(*w.document(), c);
        QCOMPARE(savedTables(documentXml(w.document()->toDocx()))[0].columns, 1);
    }

    // ---------------------------------------------------------------- Review fixes for the deleted column

    // Settles the changes of `who` (nobody: all of them) of a document, as one call.
    static void settleBy(WriteDoc &doc, const char *who, bool accept, bool onlyCells = false)
    {
        if (!who && !onlyCells) {
            accept ? acceptAll(doc) : rejectAll(doc);
            return;
        }
        QVector<Revision> picked;
        for (const Revision &r : revisionsIn(doc.story()))
            if ((!who || r.author == QLatin1String(who)) && (!onlyCells || r.kind == Revision::CellDeleted)) picked.push_back(r);
        resolveRevisions(doc, doc.story(), picked, accept);
    }
    // The place of the empty cell that follows the cell with the words `after` (the column put in beside it).
    static QTextCursor newCellAfter(WriteDoc &doc, const char *after)
    {
        QTextCursor c(doc.story());
        for (QTextBlock b = doc.story()->begin(); b.isValid(); b = b.next())
            if (b.text().isEmpty() && cellKeyOf(b) && b.previous().text() == QLatin1String(after)) c.setPosition(b.position());
        return c;
    }

    // Ann puts a row in, Bob (or Ann) takes out the FIRST column: the row's mark sits at its first cell, which goes with the column. Rows must match the grid after Accept All and after Accept of the column.
    void aFirstColumnDeletedInATableWithAnInsertedRowSettlesWithRowsMatchingTheGrid()
    {
        for (const bool all : {true, false}) {
            WriteWindow w;
            setUpColumnWindow(w, plainColumns(), false);
            WriteDoc *doc = w.document();
            doc->setTrackChanges(true);
            w.view()->setCursor(inParagraph(*doc, "a1"));
            w.refreshNow();
            w.act(QStringLiteral("table.insertBelow"))->trigger();
            w.view()->setCursor(inParagraph(*doc, "a1"));
            w.refreshNow();
            w.act(QStringLiteral("table.deleteColumns"))->trigger();
            QVERIFY2(doc->tableNotice.isEmpty(), qPrintable(doc->tableNotice));
            const QByteArray marked = savedByWindow(w);
            QCOMPARE(count(documentXml(marked), "<w:cellDel "), 3);
            auto again = open(marked);
            QVERIFY(again);
            again->setReviewer(QStringLiteral("Ann"), QStringLiteral("A"));
            settleBy(*again, nullptr, true, !all);
            const QByteArray xml = documentXml(again->toDocx());
            const QVector<SavedTable> tables = savedTables(xml);
            QVERIFY2(tables.size() == 1 && tables[0].columns == 2 && tables[0].valid() && tables[0].rows.size() == 3, xml.constData());
            QVERIFY2(!xml.contains("cellDel") && !xml.contains("a1") && !xml.contains("a2"), xml.constData());
            QVERIFY2(!all == (documentRevisionCount(*again) > 0), "the row's own mark waits when only the column is accepted");
        }
    }

    // A column that carries a cell put in by Bob and a cell taken out by Ann in each row.
    static QByteArray arrivedBothMarks()
    {
        QByteArray out = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"2000\"/><w:gridCol w:w=\"2000\"/><w:gridCol w:w=\"2000\"/><w:tblGridChange" + rev(50, "Bob") +
                         "><w:tblGrid><w:gridCol w:w=\"2000\"/><w:gridCol w:w=\"2000\"/></w:tblGrid></w:tblGridChange></w:tblGrid>";
        for (int r = 0; r < 2; ++r) {
            const QByteArray n = QByteArray::number(r + 1);
            out += "<w:tr><w:tc><w:tcPr><w:tcW w:w=\"2000\" w:type=\"dxa\"/></w:tcPr>" + para(run(("a" + n).constData())) + "</w:tc><w:tc><w:tcPr><w:tcW w:w=\"2000\" w:type=\"dxa\"/></w:tcPr>" +
                   para(run(("b" + n).constData())) + "</w:tc><w:tc><w:tcPr><w:tcW w:w=\"2000\" w:type=\"dxa\"/>" + revTag("cellIns", 60 + r, "Bob") + revTag("cellDel", 70 + r, "Ann") + "</w:tcPr>" +
                   para(run(("c" + n).constData())) + "</w:tc></w:tr>";
        }
        return out + "</w:tbl>" + para(run("after"));
    }

    void aColumnPutInByOnePersonAndTakenOutByAnotherSettlesWholeInEveryOrder()
    {
        const QByteArray plainTwo = reopenedAfter(arrivedColumns({true, true}, 2), false, false);   // (the table without the column: what rejecting the insertion gives)
        // All at once.
        {
            const QByteArray rejected = reopenedAfter(arrivedBothMarks(), false, false);
            QVERIFY2(rejected == plainTwo, qPrintable(QString::fromUtf8(rejected) + "\n\n" + QString::fromUtf8(plainTwo)));
            const QByteArray accepted = reopenedAfter(arrivedBothMarks(), true, false);
            const QVector<SavedTable> tables = savedTables(accepted);
            QVERIFY2(tables.size() == 1 && tables[0].columns == 2 && tables[0].valid() && !accepted.contains("Change") && !accepted.contains("cellIns") && !accepted.contains("cellDel"), accepted.constData());
        }
        // Each mark alone, in each order: Bob's first or Ann's first, each accepted or rejected. The column stays only when his insertion is accepted and her deletion rejected.
        for (const bool bobFirst : {true, false})
            for (const bool bobAccepts : {true, false})
                for (const bool annAccepts : {true, false}) {
                    auto doc = open(makeDocx(arrivedBothMarks()));
                    QVERIFY(doc);
                    doc->setReviewer(QStringLiteral("Ann"), QStringLiteral("A"));
                    const QString name = QStringLiteral("%1 %2 %3").arg(bobFirst).arg(bobAccepts).arg(annAccepts);
                    if (bobFirst) settleBy(*doc, "Bob", bobAccepts);
                    else settleBy(*doc, "Ann", annAccepts);
                    QByteArray xml = documentXml(doc->toDocx());
                    QVERIFY2(savedTables(xml).size() == 1 && savedTables(xml)[0].valid(), qPrintable(name + "\n" + QString::fromUtf8(xml)));
                    if (bobFirst) settleBy(*doc, "Ann", annAccepts);
                    else settleBy(*doc, "Bob", bobAccepts);
                    xml = documentXml(doc->toDocx());
                    const QVector<SavedTable> tables = savedTables(xml);
                    QVERIFY2(tables.size() == 1 && tables[0].valid(), qPrintable(name + "\n" + QString::fromUtf8(xml)));
                    const bool stays = bobAccepts && !annAccepts;
                    QVERIFY2(tables[0].columns == (stays ? 3 : 2), qPrintable(name + "\n" + QString::fromUtf8(xml)));
                    QVERIFY2(!xml.contains("cellIns") && !xml.contains("cellDel") && !xml.contains("Change"), qPrintable(name + "\n" + QString::fromUtf8(xml)));
                    QVERIFY2(stays || !xml.contains("c1"), qPrintable(name));
                }
    }

    // The same person puts a column in and takes it out: the file holds nothing of it (no cell mark, no record of the grid, no record of a cell's old width).
    void aColumnPutInAndTakenOutByTheSamePersonLeavesNoRecordOfIt()
    {
        struct Case {
            QByteArray body;
            const char *where;
        };
        for (const Case &k : {Case{plainColumns(), "b1"}, Case{acrossColumns(), "b2"}, Case{downColumns(), "a1"}}) {
            WriteWindow w;
            setUpColumnWindow(w, k.body, false);
            WriteDoc *doc = w.document();
            const QByteArray before = documentXml(doc->toDocx());
            doc->setTrackChanges(true);
            w.view()->setCursor(inParagraph(*doc, k.where));
            w.refreshNow();
            w.act(QStringLiteral("table.insertRight"))->trigger();
            const QByteArray put = documentXml(doc->toDocx());
            QVERIFY(put.contains("tblGridChange"));
            w.view()->setCursor(newCellAfter(*doc, k.where));
            w.refreshNow();
            w.act(QStringLiteral("table.deleteColumns"))->trigger();
            const QByteArray xml = documentXml(doc->toDocx());
            QVERIFY2(!xml.contains("Change") && !xml.contains("cellIns") && !xml.contains("cellDel"), xml.constData());
            QCOMPARE(documentRevisionCount(*doc), 0);
            QVERIFY2(xml == before, xml.constData());
            QVERIFY(doc->undo());   // (one step: the column is back with its records)
            QVERIFY2(documentXml(doc->toDocx()) == put, "one Undo gives back the insertion as it was");
        }
    }

    // Only some of the columns a person put in are taken out: what is left of the insertion is still recorded right (Reject gives the file back, Accept keeps a valid table).
    void whenOnlySomeOfTheColumnsAPersonPutInAreTakenOutTheRestStaysRecorded()
    {
        for (const bool deleteFirst : {true, false}) {
            WriteWindow w;
            setUpColumnWindow(w, plainColumns(), false);
            WriteDoc *doc = w.document();
            const QByteArray before = documentXml(doc->toDocx());
            doc->setTrackChanges(true);
            w.view()->setCursor(inParagraph(*doc, "b1"));
            w.refreshNow();
            QTextCursor c = w.view()->cursor();
            insertTableColumns(*doc, c, true, 2);   // (two columns after b: the third and the fourth)
            QCOMPARE(count(documentXml(doc->toDocx()), "<w:cellIns "), 4);
            QTextCursor one = newCellAfter(*doc, "b1");   // (the first of the two)
            if (!deleteFirst) {
                one = QTextCursor(doc->story());
                for (QTextBlock b = doc->story()->begin(); b.isValid(); b = b.next())
                    if (b.text().isEmpty() && cellKeyOf(b) && b.previous().text() == QLatin1String("b1")) one.setPosition(b.next().position());
                QVERIFY(one.position() > 0);
            }
            const int widthRecords = count(documentXml(doc->toDocx()), "<w:tcPrChange");
            w.view()->setCursor(one);
            w.refreshNow();
            w.act(QStringLiteral("table.deleteColumns"))->trigger();
            const QByteArray xml = documentXml(doc->toDocx());
            QCOMPARE(count(xml, "<w:tcPrChange"), widthRecords - 2);   // (the records of the cells that remain stay, as do the table's and the grid's)
            QCOMPARE(count(xml, "<w:tblPrChange"), 1);
            QCOMPARE(count(xml, "<w:cellIns "), 2);
            QCOMPARE(count(xml, "<w:cellDel "), 0);
            QCOMPARE(gridColumnsInRecord(xml), 3);
            QCOMPARE(savedTables(xml)[0].columns, 4);
            QVERIFY2(savedTables(xml)[0].valid(), xml.constData());
            const QByteArray saved = savedByWindow(w);
            auto rejected = open(saved);
            QVERIFY(rejected);
            rejectAll(*rejected);
            QVERIFY2(documentXml(rejected->toDocx()) == before, documentXml(rejected->toDocx()).constData());
            auto accepted = open(saved);
            QVERIFY(accepted);
            acceptAll(*accepted);
            const QByteArray done = documentXml(accepted->toDocx());
            QVERIFY2(!done.contains("Change") && savedTables(done)[0].columns == 4 && savedTables(done)[0].valid(), done.constData());
        }
    }

    // Delete Cells, Shift Left on the cells of a column the same person put in: they go for good, and the grid and the rows still agree (no extra grid column, no gaps).
    void shiftingLeftTheCellsOfAColumnThePersonPutInLeavesTheGridAndRowsAgreeing()
    {
        WriteWindow w;
        setUpColumnWindow(w, plainColumns(), false);
        WriteDoc *doc = w.document();
        const QByteArray before = documentXml(doc->toDocx());
        doc->setTrackChanges(true);
        w.view()->setCursor(inParagraph(*doc, "b1"));
        w.refreshNow();
        w.act(QStringLiteral("table.insertRight"))->trigger();
        QTextCursor c = newCellAfter(*doc, "b1");
        QTextCursor lower = newCellAfter(*doc, "b2");
        c.setPosition(lower.position(), QTextCursor::KeepAnchor);
        w.view()->setCursor(c);
        w.refreshNow();
        w.act(QStringLiteral("table.deleteCells"))->trigger();
        const QByteArray xml = documentXml(doc->toDocx());
        const QVector<SavedTable> tables = savedTables(xml);
        QVERIFY2(tables.size() == 1 && tables[0].columns == 3 && tables[0].valid() && tables[0].rows == savedTables(before)[0].rows, xml.constData());
        QVERIFY2(!xml.contains("Change") && !xml.contains("cellIns") && !xml.contains("cellDel"), xml.constData());
        QVERIFY2(xml == before, xml.constData());
        QCOMPARE(documentRevisionCount(*doc), 0);
    }

    // ---- Tables that arrive in a file, and what Accept All does with them (review fixes)

    static QByteArray plainBytesOf(const QByteArray &body)
    {
        auto doc = open(makeDocx(body));
        return doc ? documentXml(doc->toDocx()) : QByteArray();
    }
    // Three rows of three cells; the cells of the column `col` (0 to 2) are marked as taken out by Ann, and row `rowGone` (0 to 2, -1 for none) is marked as a deleted row.
    static QByteArray crossing(int col, int rowGone)
    {
        QByteArray out = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"2000\"/><w:gridCol w:w=\"2000\"/><w:gridCol w:w=\"2000\"/></w:tblGrid>";
        for (int r = 0; r < 3; ++r) {
            out += r == rowGone ? "<w:tr><w:trPr><w:del" + rev(90 + r) + "/></w:trPr>" : QByteArray("<w:tr>");
            for (int c = 0; c < 3; ++c) {
                const QByteArray name = QByteArray(1, char('a' + c)) + QByteArray::number(r + 1);
                out += "<w:tc><w:tcPr><w:tcW w:w=\"2000\" w:type=\"dxa\"/>" + (c == col ? revTag("cellDel", 60 + r) : QByteArray()) + "</w:tcPr>" + para(run(name.constData())) + "</w:tc>";
            }
            out += "</w:tr>";
        }
        return out + "</w:tbl>" + para(run("after"));
    }
    static QByteArray plainThreeByThree()
    {
        QByteArray out = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"2000\"/><w:gridCol w:w=\"2000\"/><w:gridCol w:w=\"2000\"/></w:tblGrid>";
        for (int r = 0; r < 3; ++r) {
            out += "<w:tr>";
            for (int c = 0; c < 3; ++c) out += "<w:tc><w:tcPr><w:tcW w:w=\"2000\" w:type=\"dxa\"/></w:tcPr>" + para(run((QByteArray(1, char('a' + c)) + QByteArray::number(r + 1)).constData())) + "</w:tc>";
            out += "</w:tr>";
        }
        return out + "</w:tbl>" + para(run("after"));
    }

    // A table that arrives with a deleted column wider than the steps allow for its cells (each row's one marked cell is joined across twenty columns): the column is not taken out whole, the person
    // is told, and the cells are taken out one by one with nothing else lost.
    void aDeletedColumnOfATableThatArrivesTooBigForTheStepLimitIsTakenOutOneByOne()
    {
        const int rows = 100, wide = 20;
        QByteArray grid;
        for (int i = 0; i <= wide; ++i) grid += "<w:gridCol w:w=\"100\"/>";
        QByteArray body = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid>" + grid + "</w:tblGrid>";
        for (int r = 0; r < rows; ++r)
            body += "<w:tr><w:tc><w:tcPr><w:tcW w:w=\"" + QByteArray::number(100 * wide) + "\" w:type=\"dxa\"/><w:gridSpan w:val=\"" + QByteArray::number(wide) + "\"/>" + revTag("cellDel", 100 + r) +
                    "</w:tcPr>" + para(run("gone")) + "</w:tc><w:tc><w:tcPr><w:tcW w:w=\"100\" w:type=\"dxa\"/></w:tcPr>" + para(run("keep")) + "</w:tc></w:tr>";
        body += "</w:tbl>" + para(run("after"));
        QString notice;
        const QByteArray xml = reopenedAfter(body, true, false, &notice);
        QVERIFY2(!notice.isEmpty(), "the person is told that the cells were taken out one by one");
        QVERIFY2(columnSettleStepsForTest() > kMostColumnSettleStepsPerCell * (2 * rows) + kColumnSettleStepsAtLeast, "the table really is past the limit");
        QCOMPARE(count(xml, ">keep<"), rows);
        QVERIFY2(!xml.contains("gone") && !xml.contains("cellDel") && xml.contains(">after<"), xml.constData());
        QCOMPARE(int(savedTables(xml).size()), 1);
        // (The same table with fewer rows is looked at whole and goes as a column, with no notice.)
        QByteArray small = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid>" + grid + "</w:tblGrid>";
        for (int r = 0; r < 5; ++r)
            small += "<w:tr><w:tc><w:tcPr><w:tcW w:w=\"" + QByteArray::number(100 * wide) + "\" w:type=\"dxa\"/><w:gridSpan w:val=\"" + QByteArray::number(wide) + "\"/>" + revTag("cellDel", 300 + r) +
                     "</w:tcPr>" + para(run("gone")) + "</w:tc><w:tc><w:tcPr><w:tcW w:w=\"100\" w:type=\"dxa\"/></w:tcPr>" + para(run("keep")) + "</w:tc></w:tr>";
        small += "</w:tbl>" + para(run("after"));
        QString none;
        const QByteArray done = reopenedAfter(small, true, false, &none);
        QVERIFY2(none.isEmpty(), qPrintable(none));
        QCOMPARE(savedTables(done)[0].columns, 1);
        QVERIFY2(savedTables(done)[0].valid(), done.constData());
    }

    // A deleted column and a deleted row that cross: Accept All takes out both (what is left is the cells in neither), Reject All gives the table back.
    void aDeletedColumnAndADeletedRowThatCrossAreBothTakenOutByAcceptAll()
    {
        for (const int col : {0, 1, 2})
            for (const int row : {0, 1, 2}) {
                const QByteArray body = crossing(col, row);
                const QByteArray accepted = reopenedAfter(body, true, false);
                const QVector<SavedTable> tables = savedTables(accepted);
                QVERIFY2(tables.size() == 1 && tables[0].columns == 2 && tables[0].rows.size() == 2 && tables[0].valid(), accepted.constData());
                QStringList left;
                for (const QStringList &r : tables[0].rows) left += r;
                QStringList want;
                for (int r = 0; r < 3; ++r)
                    for (int c = 0; c < 3; ++c)
                        if (r != row && c != col) want += QString::fromLatin1(QByteArray(1, char('a' + c)) + QByteArray::number(r + 1));
                QCOMPARE(left, want);
                QVERIFY2(!accepted.contains("cellDel") && !accepted.contains("<w:del"), accepted.constData());
                const QByteArray rejected = reopenedAfter(body, false, false);
                QVERIFY2(rejected == plainBytesOf(plainThreeByThree()), rejected.constData());
            }
    }

    // Every column of a table taken out, one command each, and the lot accepted: the table is gone and the rest of the document is as it was; Reject All gives the table back byte for byte.
    void aTableWithEveryColumnMarkedDeletedIsGoneOnceAcceptedAndBackOnceRejected()
    {
        WriteWindow w;
        setUpColumnWindow(w, plainColumns(), false);
        WriteDoc *doc = w.document();
        const QByteArray before = documentXml(doc->toDocx());
        doc->setTrackChanges(true);
        for (const char *name : {"a1", "b1", "c1"}) {
            w.view()->setCursor(inParagraph(*doc, name));
            w.refreshNow();
            w.act(QStringLiteral("table.deleteColumns"))->trigger();
            QVERIFY2(doc->tableNotice.isEmpty(), qPrintable(doc->tableNotice));
        }
        const QByteArray saved = savedByWindow(w);
        QCOMPARE(count(documentXml(saved), "<w:cellDel "), 6);
        auto accepted = open(saved);
        QVERIFY(accepted);
        acceptAll(*accepted);
        const QByteArray gone = documentXml(accepted->toDocx());
        QVERIFY2(!gone.contains("<w:tbl>") && !gone.contains("cellDel") && gone.contains(">after<") && !gone.contains(">a1<") && !gone.contains(">c2<"), gone.constData());
        QVERIFY2(open(accepted->toDocx()), "what is left is a document that opens");
        QCOMPARE(documentRevisionCount(*accepted), 0);
        auto rejected = open(saved);
        QVERIFY(rejected);
        rejectAll(*rejected);
        QVERIFY2(documentXml(rejected->toDocx()) == before, documentXml(rejected->toDocx()).constData());
    }

    // A column deleted in a table inside a cell of another table: marked, and Accept All takes it out of the inner table only.
    void aDeletedColumnInATableInsideACellIsMarkedAndAcceptedInThatTableOnly()
    {
        auto inner = [](bool withMiddle) {
            QByteArray out = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"1000\"/>" + QByteArray(withMiddle ? "<w:gridCol w:w=\"1000\"/>" : "") + "<w:gridCol w:w=\"1000\"/></w:tblGrid>";
            for (int r = 1; r <= 2; ++r) {
                const QByteArray n = QByteArray::number(r);
                out += "<w:tr><w:tc><w:tcPr><w:tcW w:w=\"1000\" w:type=\"dxa\"/></w:tcPr>" + para(run(("p" + n).constData())) + "</w:tc>";
                if (withMiddle) out += "<w:tc><w:tcPr><w:tcW w:w=\"1000\" w:type=\"dxa\"/></w:tcPr>" + para(run(("q" + n).constData())) + "</w:tc>";
                out += "<w:tc><w:tcPr><w:tcW w:w=\"1000\" w:type=\"dxa\"/></w:tcPr>" + para(run(("r" + n).constData())) + "</w:tc></w:tr>";
            }
            return out + "</w:tbl>" + para(QByteArray());
        };
        auto outer = [&](bool withMiddle) {
            return QByteArray("<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"4000\"/><w:gridCol w:w=\"2000\"/></w:tblGrid><w:tr><w:tc><w:tcPr><w:tcW w:w=\"4000\" w:type=\"dxa\"/></w:tcPr>") +
                   inner(withMiddle) + "</w:tc><w:tc><w:tcPr><w:tcW w:w=\"2000\" w:type=\"dxa\"/></w:tcPr>" + para(run("side")) + "</w:tc></w:tr></w:tbl>" + para(run("after"));
        };
        WriteWindow w;
        setUpColumnWindow(w, outer(true), false);
        WriteDoc *doc = w.document();
        const QByteArray before = documentXml(doc->toDocx());
        doc->setTrackChanges(true);
        w.view()->setCursor(inParagraph(*doc, "q1"));
        w.refreshNow();
        w.act(QStringLiteral("table.deleteColumns"))->trigger();
        QVERIFY2(doc->tableNotice.isEmpty(), qPrintable(doc->tableNotice));
        const QByteArray saved = savedByWindow(w);
        QCOMPARE(count(documentXml(saved), "<w:cellDel "), 2);
        QVERIFY(documentXml(saved).contains(">q1<") && documentXml(saved).contains(">q2<"));
        auto accepted = open(saved);
        QVERIFY(accepted);
        acceptAll(*accepted);
        QVERIFY2(documentXml(accepted->toDocx()) == plainBytesOf(outer(false)), documentXml(accepted->toDocx()).constData());
        auto rejected = open(saved);
        QVERIFY(rejected);
        rejectAll(*rejected);
        QVERIFY2(documentXml(rejected->toDocx()) == before, documentXml(rejected->toDocx()).constData());
        // (the same, arriving in a file)
        QByteArray arrived = outer(true);
        arrived.replace("<w:tc><w:tcPr><w:tcW w:w=\"1000\" w:type=\"dxa\"/></w:tcPr>" + para(run("q1")), "<w:tc><w:tcPr><w:tcW w:w=\"1000\" w:type=\"dxa\"/>" + revTag("cellDel", 61) + "</w:tcPr>" + para(run("q1")));
        arrived.replace("<w:tc><w:tcPr><w:tcW w:w=\"1000\" w:type=\"dxa\"/></w:tcPr>" + para(run("q2")), "<w:tc><w:tcPr><w:tcW w:w=\"1000\" w:type=\"dxa\"/>" + revTag("cellDel", 62) + "</w:tcPr>" + para(run("q2")));
        QVERIFY2(reopenedAfter(arrived, true, false) == plainBytesOf(outer(false)), "arriving in a file");
    }

    // A table whose rows have different numbers of cells (a row that leaves a gap after its cells): a deleted column is marked where there are cells, and Accept All keeps every row's own cells and the
    // gaps, one column narrower.
    void aDeletedColumnOfATableWhoseRowsHaveDifferentNumbersOfCellsIsMarkedAndAccepted()
    {
        auto cell = [](const char *text) { return "<w:tc><w:tcPr><w:tcW w:w=\"2000\" w:type=\"dxa\"/></w:tcPr>" + para(run(text)) + "</w:tc>"; };
        const QByteArray head = "<w:tbl><w:tblPr><w:tblW w:w=\"0\" w:type=\"auto\"/></w:tblPr><w:tblGrid><w:gridCol w:w=\"2000\"/><w:gridCol w:w=\"2000\"/><w:gridCol w:w=\"2000\"/></w:tblGrid>";
        const QByteArray body = head + "<w:tr>" + cell("a1") + cell("b1") + cell("c1") + "</w:tr><w:tr><w:trPr><w:gridAfter w:val=\"1\"/></w:trPr>" + cell("a2") + cell("b2") +
                                "</w:tr><w:tr><w:trPr><w:gridAfter w:val=\"2\"/></w:trPr>" + cell("a3") + "</w:tr></w:tbl>" + para(run("after"));
        WriteWindow w;
        setUpColumnWindow(w, body, false);
        WriteDoc *doc = w.document();
        const QByteArray before = documentXml(doc->toDocx());
        QCOMPARE(savedTables(before)[0].columns, 3);
        QVERIFY2(savedTables(before)[0].valid(), before.constData());
        doc->setTrackChanges(true);
        w.view()->setCursor(inParagraph(*doc, "b1"));
        w.refreshNow();
        w.act(QStringLiteral("table.deleteColumns"))->trigger();
        QVERIFY2(doc->tableNotice.isEmpty(), qPrintable(doc->tableNotice));
        const QByteArray saved = savedByWindow(w);
        QCOMPARE(count(documentXml(saved), "<w:cellDel "), 2);
        auto accepted = open(saved);
        QVERIFY(accepted);
        acceptAll(*accepted);
        const QByteArray xml = documentXml(accepted->toDocx());
        const QVector<SavedTable> tables = savedTables(xml);
        QVERIFY2(tables.size() == 1 && tables[0].columns == 2 && tables[0].valid(), xml.constData());
        QCOMPARE(tables[0].rows, (QVector<QStringList>{{"a1", "c1"}, {"a2"}, {"a3"}}));
        auto rejected = open(saved);
        QVERIFY(rejected);
        rejectAll(*rejected);
        QVERIFY2(documentXml(rejected->toDocx()) == before, documentXml(rejected->toDocx()).constData());
    }

    // Undo of the deletion, then Redo: the marks are back, byte for byte, and settle as before.
    void redoingTheDeleteOfAColumnPutsTheMarksBack()
    {
        WriteWindow w;
        setUpColumnWindow(w, plainColumns(), false);
        WriteDoc *doc = w.document();
        const QByteArray before = documentXml(doc->toDocx());
        doc->setTrackChanges(true);
        w.view()->setCursor(inParagraph(*doc, "b1"));
        w.refreshNow();
        w.act(QStringLiteral("table.deleteColumns"))->trigger();
        const QByteArray marked = documentXml(doc->toDocx());
        QCOMPARE(count(marked, "<w:cellDel "), 2);
        QVERIFY(doc->undo());
        QVERIFY2(documentXml(doc->toDocx()) == before, "undone");
        QVERIFY(doc->redo());
        QVERIFY2(documentXml(doc->toDocx()) == marked, documentXml(doc->toDocx()).constData());
        QCOMPARE(deletedCells(*doc), 2);
        QVERIFY(doc->undo());
        QVERIFY(doc->redo());
        QVERIFY2(documentXml(doc->toDocx()) == marked, "and again");
        acceptAll(*doc);
        const QByteArray xml = documentXml(doc->toDocx());
        QVERIFY2(savedTables(xml)[0].columns == 2 && savedTables(xml)[0].valid() && !xml.contains("cellDel"), xml.constData());
    }

    // Ann takes the column out, Bob changed the width of one of its cells and typed in it: accepting the table's changes (not his words) must not take his words along just because his width record is
    // among the changes accepted. The column stays, with his words, and the person is told.
    void aWidthRecordOfAnotherPersonDoesNotMakeTheirWordsPartOfTheDeletedColumn()
    {
        const QByteArray bob = para("<w:ins" + rev(81, "Bob") + ">" + run("bob") + "</w:ins>");
        QByteArray body = arrivedDeleted({true, true}, {QByteArray(), bob});
        body.replace(revTag("cellDel", 61, "Ann") + "</w:tcPr>", revTag("cellDel", 61, "Ann") + "<w:tcPrChange" + rev(95, "Bob") + "><w:tcPr><w:tcW w:w=\"1500\" w:type=\"dxa\"/></w:tcPr></w:tcPrChange></w:tcPr>");
        QVERIFY(body.contains("w:author=\"Bob\" w:date=\"2020-01-01T00:00:00Z\"><w:tcPr><w:tcW w:w=\"1500\""));
        auto doc = open(makeDocx(body));
        QVERIFY(doc);
        QVector<Revision> tableOnes;
        for (const Revision &r : revisionsIn(doc->story()))
            if (r.inTable()) tableOnes.push_back(r);
        QVERIFY(tableOnes.size() >= 3);
        resolveRevisions(*doc, doc->story(), tableOnes, true);
        QVERIFY2(!doc->tableNotice.isEmpty(), "the person is told");
        const QByteArray xml = documentXml(doc->toDocx());
        QCOMPARE(savedTables(xml)[0].columns, 3);
        QVERIFY2(xml.contains(">bob<"), xml.constData());
    }

    // ---------------------------------------------------------------- a person's move of whole paragraphs
    // Whole paragraphs cut and pasted elsewhere in the same document, with Track Changes on, are one move (the two halves share one name), not a deletion and an insertion. Accept keeps the new
    // place, Reject puts the words back where they were, Undo and Redo take the move away and bring it back, and a saved .docx keeps the pair and its name.
    void wholeParagraphsCutAndPastedAreRecordedAsAMove()
    {
        MoveWindow m;
        const QStringList before = bodyTexts(*m.doc);
        m.cutAndPasteBefore(1, 3, 4);   // P1 and P2 go before P4
        QCOMPARE(m.count(Revision::MovedFrom), 2);
        QCOMPARE(m.count(Revision::MovedTo), 2);
        QCOMPARE(m.count(Revision::Deletion), 0);
        QCOMPARE(m.count(Revision::Insertion), 0);
        // The two halves share one name, with one range on each side for the two paragraphs.
        const QByteArray saved = savedByWindow(m.w);
        QCOMPARE(packageProblem(saved), QString());
        const QByteArray xml = documentXml(saved);
        QCOMPARE(xml.count("<w:moveFromRangeStart"), 1);
        QCOMPARE(xml.count("<w:moveToRangeStart"), 1);
        QCOMPARE(xml.count("<w:moveFromRangeEnd"), 1);
        QCOMPARE(xml.count("<w:moveToRangeEnd"), 1);
        static const QRegularExpression fromNames(QStringLiteral("<w:moveFromRangeStart[^>]*w:name=\"([^\"]+)\"")), toNames(QStringLiteral("<w:moveToRangeStart[^>]*w:name=\"([^\"]+)\""));
        QStringList from, to;
        for (auto it = fromNames.globalMatch(QString::fromUtf8(xml)); it.hasNext();) from << it.next().captured(1);
        for (auto it = toNames.globalMatch(QString::fromUtf8(xml)); it.hasNext();) to << it.next().captured(1);
        QCOMPARE(from.size(), 1);
        QCOMPARE(from, to);
        // The saved file opened again still has the pairs, and they settle there.
        auto again = open(saved);
        QVERIFY(again);
        QVERIFY(!revisionsIn(again->story()).isEmpty());
        QCOMPARE(int(revisionCount(again->story())), int(revisionCount(m.doc->story())));
        const QVector<Revision> reopenedRevisions = revisionsIn(again->story());
        QVERIFY(std::any_of(reopenedRevisions.cbegin(), reopenedRevisions.cend(), [](const Revision &r) { return r.kind == Revision::MovedFrom; }));
        auto kept = open(saved);
        acceptAll(*kept);
        QCOMPARE(bodyTexts(*kept), QStringList({QStringLiteral("P0 words"), QStringLiteral("P3 words"), QStringLiteral("P1 words"), QStringLiteral("P2 words"), QStringLiteral("P4 words")}));
        auto back = open(saved);
        rejectAll(*back);
        QCOMPARE(bodyTexts(*back), before);
        // Accept and Reject in the window.
        acceptAll(*m.doc);
        QCOMPARE(bodyTexts(*m.doc), QStringList({QStringLiteral("P0 words"), QStringLiteral("P3 words"), QStringLiteral("P1 words"), QStringLiteral("P2 words"), QStringLiteral("P4 words")}));
        QCOMPARE(revisionCount(m.doc->story()), 0);
    }

    void aMoveCutAndPastedIsRejectedBackToWhereItWas()
    {
        MoveWindow m;
        const QStringList before = bodyTexts(*m.doc);
        m.cutAndPasteBefore(3, 4, 1);   // P3 goes up before P1
        QCOMPARE(m.count(Revision::MovedFrom), 1);
        QCOMPARE(m.count(Revision::MovedTo), 1);
        rejectAll(*m.doc);
        QCOMPARE(bodyTexts(*m.doc), before);
        QCOMPARE(revisionCount(m.doc->story()), 0);
    }

    void undoAndRedoTakeAMoveAwayAndBringItBack()
    {
        MoveWindow m;
        m.select(1, 2);
        QTRY_VERIFY(m.w.act("edit.cut")->isEnabled());
        m.w.act("edit.cut")->trigger();
        const QVector<Revision::Kind> cutOnly = m.kinds();
        m.caretAtStartOf(3);
        QTRY_VERIFY(m.w.act("edit.paste")->isEnabled());
        m.w.act("edit.paste")->trigger();
        const QVector<Revision::Kind> moved = m.kinds();
        QCOMPARE(m.count(Revision::MovedFrom), 1);
        QCOMPARE(m.count(Revision::MovedTo), 1);
        QVERIFY(m.doc->undo());   // (the paste, with both halves of the move: back to the plain deletion)
        QCOMPARE(m.kinds(), cutOnly);
        QCOMPARE(m.count(Revision::MovedFrom), 0);
        QCOMPARE(m.count(Revision::Deletion), 1);
        QVERIFY(m.doc->redo());
        QCOMPARE(m.kinds(), moved);
        acceptAll(*m.doc);
        QCOMPARE(bodyTexts(*m.doc), QStringList({QStringLiteral("P0 words"), QStringLiteral("P2 words"), QStringLiteral("P1 words"), QStringLiteral("P3 words"), QStringLiteral("P4 words")}));
    }

    // Dragging whole paragraphs to another place in the same document is the same move, made by the same code; dragging a copy (Control held) is only an insertion. (The drag is made through the call the
    // page's drop makes, which the drag tests of the text use too: a real drag holds the program in the system's drag loop.)
    void draggingWholeParagraphsIsRecordedAsAMove()
    {
        MoveWindow m;
        const QStringList before = bodyTexts(*m.doc);
        m.select(1, 3);
        QTextCursor c = m.w.view()->cursor();
        QVERIFY(moveSelectedText(*m.doc, c, m.start(4), false));
        QCOMPARE(m.count(Revision::MovedFrom), 2);
        QCOMPARE(m.count(Revision::MovedTo), 2);
        QCOMPARE(m.count(Revision::Deletion), 0);
        QCOMPARE(m.count(Revision::Insertion), 0);
        const QByteArray xml = documentXml(savedByWindow(m.w));
        QCOMPARE(xml.count("<w:moveFromRangeStart"), 1);
        QCOMPARE(xml.count("<w:moveToRangeStart"), 1);
        const QVector<Revision::Kind> moved = m.kinds();
        QVERIFY(m.doc->undo());   // (one step)
        QCOMPARE(revisionCount(m.doc->story()), 0);
        QCOMPARE(bodyTexts(*m.doc), before);
        QVERIFY(m.doc->redo());
        QCOMPARE(m.kinds(), moved);
        auto rejected = open(savedByWindow(m.w));
        rejectAll(*rejected);
        QCOMPARE(bodyTexts(*rejected), before);
        acceptAll(*m.doc);
        QCOMPARE(bodyTexts(*m.doc), QStringList({QStringLiteral("P0 words"), QStringLiteral("P3 words"), QStringLiteral("P1 words"), QStringLiteral("P2 words"), QStringLiteral("P4 words")}));
    }

    void draggingACopyOfWholeParagraphsIsNotAMove()
    {
        MoveWindow m;
        m.select(1, 3);
        QTextCursor c = m.w.view()->cursor();
        QVERIFY(moveSelectedText(*m.doc, c, m.start(4), true));
        QCOMPARE(m.count(Revision::MovedFrom) + m.count(Revision::MovedTo), 0);
        QCOMPARE(m.count(Revision::Insertion), 2);
        QCOMPARE(m.count(Revision::Deletion), 0);
    }

    // What is not a move of whole paragraphs stays a deletion and an insertion.
    void partOfAParagraphCutAndPastedIsNotAMove()
    {
        MoveWindow m;
        QTextCursor c(m.doc->story());
        c.setPosition(m.start(1));
        c.setPosition(m.start(1) + 2, QTextCursor::KeepAnchor);   // "P1"
        m.w.view()->setCursor(c);
        QTRY_VERIFY(m.w.act("edit.cut")->isEnabled());
        m.w.act("edit.cut")->trigger();
        m.caretAtStartOf(3);
        m.w.act("edit.paste")->trigger();
        QCOMPARE(m.count(Revision::MovedFrom) + m.count(Revision::MovedTo), 0);
        QVERIFY(m.count(Revision::Deletion) > 0);
        QVERIFY(m.count(Revision::Insertion) > 0);
        // (A paragraph's words without its mark are not whole paragraphs either.)
        MoveWindow words;
        QTextCursor d(words.doc->story());
        d.setPosition(words.start(1));
        d.setPosition(words.start(2) - 1, QTextCursor::KeepAnchor);
        words.w.view()->setCursor(d);
        QTRY_VERIFY(words.w.act("edit.cut")->isEnabled());
        words.w.act("edit.cut")->trigger();
        words.caretAtStartOf(3);
        words.w.act("edit.paste")->trigger();
        QCOMPARE(words.count(Revision::MovedFrom) + words.count(Revision::MovedTo), 0);
        QVERIFY(words.count(Revision::Insertion) > 0);
    }

    void paragraphsPastedIntoAnotherDocumentAreAnInsertionNotAMove()
    {
        MoveWindow from, into;
        from.select(1, 3);
        QTRY_VERIFY(from.w.act("edit.cut")->isEnabled());
        from.w.act("edit.cut")->trigger();
        into.caretAtStartOf(2);
        QTRY_VERIFY(into.w.act("edit.paste")->isEnabled());
        into.w.act("edit.paste")->trigger();
        QCOMPARE(into.count(Revision::MovedTo) + into.count(Revision::MovedFrom), 0);
        QVERIFY(into.count(Revision::Insertion) > 0);
        QCOMPARE(from.count(Revision::MovedFrom) + from.count(Revision::MovedTo), 0);
        QVERIFY(from.count(Revision::Deletion) > 0);
        // (And pasted back into the document it was cut from, it is a move after all: the other window did not take the cut away.)
        from.caretAtStartOf(4);
        from.w.act("edit.paste")->trigger();
        QCOMPARE(from.count(Revision::MovedFrom), 2);
    }

    void aCutThatIsNoLongerOnTheClipboardIsNotAMove()
    {
        {   // Something else copied between the cut and the paste.
            MoveWindow m;
            m.select(1, 2);
            QTRY_VERIFY(m.w.act("edit.cut")->isEnabled());
            m.w.act("edit.cut")->trigger();
            m.select(3, 4);
            m.w.act("edit.copy")->trigger();
            m.caretAtStartOf(4);
            m.w.act("edit.paste")->trigger();
            QCOMPARE(m.count(Revision::MovedFrom) + m.count(Revision::MovedTo), 0);
            QCOMPARE(m.count(Revision::Deletion), 1);
            QVERIFY(m.count(Revision::Insertion) > 0);
        }
        {   // Another program put its own words on the clipboard.
            MoveWindow m;
            m.select(1, 2);
            QTRY_VERIFY(m.w.act("edit.cut")->isEnabled());
            m.w.act("edit.cut")->trigger();
            QApplication::clipboard()->setText(QStringLiteral("P1 words\n"));
            m.caretAtStartOf(4);
            m.w.act("edit.paste")->trigger();
            QCOMPARE(m.count(Revision::MovedFrom) + m.count(Revision::MovedTo), 0);
            QVERIFY(m.count(Revision::Insertion) > 0);
        }
        {   // A second cut: only that one is a move.
            MoveWindow m;
            m.select(1, 2);
            QTRY_VERIFY(m.w.act("edit.cut")->isEnabled());
            m.w.act("edit.cut")->trigger();
            m.select(2, 3);
            m.w.act("edit.cut")->trigger();
            m.caretAtStartOf(4);
            m.w.act("edit.paste")->trigger();
            QCOMPARE(m.count(Revision::MovedFrom), 1);
            QCOMPARE(m.count(Revision::MovedTo), 1);
            QCOMPARE(m.count(Revision::Deletion), 1);
            // Pasted a second time, the same words are a copy: an insertion.
            m.caretAtStartOf(5);
            m.w.act("edit.paste")->trigger();
            QCOMPARE(m.count(Revision::MovedTo), 1);
            QVERIFY(m.count(Revision::Insertion) > 0);
        }
    }

    // A move of more than 2,000 paragraphs is a deletion and an insertion, whole (not refused, not half done); the most is still a move.
    void aMoveOfTooManyParagraphsIsADeletionAndAnInsertion()
    {
        const int n = 2001;   // (the design's figure, one past: written out, so that a change of the limit shows here)
        MoveWindow m(n + 2);
        m.cutAndPasteBefore(1, 1 + n, n + 1);
        QCOMPARE(m.count(Revision::MovedFrom) + m.count(Revision::MovedTo), 0);
        QVERIFY(m.count(Revision::Deletion) > 0);
        QVERIFY(m.count(Revision::Insertion) > 0);
        QCOMPARE(int(bodyTexts(*m.doc).size()), 2 * n + 2);
        rejectAll(*m.doc);
        QCOMPARE(int(bodyTexts(*m.doc).size()), n + 2);
    }

    void theMostParagraphsAreStillOneMove()
    {
        const int n = 2000;
        MoveWindow m(n + 2);
        m.cutAndPasteBefore(1, 1 + n, n + 1);
        QCOMPARE(m.count(Revision::MovedFrom), n);
        QCOMPARE(m.count(Revision::MovedTo), n);
        QCOMPARE(m.count(Revision::Deletion) + m.count(Revision::Insertion), 0);
    }

    // Whole paragraphs cut in a footer are not the body's: the footer's places are no places of the body, even where the body holds a deletion of the reviewer's at the same offsets.
    void aCutInAFooterIsNeverTheSourceOfABodyMove()
    {
        // (The footer's first paragraph is as long as the body's deleted one, with its two marks and its end, so that the same offsets are whole paragraphs of the body.)
        StoryParts parts;
        parts.body = MoveWindow::bodyOf(5);
        parts.footer = para(run("F0 words..")) + para(run("F1 words"));
        MoveWindow m(makeDocxWithStories(parts));
        // The reviewer has deleted the body's first paragraph.
        m.select(0, 1);
        QTextCursor gone = m.w.view()->cursor();
        removeSelection(*m.doc, gone);
        QCOMPARE(m.count(Revision::Deletion), 1);
        // The first footer paragraph is cut, and pasted into the body.
        m.w.view()->paginateAll();
        QVERIFY(m.w.view()->enterHeaderFooter(0, true));
        QTextCursor f = m.w.view()->cursor();
        QVERIFY(f.document() != m.doc->story());
        f.setPosition(0);
        f.setPosition(f.document()->findBlockByNumber(1).position(), QTextCursor::KeepAnchor);
        QCOMPARE(f.selectionEnd(), m.start(1));
        m.w.view()->setCursor(f);
        QTRY_VERIFY(m.w.act("edit.cut")->isEnabled());
        m.w.act("edit.cut")->trigger();
        QVERIFY(m.w.act("hf.close")->isEnabled());
        m.w.act("hf.close")->trigger();
        m.caretAtStartOf(3);
        QTRY_VERIFY(m.w.act("edit.paste")->isEnabled());
        m.w.act("edit.paste")->trigger();
        QCOMPARE(m.count(Revision::MovedFrom) + m.count(Revision::MovedTo), 0);
        QCOMPARE(m.count(Revision::Deletion), 1);
        QVERIFY(m.count(Revision::Insertion) > 0);
    }

    // The same view shown another document after the cut: the cut's places are those of the first document, even where the second holds a deletion of the reviewer's at the same offsets.
    void paragraphsPastedIntoAnotherDocumentOfTheSameViewAreAnInsertionNotAMove()
    {
        MoveWindow m;
        auto other = open(makeDocx(MoveWindow::bodyOf(5)));
        QVERIFY(other);
        other->setReviewer(QStringLiteral("Zed"), QString());
        other->setTrackChanges(true);
        {   // (the reviewer has deleted the second paragraph there)
            QTextCursor c(other->story());
            c.setPosition(other->story()->findBlockByNumber(1).position());
            c.setPosition(other->story()->findBlockByNumber(2).position(), QTextCursor::KeepAnchor);
            removeSelection(*other, c);
        }
        m.select(1, 2);
        m.w.view()->cut();
        QCOMPARE(m.count(Revision::Deletion), 1);
        m.w.view()->setDocument(other.get());
        QTextCursor at(other->story());
        at.setPosition(other->story()->findBlockByNumber(4).position());
        m.w.view()->setCursor(at);
        m.w.view()->paste();
        int moved = 0, inserted = 0;
        for (const Revision &r : revisionsIn(other->story())) {
            moved += r.kind == Revision::MovedFrom || r.kind == Revision::MovedTo;
            inserted += r.kind == Revision::Insertion;
        }
        m.w.view()->setDocument(m.doc);   // (the window's own again, before it goes)
        QCOMPARE(moved, 0);
        QVERIFY(inserted > 0);
    }

    // The paragraphs of one cut are one move: one name, one range on each side (its start in the first paragraph and its end in the last), one entry in the list of changes, and one Accept or Reject for
    // all of them.
    void threeParagraphsCutAndPastedAreOneMoveWithOneName()
    {
        auto entries = [](WriteDoc &doc) {
            QVector<Revision> out;
            for (const StoryRevision &r : documentRevisions(doc))
                if (!r.revision.partner && (r.revision.kind == Revision::MovedFrom || r.revision.kind == Revision::MovedTo)) out << r.revision;
            return out;
        };
        MoveWindow m(7);
        const QStringList before = bodyTexts(*m.doc);
        m.cutAndPasteBefore(1, 4, 6);   // P1, P2, and P3 go before P6
        QCOMPARE(m.count(Revision::MovedFrom), 3);
        QCOMPARE(m.count(Revision::MovedTo), 3);
        QCOMPARE(m.count(Revision::Deletion) + m.count(Revision::Insertion), 0);
        QCOMPARE(int(entries(*m.doc).size()), 1);
        const QByteArray saved = savedByWindow(m.w);
        const QByteArray xml = documentXml(saved);
        for (const char *tag : {"<w:moveFromRangeStart", "<w:moveToRangeStart", "<w:moveFromRangeEnd", "<w:moveToRangeEnd"}) QCOMPARE(xml.count(tag), 1);
        static const QRegularExpression named(QStringLiteral("w:name=\"([^\"]+)\""));
        QStringList names;
        for (auto it = named.globalMatch(QString::fromUtf8(xml)); it.hasNext();) names << it.next().captured(1);
        QCOMPARE(int(names.size()), 2);
        QCOMPARE(names.at(0), names.at(1));
        // The start of each range is in the first paragraph of its half, and the end in the last.
        for (const char *side : {"moveFrom", "moveTo"}) {
            const QByteArray start = QByteArray("<w:") + side + "RangeStart", end = QByteArray("<w:") + side + "RangeEnd";
            const bool from = QByteArray(side) == "moveFrom";
            const qsizetype s0 = xml.indexOf(start), e0 = xml.indexOf(end);
            QVERIFY(s0 >= 0 && e0 > s0);
            const QByteArray inside = xml.mid(s0, e0 - s0);
            for (const char *words : {"P1 words", "P2 words", "P3 words"}) QVERIFY2(inside.contains(words), qPrintable(QString::fromLatin1(side)));
            QVERIFY(from || !inside.contains("P4"));
        }
        // The saved file opened again has the one name and the one entry.
        auto again = open(saved);
        QVERIFY(again);
        QCOMPARE(int(entries(*again).size()), 1);
        // One Accept settles the three paragraphs of both halves, and so does one Reject.
        auto accepted = open(saved);
        QCOMPARE(resolveRevisions(*accepted, accepted->story(), entries(*accepted), true) > 0, true);
        QCOMPARE(revisionCount(accepted->story()), 0);
        QCOMPARE(bodyTexts(*accepted), QStringList({QStringLiteral("P0 words"), QStringLiteral("P4 words"), QStringLiteral("P5 words"), QStringLiteral("P1 words"), QStringLiteral("P2 words"), QStringLiteral("P3 words"), QStringLiteral("P6 words")}));
        auto rejected = open(saved);
        QCOMPARE(resolveRevisions(*rejected, rejected->story(), entries(*rejected), false) > 0, true);
        QCOMPARE(revisionCount(rejected->story()), 0);
        QCOMPARE(bodyTexts(*rejected), before);
        // The same in the window, from the entry it lists: Accept, then Undo and Redo.
        const QVector<Revision::Kind> moved = m.kinds();
        QCOMPARE(resolveRevisions(*m.doc, m.doc->story(), entries(*m.doc), true) > 0, true);
        QCOMPARE(revisionCount(m.doc->story()), 0);
        QVERIFY(m.doc->undo());
        QCOMPARE(m.kinds(), moved);
        QVERIFY(m.doc->undo());   // (the paste: back to the plain cut)
        QCOMPARE(m.count(Revision::MovedFrom), 0);
        QCOMPARE(m.count(Revision::Deletion), 3);
        QVERIFY(m.doc->redo());
        QCOMPARE(m.kinds(), moved);
        QCOMPARE(resolveRevisions(*m.doc, m.doc->story(), entries(*m.doc), false) > 0, true);
        QCOMPARE(bodyTexts(*m.doc), before);
    }

    // The move is of the words that were cut: paragraphs that were cut, rejected, reworded, and deleted again are not what the clipboard holds.
    void aCutWhoseWordsChangedBeforeThePasteIsNotAMove()
    {
        MoveWindow m;
        const QStringList before = bodyTexts(*m.doc);
        m.select(1, 2);
        QTRY_VERIFY(m.w.act("edit.cut")->isEnabled());
        m.w.act("edit.cut")->trigger();
        rejectAll(*m.doc);
        QCOMPARE(bodyTexts(*m.doc), before);
        {   // (new words of the same length, put in without tracking: the places of the cut stay where they were)
            m.doc->setTrackChanges(false);
            QTextCursor c(m.doc->story());
            c.setPosition(m.start(1) + 3);
            c.setPosition(m.start(1) + 8, QTextCursor::KeepAnchor);
            c.insertText(QStringLiteral("other"));
            m.doc->setTrackChanges(true);
        }
        QCOMPARE(bodyTexts(*m.doc).at(1), QStringLiteral("P1 other"));
        m.select(1, 2);
        QTextCursor again = m.w.view()->cursor();
        removeSelection(*m.doc, again);
        QCOMPARE(m.count(Revision::Deletion), 1);
        m.caretAtStartOf(4);
        QTRY_VERIFY(m.w.act("edit.paste")->isEnabled());
        m.w.act("edit.paste")->trigger();
        QCOMPARE(m.count(Revision::MovedFrom) + m.count(Revision::MovedTo), 0);
        QCOMPARE(m.count(Revision::Deletion), 1);
        QVERIFY(m.count(Revision::Insertion) > 0);
    }

    // A cut is one move: pasted at a place that makes it a copy, the same copy pasted again is not a move either.
    void aCutIsPastedAsAMoveOnlyOnce()
    {
        MoveWindow m;
        m.select(1, 2);
        QTRY_VERIFY(m.w.act("edit.cut")->isEnabled());
        m.w.act("edit.cut")->trigger();
        QTextCursor mid(m.doc->story());   // (in the middle of a paragraph: a copy)
        mid.setPosition(m.start(3) + 2);
        m.w.view()->setCursor(mid);
        m.w.act("edit.paste")->trigger();
        QCOMPARE(m.count(Revision::MovedFrom) + m.count(Revision::MovedTo), 0);
        m.caretAtStartOf(5);
        m.w.act("edit.paste")->trigger();
        QCOMPARE(m.count(Revision::MovedFrom) + m.count(Revision::MovedTo), 0);
    }

    // The last paragraph's mark cannot be deleted, so a cut that ends the document takes the mark before it: it is still one move, and Reject puts the paragraphs back as the last ones.
    void paragraphsCutFromTheEndOfTheDocumentAreOneMove()
    {
        auto entries = [](WriteDoc &doc) {
            int n = 0;
            for (const StoryRevision &r : documentRevisions(doc))
                if (!r.revision.partner && (r.revision.kind == Revision::MovedFrom || r.revision.kind == Revision::MovedTo)) ++n;
            return n;
        };
        const QStringList moved = {QStringLiteral("P0 words"), QStringLiteral("P3 words"), QStringLiteral("P4 words"), QStringLiteral("P1 words"), QStringLiteral("P2 words")};
        MoveWindow m;
        const QStringList before = bodyTexts(*m.doc);
        m.cutToEndAndPasteBefore(3, 1);   // P3 and P4 (the last) go before P1
        QCOMPARE(m.count(Revision::Deletion) + m.count(Revision::Insertion), 0);
        {   // (Its marks are listed as those of any move of two paragraphs.)
            MoveWindow same(6);
            same.cutAndPasteBefore(3, 5, 1);
            QCOMPARE(m.count(Revision::MarkDeleted), same.count(Revision::MarkDeleted));
            QCOMPARE(m.count(Revision::MarkInserted), same.count(Revision::MarkInserted));
        }
        QCOMPARE(m.count(Revision::MovedFrom), 2);
        QCOMPARE(m.count(Revision::MovedTo), 2);
        QCOMPARE(entries(*m.doc), 1);
        const QVector<Revision::Kind> done = m.kinds();
        // Saved and opened again: the same pair, one name, and each way of settling it.
        const QByteArray saved = savedByWindow(m.w);
        QCOMPARE(packageProblem(saved), QString());
        const QByteArray xml = documentXml(saved);
        for (const char *tag : {"<w:moveFromRangeStart", "<w:moveToRangeStart", "<w:moveFromRangeEnd", "<w:moveToRangeEnd"}) QCOMPARE(xml.count(tag), 1);
        auto again = open(saved);
        QVERIFY(again);
        QCOMPARE(entries(*again), 1);
        auto kept = open(saved);
        acceptAll(*kept);
        QCOMPARE(bodyTexts(*kept), moved);
        QCOMPARE(revisionCount(kept->story()), 0);
        auto back = open(saved);
        rejectAll(*back);
        QCOMPARE(bodyTexts(*back), before);
        QCOMPARE(revisionCount(back->story()), 0);
        // In the window: Undo and Redo take the paste away (back to the plain cut) and bring it back.
        QVERIFY(m.doc->undo());
        QCOMPARE(m.count(Revision::MovedFrom) + m.count(Revision::MovedTo), 0);
        QVERIFY(m.doc->redo());
        QCOMPARE(m.kinds(), done);
        rejectAll(*m.doc);
        QCOMPARE(bodyTexts(*m.doc), before);
        QCOMPARE(m.doc->story()->lastBlock().text().remove(QChar::ObjectReplacementCharacter), QStringLiteral("P4 words"));
        QCOMPARE(revisionCount(m.doc->story()), 0);
    }

    void aCutFromTheEndOfTheDocumentThatIsAcceptedKeepsTheNewPlace()
    {
        MoveWindow m;
        m.cutToEndAndPasteBefore(3, 1);
        acceptAll(*m.doc);
        QCOMPARE(bodyTexts(*m.doc), QStringList({QStringLiteral("P0 words"), QStringLiteral("P3 words"), QStringLiteral("P4 words"), QStringLiteral("P1 words"), QStringLiteral("P2 words")}));
        QCOMPARE(revisionCount(m.doc->story()), 0);
    }

    // The same, dragged.
    void draggingParagraphsFromTheEndOfTheDocumentIsOneMove()
    {
        MoveWindow m;
        const QStringList before = bodyTexts(*m.doc);
        m.selectToEnd(3);
        QTextCursor c = m.w.view()->cursor();
        QVERIFY(moveSelectedText(*m.doc, c, m.start(1), false));
        QCOMPARE(m.count(Revision::MovedFrom), 2);
        QCOMPARE(m.count(Revision::MovedTo), 2);
        QCOMPARE(m.count(Revision::Deletion) + m.count(Revision::Insertion), 0);
        rejectAll(*m.doc);
        QCOMPARE(bodyTexts(*m.doc), before);
    }

    // The paragraphs that were last keep their own look where they are put (the last one's mark is the document's, and the copy makes a new one for it).
    void paragraphsCutFromTheEndOfTheDocumentKeepTheirLook()
    {
        auto looks = [](const MoveWindow &w) {
            QList<int> out;
            for (QTextBlock b = w.doc->story()->begin(); b.isValid(); b = b.next()) out << int(b.blockFormat().alignment());
            return out;
        };
        QByteArray body = MoveWindow::bodyOf(3);
        body += para(run("P3 words"), "<w:jc w:val=\"center\"/>") + para(run("P4 words"), "<w:jc w:val=\"right\"/>");
        MoveWindow m(makeDocx(body));
        m.cutToEndAndPasteBefore(3, 1);
        QCOMPARE(m.count(Revision::MovedTo), 2);
        acceptAll(*m.doc);
        // (The same paragraphs cut and pasted when they are not the last have the same looks.)
        QByteArray more = body + para(run("P5 words"));
        MoveWindow same(makeDocx(more));
        same.cutAndPasteBefore(3, 5, 1);
        acceptAll(*same.doc);
        QList<int> want = looks(same);
        want.removeLast();
        QCOMPARE(looks(m), want);
        QCOMPARE(m.doc->story()->findBlockByNumber(1).blockFormat().alignment(), Qt::AlignHCenter);   // (the first one too: pasted at the start of a paragraph, it does not take that paragraph's look)
        QCOMPARE(m.doc->story()->findBlockByNumber(2).blockFormat().alignment(), Qt::AlignRight);
    }

    // Pasted in the middle of a paragraph, the same cut is a copy, not a move.
    void aCutFromTheEndOfTheDocumentPastedInTheMiddleOfAParagraphIsNotAMove()
    {
        MoveWindow m;
        m.selectToEnd(3);
        QTRY_VERIFY(m.w.act("edit.cut")->isEnabled());
        m.w.act("edit.cut")->trigger();
        QTextCursor mid(m.doc->story());
        mid.setPosition(m.start(1) + 2);
        m.w.view()->setCursor(mid);
        m.w.act("edit.paste")->trigger();
        QCOMPARE(m.count(Revision::MovedFrom) + m.count(Revision::MovedTo), 0);
        QVERIFY(m.count(Revision::Insertion) > 0);
    }

    // A cut that was pasted and the paste undone: the same cut pasted again is a move.
    void aCutPastedAgainAfterTheFirstPasteWasUndoneIsAMove()
    {
        MoveWindow m;
        const QStringList before = bodyTexts(*m.doc);
        m.select(1, 2);
        QTRY_VERIFY(m.w.act("edit.cut")->isEnabled());
        m.w.act("edit.cut")->trigger();
        m.caretAtStartOf(3);
        m.w.act("edit.paste")->trigger();
        QCOMPARE(m.count(Revision::MovedFrom), 1);
        QVERIFY(m.doc->undo());
        QCOMPARE(m.count(Revision::MovedFrom) + m.count(Revision::MovedTo), 0);
        m.caretAtStartOf(4);
        m.w.act("edit.paste")->trigger();
        QCOMPARE(m.count(Revision::MovedFrom), 1);
        QCOMPARE(m.count(Revision::MovedTo), 1);
        QCOMPARE(m.count(Revision::Insertion) + m.count(Revision::Deletion), 0);
        rejectAll(*m.doc);
        QCOMPARE(bodyTexts(*m.doc), before);
    }

    // A first paste that made a copy and was undone leaves the cut as it was: the next paste at a paragraph start is its move.
    void aCutPastedInTheMiddleAndUndoneIsAMoveWhenPastedAtAParagraphStart()
    {
        MoveWindow m;
        m.select(1, 2);
        QTRY_VERIFY(m.w.act("edit.cut")->isEnabled());
        m.w.act("edit.cut")->trigger();
        QTextCursor mid(m.doc->story());
        mid.setPosition(m.start(3) + 2);
        m.w.view()->setCursor(mid);
        m.w.act("edit.paste")->trigger();
        QVERIFY(m.doc->undo());
        m.caretAtStartOf(4);
        m.w.act("edit.paste")->trigger();
        QCOMPARE(m.count(Revision::MovedFrom), 1);
        QCOMPARE(m.count(Revision::MovedTo), 1);
    }

    // A first paste that stands (a copy, or a paste undone and done again) keeps the cut a move of one paste only.
    void aCutWhoseFirstPasteStandsIsNotPastedAsAMoveAgain()
    {
        {   // The first paste was a copy, left standing.
            MoveWindow m;
            m.select(1, 2);
            QTRY_VERIFY(m.w.act("edit.cut")->isEnabled());
            m.w.act("edit.cut")->trigger();
            QTextCursor mid(m.doc->story());
            mid.setPosition(m.start(3) + 2);
            m.w.view()->setCursor(mid);
            m.w.act("edit.paste")->trigger();
            m.caretAtStartOf(5);
            m.w.act("edit.paste")->trigger();
            QCOMPARE(m.count(Revision::MovedFrom) + m.count(Revision::MovedTo), 0);
        }
        {   // The first paste was undone and done again.
            MoveWindow n;
            n.select(1, 2);
            QTRY_VERIFY(n.w.act("edit.cut")->isEnabled());
            n.w.act("edit.cut")->trigger();
            QTextCursor mid(n.doc->story());
            mid.setPosition(n.start(3) + 2);
            n.w.view()->setCursor(mid);
            n.w.act("edit.paste")->trigger();
            QVERIFY(n.doc->undo());
            QVERIFY(n.doc->redo());
            n.caretAtStartOf(5);
            n.w.act("edit.paste")->trigger();
            QCOMPARE(n.count(Revision::MovedFrom) + n.count(Revision::MovedTo), 0);
        }
    }

    // ---------------------------------------------------------------- a section's move (Move Section Up and Down) as a tracked move
    void theSectionMoveCommandsAreTrackedCommands()
    {
        QCOMPARE(int(trackPolicyOf(QStringLiteral("view.moveSectionUp"))), int(TrackPolicy::Tracked));
        QCOMPARE(int(trackPolicyOf(QStringLiteral("view.moveSectionDown"))), int(TrackPolicy::Tracked));
    }

    void movingASectionUpIsOneTrackedMove()
    {
        auto entries = [](WriteDoc &doc) {
            int n = 0;
            for (const StoryRevision &r : documentRevisions(doc))
                if (!r.revision.partner && (r.revision.kind == Revision::MovedFrom || r.revision.kind == Revision::MovedTo)) ++n;
            return n;
        };
        SectionWindow s;
        const QStringList before = bodyTexts(*s.m.doc);
        s.command("H1", true);
        QCOMPARE(s.m.count(Revision::MovedFrom), 2);
        QCOMPARE(s.m.count(Revision::MovedTo), 2);
        QCOMPARE(s.m.count(Revision::Deletion) + s.m.count(Revision::Insertion), 0);
        QCOMPARE(entries(*s.m.doc), 1);
        QCOMPARE(s.signals, 0);
        QVERIFY2(s.m.w.statusBar()->currentMessage() != untrackedNoticeText(), "recorded: no notice");
        const QByteArray saved = savedByWindow(s.m.w);
        QCOMPARE(packageProblem(saved), QString());
        auto again = open(saved);
        QVERIFY(again);
        QCOMPARE(entries(*again), 1);
        auto kept = open(saved);
        acceptAll(*kept);
        QCOMPARE(bodyTexts(*kept), QStringList({QStringLiteral("H1"), QStringLiteral("B1.0"), QStringLiteral("H0"), QStringLiteral("B0"), QStringLiteral("H2"), QStringLiteral("B2")}));
        // (The section's own look goes with it: the heading is still centered.)
        QCOMPARE(kept->story()->findBlockByNumber(0).blockFormat().alignment(), Qt::AlignHCenter);
        auto back = open(saved);
        rejectAll(*back);
        QCOMPARE(bodyTexts(*back), before);
        QCOMPARE(back->story()->findBlockByNumber(2).blockFormat().alignment(), Qt::AlignHCenter);
        // One Undo takes the whole move back, and Redo does it again.
        const QVector<Revision::Kind> done = s.m.kinds();
        QVERIFY(s.m.doc->undo());
        QCOMPARE(revisionCount(s.m.doc->story()), 0);
        QCOMPARE(bodyTexts(*s.m.doc), before);
        QVERIFY(s.m.doc->redo());
        QCOMPARE(s.m.kinds(), done);
    }

    void movingASectionDownIsOneTrackedMove()
    {
        SectionWindow s;
        const QStringList before = bodyTexts(*s.m.doc);
        s.command("H0", false);   // H0 goes below H1's section
        QCOMPARE(s.m.count(Revision::MovedFrom), 2);
        QCOMPARE(s.m.count(Revision::MovedTo), 2);
        QCOMPARE(s.m.count(Revision::Deletion) + s.m.count(Revision::Insertion), 0);
        QCOMPARE(s.signals, 0);
        auto kept = open(savedByWindow(s.m.w));
        acceptAll(*kept);
        QCOMPARE(bodyTexts(*kept), QStringList({QStringLiteral("H1"), QStringLiteral("B1.0"), QStringLiteral("H0"), QStringLiteral("B0"), QStringLiteral("H2"), QStringLiteral("B2")}));
        rejectAll(*s.m.doc);
        QCOMPARE(bodyTexts(*s.m.doc), before);
    }

    // The last section, moved up, takes the mark before it with it (the last mark of the document can't go): still one move, and Reject puts it back last.
    void movingTheLastSectionUpIsOneTrackedMove()
    {
        SectionWindow s;
        const QStringList before = bodyTexts(*s.m.doc);
        s.command("H2", true);
        QCOMPARE(s.m.count(Revision::MovedFrom), 2);
        QCOMPARE(s.m.count(Revision::MovedTo), 2);
        QCOMPARE(s.m.count(Revision::Deletion) + s.m.count(Revision::Insertion), 0);
        QCOMPARE(s.signals, 0);
        auto kept = open(savedByWindow(s.m.w));
        acceptAll(*kept);
        QCOMPARE(bodyTexts(*kept), QStringList({QStringLiteral("H0"), QStringLiteral("B0"), QStringLiteral("H2"), QStringLiteral("B2"), QStringLiteral("H1"), QStringLiteral("B1.0")}));
        auto back = open(savedByWindow(s.m.w));
        rejectAll(*back);
        QCOMPARE(bodyTexts(*back), before);
    }

    // A section moved down past the last one: the last one goes up over it (the same text comes of it, and the end of the document is not touched).
    void movingASectionDownPastTheLastSectionIsOneTrackedMove()
    {
        SectionWindow s;
        const QStringList before = bodyTexts(*s.m.doc);
        s.command("H1", false);
        QCOMPARE(s.m.count(Revision::MovedFrom), 2);
        QCOMPARE(s.m.count(Revision::MovedTo), 2);
        QCOMPARE(s.m.count(Revision::Deletion) + s.m.count(Revision::Insertion), 0);
        QCOMPARE(s.signals, 0);
        auto kept = open(savedByWindow(s.m.w));
        acceptAll(*kept);
        QCOMPARE(bodyTexts(*kept), QStringList({QStringLiteral("H0"), QStringLiteral("B0"), QStringLiteral("H2"), QStringLiteral("B2"), QStringLiteral("H1"), QStringLiteral("B1.0")}));
        rejectAll(*s.m.doc);
        QCOMPARE(bodyTexts(*s.m.doc), before);
    }

    // Two moves in one document (of sections that do not touch the other's paragraphs): two moves, with names of their own, and both settle.
    void twoSectionsMovedAreTwoTrackedMoves()
    {
        QByteArray body;
        for (int i = 0; i < 6; ++i) body += para(run(("H" + QByteArray::number(i)).constData()), "<w:outlineLvl w:val=\"0\"/>") + para(run(("B" + QByteArray::number(i)).constData()));
        SectionWindow s(body);
        const QStringList before = bodyTexts(*s.m.doc);
        s.command("H1", true);
        s.command("H5", true);   // (the last one: its mark before it goes with it)
        QCOMPARE(s.signals, 0);
        QCOMPARE(s.m.count(Revision::MovedTo), 4);
        QCOMPARE(s.m.count(Revision::MovedFrom), 4);
        QCOMPARE(s.m.count(Revision::Deletion) + s.m.count(Revision::Insertion), 0);
        const QByteArray saved = savedByWindow(s.m.w);
        QCOMPARE(packageProblem(saved), QString());
        QCOMPARE(documentXml(saved).count("<w:moveFromRangeStart"), 2);
        auto back = open(saved);
        rejectAll(*back);
        QCOMPARE(bodyTexts(*back), before);
        auto kept = open(saved);
        acceptAll(*kept);
        QCOMPARE(bodyTexts(*kept), QStringList({"H1", "B1", "H0", "B0", "H2", "B2", "H3", "B3", "H5", "B5", "H4", "B4"}));
    }

    // What cannot be recorded faithfully (here, a section of more paragraphs than a move holds) is moved as it is, and the document says it was not recorded: no deletion and insertion of the whole.
    void aSectionTooLargeToRecordIsMovedAsItIsAndSaysSo()
    {
        SectionWindow s(sectionsBody(2001));   // (the heading and 2001 more: the design's figure, written out, so that a change of the limit shows here)
        const QStringList before = bodyTexts(*s.m.doc);
        s.command("H1", true);
        QCOMPARE(s.signals, 1);
        QCOMPARE(revisionCount(s.m.doc->story()), 0);
        QCOMPARE(bodyTexts(*s.m.doc).first(), QStringLiteral("H1"));
        QCOMPARE(bodyTexts(*s.m.doc).size(), before.size());
        QVERIFY(s.m.doc->undo());
        QCOMPARE(bodyTexts(*s.m.doc), before);
    }

    // A section of exactly the most paragraphs is still one move.
    void aSectionOfTheMostParagraphsIsStillOneMove()
    {
        SectionWindow s(sectionsBody(1999));   // (the heading and 1999 more: the most)
        s.command("H1", true);
        QCOMPARE(s.signals, 0);
        QCOMPARE(s.m.count(Revision::MovedTo), 2000);
    }

    // After a recorded move the caret goes with the section, so the same command again moves that section again, and Reject All puts it back where it began.
    void aSectionMovedUpTwiceInARowGoesUpTwoPlaces()
    {
        SectionWindow s(fourSectionsBody());
        const QStringList before = bodyTexts(*s.m.doc);
        s.command("H3", true);
        s.again(true);
        QCOMPARE(s.signals, 0);   // (the second press moves the copy of the first: the move stays one move, from the old place to where the copy lands)
        const QByteArray saved = savedByWindow(s.m.w);
        QCOMPARE(packageProblem(saved), QString());
        auto kept = open(saved);
        acceptAll(*kept);
        QCOMPARE(bodyTexts(*kept), QStringList({"H0", "B0", "H3", "B3", "H1", "B1", "H2", "B2"}));
        auto back = open(saved);
        rejectAll(*back);
        QCOMPARE(bodyTexts(*back), before);
        rejectAll(*s.m.doc);
        QCOMPARE(bodyTexts(*s.m.doc), before);
    }

    // The last section moved to the very start of a text that begins with a heading: Reject gives the document as it was, with no empty first paragraph.
    void aLastSectionMovedToTheStartIsRejectedToTheOriginal()
    {
        for (int sections : {2, 4}) {
            QByteArray body;
            for (int i = 0; i < sections; ++i) body += para(run(("H" + QByteArray::number(i)).constData()), "<w:outlineLvl w:val=\"0\"/>") + para(run(("B" + QByteArray::number(i)).constData()));
            SectionWindow s(body);
            const QStringList before = bodyTexts(*s.m.doc);
            const int blocks = s.m.doc->story()->blockCount();
            const QByteArray original = documentXml(s.m.doc->toDocx());
            const QByteArray last = "H" + QByteArray::number(sections - 1);
            s.command(last.constData(), true);
            for (int i = 2; i < sections; ++i) s.again(true);
            QCOMPARE(bodyTexts(*s.m.doc).mid(0, 2), QStringList({QString::fromLatin1(last), QStringLiteral("B") + QString::number(sections - 1)}));
            const QByteArray saved = savedByWindow(s.m.w);
            auto back = open(saved);
            rejectAll(*back);
            QCOMPARE(bodyTexts(*back), before);
            QCOMPARE(back->story()->blockCount(), blocks);
            QVERIFY(documentXml(back->toDocx()) == original);
            rejectAll(*s.m.doc);
            QCOMPARE(bodyTexts(*s.m.doc), before);
            QCOMPARE(s.m.doc->story()->blockCount(), blocks);
        }
    }

    // The same through cut and paste, and through drag and drop: the last paragraphs moved before the first one, which is a heading (of an outline level, or of a heading style).
    void aLastSectionMovedByCutOrDragToTheStartIsRejectedToTheOriginal()
    {
        const QByteArray styles = "<w:style w:type=\"paragraph\" w:styleId=\"Heading1\"><w:name w:val=\"heading 1\"/><w:basedOn w:val=\"Normal\"/><w:pPr><w:keepNext/><w:outlineLvl w:val=\"0\"/></w:pPr></w:style>";
        for (const bool styled : {false, true})
            for (const bool drag : {false, true})
                for (const int sections : {2, 4})
                    for (const int tail : {1, 2, 3}) {
                        // (`tail` 3 has an empty last paragraph, which is the end of the last section)
                        const QString label = QStringLiteral("styled %1, drag %2, %3 sections, %4 paragraphs").arg(styled).arg(drag).arg(sections).arg(tail);
                        QByteArray body;
                        for (int i = 0; i < sections; ++i)
                            body += para(run(("H" + QByteArray::number(i)).constData()), styled ? QByteArray("<w:pStyle w:val=\"Heading1\"/>") : QByteArray("<w:outlineLvl w:val=\"0\"/>")) + para(run(("B" + QByteArray::number(i)).constData()));
                        if (tail == 3) body += para(QByteArray());
                        MoveWindow m(styled ? makeDocxNumbered(body, styles) : makeDocx(body));
                        const QStringList before = bodyTexts(*m.doc);
                        const int blocks = m.doc->story()->blockCount();
                        const QByteArray original = documentXml(m.doc->toDocx());
                        if (drag) {
                            m.selectToEnd(blocks - tail);
                            QTextCursor c = m.w.view()->cursor();
                            QVERIFY2(moveSelectedText(*m.doc, c, 0, false), qPrintable(label));
                        } else {
                            m.cutToEndAndPasteBefore(blocks - tail, 0);
                        }
                        QVERIFY2(bodyTexts(*m.doc).mid(0, qMin(tail, 2)) == before.mid(blocks - tail, qMin(tail, 2)), qPrintable(label + QStringLiteral(": not moved: ") + bodyTexts(*m.doc).join('|')));
                        const QByteArray saved = savedByWindow(m.w);
                        auto back = open(saved);
                        rejectAll(*back);
                        QVERIFY2(bodyTexts(*back) == before && back->story()->blockCount() == blocks, qPrintable(label + QStringLiteral(": reopened, rejected: ") + bodyTexts(*back).join('|')));
                        QVERIFY2(documentXml(back->toDocx()) == original, qPrintable(label + QStringLiteral(": reopened, rejected: file differs")));
                        rejectAll(*m.doc);
                        QVERIFY2(bodyTexts(*m.doc) == before && m.doc->story()->blockCount() == blocks, qPrintable(label + QStringLiteral(": rejected: ") + bodyTexts(*m.doc).join('|')));
                        QVERIFY2(documentXml(m.doc->toDocx()) == original, qPrintable(label + QStringLiteral(": rejected: file differs")));
                    }
    }

    void aSectionMovedDownTwiceInARowGoesDownTwoPlaces()
    {
        SectionWindow s(fourSectionsBody());
        const QStringList before = bodyTexts(*s.m.doc);
        s.command("H0", false);
        s.again(false);
        const QByteArray saved = savedByWindow(s.m.w);
        QCOMPARE(packageProblem(saved), QString());
        auto kept = open(saved);
        acceptAll(*kept);
        QCOMPARE(bodyTexts(*kept), QStringList({"H1", "B1", "H2", "B2", "H0", "B0", "H3", "B3"}));
        auto back = open(saved);
        rejectAll(*back);
        QCOMPARE(bodyTexts(*back), before);
        rejectAll(*s.m.doc);
        QCOMPARE(bodyTexts(*s.m.doc), before);
    }

    // The caret in the half that was moved from (deleted text): the command does not move that half alone, where Reject All could not put it back; it says why.
    void aSectionsMovedFromHalfIsNotMovedAlone()
    {
        SectionWindow s(fourSectionsBody());
        const QStringList before = bodyTexts(*s.m.doc);
        s.command("H3", true);
        const QStringList moved = bodyTexts(*s.m.doc);
        // (the first "H3" of the text is the moved-from one when the section went up; here the ghost of the last section is the last one)
        QTextCursor c(s.m.doc->story());
        c.setPosition(s.m.doc->story()->lastBlock().previous().position());
        s.m.w.view()->setCursor(c);
        s.m.w.statusBar()->clearMessage();
        s.again(true);
        QCOMPARE(bodyTexts(*s.m.doc), moved);
        QVERIFY(!s.m.w.statusBar()->currentMessage().isEmpty());
        rejectAll(*s.m.doc);
        QCOMPARE(bodyTexts(*s.m.doc), before);
    }

    // The same text with Track Changes on and off, whatever paragraphs the section holds: blank ones in the middle, and an empty last paragraph.
    void aSectionWithBlankParagraphsIsOneTrackedMoveWithTheSameText()
    {
        struct Case {
            const char *name, *heading;
            bool up;
            QByteArray body;
        };
        auto blank = [] { return para(QByteArray()); };
        auto head = [](const char *t) { return para(run(t), "<w:outlineLvl w:val=\"0\"/>"); };
        const QList<Case> cases = {
            {"blank in the middle, up", "H1", true, head("H0") + para(run("B0")) + head("H1") + para(run("B1a")) + blank() + para(run("B1b")) + head("H2") + para(run("B2"))},
            {"blank in the middle, down", "H0", false, head("H0") + para(run("B0")) + blank() + para(run("B0b")) + head("H1") + para(run("B1")) + head("H2") + para(run("B2"))},
            {"blank at the end of the section, up", "H1", true, head("H0") + para(run("B0")) + head("H1") + para(run("B1")) + blank() + head("H2") + para(run("B2"))},
            {"empty last paragraph, up", "H1", true, head("H0") + para(run("B0")) + head("H1") + para(run("B1")) + blank()},
            {"empty last paragraph, section above moves down", "H0", false, head("H0") + para(run("B0")) + head("H1") + para(run("B1")) + blank()},
            {"empty last paragraph, a middle section down past it", "H1", false, head("H0") + para(run("B0")) + head("H1") + para(run("B1")) + head("H2") + para(run("B2")) + blank()},
            {"empty last paragraph, middle up", "H1", true, head("H0") + para(run("B0")) + head("H1") + para(run("B1")) + head("H2") + para(run("B2")) + blank()},
        };
        for (const Case &c : cases) {
            SectionWindow on(c.body);
            MoveWindow off(makeDocx(c.body), false);
            const QStringList before = bodyTexts(*on.m.doc);
            on.command(c.heading, c.up);
            QVERIFY2(on.m.count(Revision::Deletion) + on.m.count(Revision::Insertion) == 0, c.name);
            {   // (the same command with Track Changes off)
                QTextCursor cur(off.doc->story());
                cur.setPosition(headingPosition(*off.doc, QString::fromLatin1(c.heading)));
                off.w.view()->setCursor(cur);
                off.w.refreshNow();
                QTRY_VERIFY(off.w.act(c.up ? "view.moveSectionUp" : "view.moveSectionDown")->isEnabled());
                off.w.act(c.up ? "view.moveSectionUp" : "view.moveSectionDown")->trigger();
            }
            const QByteArray saved = savedByWindow(on.m.w);
            QVERIFY2(packageProblem(saved).isEmpty(), c.name);
            auto kept = open(saved);
            acceptAll(*kept);
            QVERIFY2(bodyTexts(*kept) != before, c.name);
            QVERIFY2(bodyTexts(*kept) == bodyTexts(*off.doc), qPrintable(QString::fromLatin1(c.name) + QStringLiteral(": ") + bodyTexts(*kept).join(QLatin1Char('|')) + QStringLiteral(" instead of ") + bodyTexts(*off.doc).join(QLatin1Char('|'))));
            auto back = open(saved);
            rejectAll(*back);
            QVERIFY2(bodyTexts(*back) == before, c.name);
            QVERIFY2(on.signals == 0 && on.m.count(Revision::MovedFrom) > 0, c.name);   // (every one is recorded as a move)
        }
    }

    // ---------------------------------------------------------------- a section moved as one tracked move, through everything a person does with it
    // The numbers the headings of a document show, by their words ("N2=2"), without the paragraphs that are the old place of a move.
    static QStringList liveNumbers(WriteDoc &doc)
    {
        QStringList out;
        for (QTextBlock b = doc.story()->begin(); b.isValid(); b = b.next()) {
            QTextList *list = b.textList();
            if (!list) continue;
            bool old = false;
            for (const Revision &r : revisionsIn(doc.story(), b.position(), b.position() + b.length())) old = old || r.kind == Revision::MovedFrom || r.kind == Revision::Deletion || r.kind == Revision::MarkDeleted;
            if (old) continue;
            QString n = b.blockFormat().stringProperty(tp::BulletChar);
            if (n.isEmpty()) n = QString::number(list->format().start() + list->itemNumber(b));
            n.remove(QRegularExpression(QStringLiteral("[.)]$")));
            out << b.text().remove(QChar::ObjectReplacementCharacter) + QLatin1Char('=') + n;
        }
        return out;
    }
    // The section of the heading moved with Track Changes on: it is one recorded move (no deletion and insertion, no notice), and then:
    // Undo takes it back and Redo does it again, each as one step; the file saved with the marks opens with the same marks; Accept gives `accepted` and Reject the text as it was, in that file and in
    // the window; the same section moved again after Accept and after Reject is recorded again; an .odt saved with the marks opens with changes, and settles to the same words.
    // `look` is called with each state ("marked", "unchanged", "accepted", "rejected"), the document in it, to check what the case is about; `view` is the view of changes the window starts in (-1: as it is).
    void checkRecordedSectionMove(const QByteArray &package, const char *heading, bool up, const QStringList &accepted, const char *label, const std::function<void(WriteDoc &, const char *)> &look = {}, int view = -1)
    {
        auto note = [&](const char *what) { return (QString::fromLatin1(label) + QStringLiteral(": ") + QLatin1String(what)).toLocal8Bit(); };   // (the bytes themselves: a pointer into a temporary would be read after it is gone)
        auto looked = [&](WriteDoc &doc, const char *state) {
            if (look) look(doc, state);
        };
        SectionWindow s(package, SectionWindow::Package());
        if (view >= 0) s.m.doc->setRevisionView(view);
        const QStringList before = bodyTexts(*s.m.doc);
        looked(*s.m.doc, "unchanged");
        QVERIFY2(!s.m.doc->canUndo(), note("nothing to undo yet"));
        s.command(heading, up);
        QVERIFY2(s.signals == 0, note("not recorded: the notice was given"));
        QVERIFY2(s.m.w.statusBar()->currentMessage() != untrackedNoticeText(), note("the notice is on the status bar"));
        QVERIFY2(s.m.count(Revision::MovedFrom) > 0 && s.m.count(Revision::MovedTo) > 0 && s.m.count(Revision::Deletion) + s.m.count(Revision::Insertion) == 0, note("not marked as a move"));
        const QVector<Revision::Kind> done = s.m.kinds();
        const QStringList moved = bodyTexts(*s.m.doc);
        looked(*s.m.doc, "marked");
        // One Undo, one Redo.
        QVERIFY2(s.m.doc->undo(), note("undo"));
        QVERIFY2(revisionCount(s.m.doc->story()) == 0 && bodyTexts(*s.m.doc) == before && !s.m.doc->canUndo(), note("one undo takes it all back"));
        looked(*s.m.doc, "unchanged");
        QVERIFY2(s.m.doc->redo(), note("redo"));
        QVERIFY2(s.m.kinds() == done && bodyTexts(*s.m.doc) == moved && !s.m.doc->canRedo(), note("one redo does it all again"));
        looked(*s.m.doc, "marked");
        // Saved with the marks, and opened again.
        const QByteArray saved = savedByWindow(s.m.w);
        QVERIFY2(packageProblem(saved).isEmpty(), note("the saved file has a problem"));
        auto reopened = open(saved);
        QVERIFY2(reopened, note("the saved file does not open"));
        QVector<Revision::Kind> kinds;
        for (const Revision &r : revisionsIn(reopened->story())) kinds.push_back(r.kind);
        QVERIFY2(kinds == done && bodyTexts(*reopened) == moved, note("the marks are not all there when it is opened again"));
        looked(*reopened, "marked");
        auto kept = open(saved);
        acceptAll(*kept);
        QVERIFY2(bodyTexts(*kept) == accepted && revisionCount(kept->story()) == 0, note("accepted text"));
        QVERIFY2(packageProblem(kept->toDocx()).isEmpty(), note("the accepted file has a problem"));
        looked(*kept, "accepted");
        auto back = open(saved);
        rejectAll(*back);
        QVERIFY2(bodyTexts(*back) == before && revisionCount(back->story()) == 0, note("rejected text"));
        QVERIFY2(packageProblem(back->toDocx()).isEmpty(), note("the rejected file has a problem"));
        looked(*back, "rejected");
        // In the window: Accept, then the section moved the other way (recorded again); Reject of that gives the accepted text.
        acceptAll(*s.m.doc);
        QVERIFY2(bodyTexts(*s.m.doc) == accepted, note("accepted text in the window"));
        looked(*s.m.doc, "accepted");
        s.command(heading, !up);
        QVERIFY2(s.signals == 0 && s.m.count(Revision::MovedFrom) > 0 && s.m.count(Revision::Deletion) + s.m.count(Revision::Insertion) == 0, note("a second move after Accept is not recorded"));
        rejectAll(*s.m.doc);
        QVERIFY2(bodyTexts(*s.m.doc) == accepted, qPrintable(QString::fromLatin1(label) + QStringLiteral(": the second move rejected: ") + bodyTexts(*s.m.doc).join(QLatin1Char('|')).left(300)));
        // Reject, then the same move again, and Accept.
        SectionWindow r(package, SectionWindow::Package());
        if (view >= 0) r.m.doc->setRevisionView(view);
        r.command(heading, up);
        rejectAll(*r.m.doc);
        QVERIFY2(bodyTexts(*r.m.doc) == before, note("rejected text in the window"));
        looked(*r.m.doc, "rejected");
        r.command(heading, up);
        QVERIFY2(r.signals == 0 && r.m.count(Revision::MovedFrom) > 0 && r.m.count(Revision::Deletion) + r.m.count(Revision::Insertion) == 0, note("a second move after Reject is not recorded"));
        acceptAll(*r.m.doc);
        QVERIFY2(bodyTexts(*r.m.doc) == accepted, note("the second move accepted"));
        looked(*r.m.doc, "accepted");
        // An .odt keeps the changes (as deletions and insertions, as for any move) and settles to the same words (without the empty paragraph it keeps where each half was).
        SectionWindow o(package, SectionWindow::Package());
        if (view >= 0) o.m.doc->setRevisionView(view);
        o.command(heading, up);
        QString err;
        const QByteArray odt = o.m.doc->toOdt(&err);
        QVERIFY2(!odt.isEmpty(), qPrintable(err));
        auto words = [](const WriteDoc &d) {
            QStringList out = bodyTexts(d);
            out.removeAll(QString());
            return out;
        };
        QStringList wantAccepted = accepted, wantBefore = before;
        wantAccepted.removeAll(QString());
        wantBefore.removeAll(QString());
        auto odtKept = WriteDoc::fromOdt(odt, &err);
        QVERIFY2(odtKept && revisionCount(odtKept->story()) > 0, note("the .odt has no changes"));
        auto odtBack = WriteDoc::fromOdt(odt, &err);
        acceptAll(*odtKept);
        rejectAll(*odtBack);
        QVERIFY2(words(*odtKept) == wantAccepted, qPrintable(QString::fromLatin1(label) + QStringLiteral(": .odt accepted: ") + words(*odtKept).join(QLatin1Char('|'))));
        QVERIFY2(words(*odtBack) == wantBefore, qPrintable(QString::fromLatin1(label) + QStringLiteral(": .odt rejected: ") + words(*odtBack).join(QLatin1Char('|'))));
    }

    // A numbered heading moved in front of a heading that is not in its list: recorded, with the right numbers while both marks show, after Accept, and after Reject. The old place is numbered as a tracked
    // deletion of the same heading is: it takes no number where deleted words are hidden, and its own, with the live headings after it counting it, where they are shown.
    void aNumberedHeadingMovedBeforeAPlainHeadingIsOneTrackedMove()
    {
        auto head = [](const char *t, bool list) { return para(run(t), QByteArray(list ? "<w:numPr><w:ilvl w:val=\"0\"/><w:numId w:val=\"1\"/></w:numPr>" : "") + "<w:outlineLvl w:val=\"0\"/>"); };
        const QByteArray middle = makeDocxNumbered(head("N1", true) + para(run("b1")) + head("H0", false) + para(run("B0")) + head("N2", true) + para(run("b2")) + head("N3", true) + para(run("b3")));
        const QByteArray first = makeDocxNumbered(head("H0", false) + para(run("B0")) + head("N1", true) + para(run("b1")) + head("N2", true) + para(run("b2")) + head("N3", true) + para(run("b3")));
        const QStringList numbered = {"N1=1", "N2=2", "N3=3"};
        // What the live headings show after a tracked deletion of N2's section, in a view: the rule the old place of a move follows.
        auto afterADeletion = [&](int view) {
            SectionWindow d(middle, SectionWindow::Package());
            d.m.doc->setRevisionView(view);
            QTextCursor c(d.m.doc->story());
            c.setPosition(headingPosition(*d.m.doc, QStringLiteral("N2")));
            c.setPosition(headingPosition(*d.m.doc, QStringLiteral("N3")), QTextCursor::KeepAnchor);
            removeSelection(*d.m.doc, c);
            return liveNumbers(*d.m.doc);
        };
        for (const int view : {0, int(tp::kRevisionShowDeleted | tp::kRevisionMark)}) {
            const bool shown = view != 0;
            const QStringList deleted = afterADeletion(view);
            QCOMPARE(deleted, shown ? QStringList({"N1=1", "N3=3"}) : QStringList({"N1=1", "N3=2"}));
            auto numbersAre = [&](const QStringList &marked) {
                return [&, marked](WriteDoc &doc, const char *state) {
                    const QStringList want = QLatin1String(state) == QLatin1String("marked") && (doc.revisionView() & tp::kRevisionShowDeleted) ? marked : numbered;
                    QVERIFY2(liveNumbers(doc) == want, qPrintable(QString::fromLatin1(state) + QStringLiteral(" in view ") + QString::number(doc.revisionView()) + QLatin1Char(' ') + liveNumbers(doc).join(QLatin1Char(' '))));
                };
            };
            // (in the middle of its list: the heading after it is numbered as after the deletion, and the copy takes one more)
            checkRecordedSectionMove(middle, "N2", true, {"N1", "b1", "N2", "b2", "H0", "B0", "N3", "b3"}, "numbered, middle", numbersAre({"N1=1", "N2=2", "N3=4"}), view);
            QCOMPARE(QStringLiteral("N3=%1").arg(deleted.last().section(QLatin1Char('='), 1).toInt() + 1), shown ? QStringLiteral("N3=4") : QStringLiteral("N3=3"));
            // (the first of its list, to the start of the text)
            checkRecordedSectionMove(first, "N1", true, {"N1", "b1", "H0", "B0", "N2", "b2", "N3", "b3"}, "numbered, first", numbersAre({"N1=1", "N2=3", "N3=4"}), view);
        }
    }

    // A numbered heading moved down below a plain section: the same.
    void aNumberedHeadingMovedDownBelowAPlainSectionIsOneTrackedMove()
    {
        auto head = [](const char *t, bool list) { return para(run(t), QByteArray(list ? "<w:numPr><w:ilvl w:val=\"0\"/><w:numId w:val=\"1\"/></w:numPr>" : "") + "<w:outlineLvl w:val=\"0\"/>"); };
        const QByteArray body = head("N1", true) + para(run("b1")) + head("N2", true) + para(run("b2")) + head("H0", false) + para(run("B0")) + head("N3", true) + para(run("b3"));
        for (const int view : {0, int(tp::kRevisionShowDeleted | tp::kRevisionMark)})
            checkRecordedSectionMove(makeDocxNumbered(body), "N2", false, {"N1", "b1", "H0", "B0", "N2", "b2", "N3", "b3"}, "numbered, down", [](WriteDoc &doc, const char *state) {
                const bool shown = QLatin1String(state) == QLatin1String("marked") && (doc.revisionView() & tp::kRevisionShowDeleted);
                const QStringList want = shown ? QStringList({"N1=1", "N2=3", "N3=4"}) : QStringList({"N1=1", "N2=2", "N3=3"});
                QVERIFY2(liveNumbers(doc) == want, qPrintable(QString::fromLatin1(state) + QLatin1Char(' ') + liveNumbers(doc).join(QLatin1Char(' '))));
            }, view);
    }

    // The last section when the document ends in an empty paragraph, moved in each way that touches it.
    void aSectionMovedWithTheEmptyLastParagraphIsOneTrackedMove()
    {
        auto blank = [] { return para(QByteArray()); };
        auto head = [](const char *t) { return para(run(t), "<w:outlineLvl w:val=\"0\"/>"); };
        checkRecordedSectionMove(makeDocx(head("H0") + para(run("B0")) + head("H1") + para(run("B1")) + blank()), "H1", true, {"H1", "B1", "", "H0", "B0"}, "blank last, last section up");
        checkRecordedSectionMove(makeDocx(head("H0") + para(run("B0")) + head("H1") + para(run("B1")) + blank()), "H0", false, {"H1", "B1", "", "H0", "B0"}, "blank last, section above moves down");
        checkRecordedSectionMove(makeDocx(head("H0") + para(run("B0")) + head("H1") + para(run("B1")) + head("H2") + para(run("B2")) + blank()), "H1", false, {"H0", "B0", "H2", "B2", "", "H1", "B1"}, "blank last, middle section down");
    }

    // ---------------------------------------------------------------- a section moved to the very end
    // (A paragraph first: the section that moved to the end, moved up again, goes before the long one, not to the start of the text.)
    // A small section (H0 and B0, the paragraph centered) and a long section after it (`tail` paragraphs, the last one right-aligned), then the page setup of the document.
    static QByteArray longTailBody(int tail, const QByteArray &ending = QByteArray())
    {
        QByteArray body = para(run("Intro")) + para(run("H0"), "<w:outlineLvl w:val=\"0\"/>") + para(run("B0"), "<w:jc w:val=\"center\"/>") + para(run("H1"), "<w:outlineLvl w:val=\"0\"/>");
        for (int i = 0; i < tail; ++i) body += para(run(("T" + QByteArray::number(i)).constData()), i == tail - 1 ? "<w:jc w:val=\"right\"/>" : "");
        return body + ending + "<w:sectPr><w:pgSz w:w=\"11111\" w:h=\"15555\"/></w:sectPr>";
    }
    static QStringList longTailAfter(int tail)
    {
        QStringList out = {"Intro", "H1"};
        for (int i = 0; i < tail; ++i) out << QStringLiteral("T%1").arg(i);
        return out + QStringList({"H0", "B0"});
    }
    static void centeredAndRight(WriteDoc &doc, const char *state)
    {
        for (QTextBlock b = doc.story()->begin(); b.isValid(); b = b.next()) {
            if (b.text() == QLatin1String("B0")) QVERIFY2(b.blockFormat().alignment() == Qt::AlignHCenter, state);
            if (b.text() == QLatin1String("T2000")) QVERIFY2(b.blockFormat().alignment() == Qt::AlignRight, state);
        }
    }
    // The section of the heading moved down with Track Changes off: the file it gives.
    static QByteArray savedAfterAnUntrackedMoveDown(const QByteArray &package, const char *heading)
    {
        MoveWindow m(package, false);
        QString why;
        moveSectionBy(*m.doc, headingPosition(*m.doc, QString::fromLatin1(heading)), false, &why);
        return savedByWindow(m.w);
    }

    // The section goes down below a text too long to be recorded as the move of that text: it is the section that is recorded as moved, to the very end.
    void aSmallSectionMovedBelowALongTextIsOneTrackedMove()
    {
        checkRecordedSectionMove(makeDocx(longTailBody(2001)), "H0", false, longTailAfter(2001), "long tail", centeredAndRight);
    }

    // The same below a table and a last paragraph (a tail the move of the tail does not take), with words and empty.
    void aSmallSectionMovedBelowATableAndALastParagraphIsOneTrackedMove()
    {
        auto head = [](const char *t) { return para(run(t), "<w:outlineLvl w:val=\"0\"/>"); };
        const QByteArray table = "<w:tbl><w:tblPr/><w:tblGrid><w:gridCol w:w=\"4000\"/></w:tblGrid><w:tr><w:tc><w:tcPr><w:tcW w:w=\"4000\" w:type=\"dxa\"/></w:tcPr>" + para(run("cell")) + "</w:tc></w:tr></w:tbl>";
        checkRecordedSectionMove(makeDocx(para(run("Intro")) + head("H0") + para(run("B0")) + head("H1") + para(run("B1")) + table + para(run("last"))), "H0", false, {"Intro", "H1", "B1", "cell", "last", "H0", "B0"}, "table, last words");
        checkRecordedSectionMove(makeDocx(para(run("Intro")) + head("H0") + para(run("B0")) + head("H1") + para(run("B1")) + table + para(QByteArray())), "H0", false, {"Intro", "H1", "B1", "cell", "", "H0", "B0"}, "table, empty last");
    }

    // What the saved file holds: one pair of move ranges, the last paragraph of the file without a mark of the move, the page setup after it; the same file again from the reopened one; Reject of the
    // reopened one gives the file it was, and Accept the file that an untracked move gives.
    void aSectionMovedToTheEndIsAMovePairWithTheLastParagraphMarkInPlace()
    {
        const QByteArray package = makeDocx(longTailBody(2001));
        SectionWindow s(package, SectionWindow::Package());
        s.command("H0", false);
        QCOMPARE(s.signals, 0);
        const QByteArray saved = savedByWindow(s.m.w);
        QCOMPARE(packageProblem(saved), QString());
        const QByteArray x = documentXml(saved);
        QCOMPARE(count(x, "<w:moveFromRangeStart"), 1);
        QCOMPARE(count(x, "<w:moveToRangeStart"), 1);
        QCOMPARE(count(x, "<w:moveFromRangeEnd"), 1);
        QCOMPARE(count(x, "<w:moveToRangeEnd"), 1);
        const int sect = x.lastIndexOf("<w:sectPr");
        QVERIFY(sect > 0 && x.mid(sect).contains("w:w=\"11111\""));
        // (The last paragraph is the section's last: its words are the move's, its mark is the document's own, and it has no pPr of a move.)
        const int lastP = std::max(x.lastIndexOf("<w:p>"), x.lastIndexOf("<w:p "));
        const QByteArray last = x.mid(lastP, sect - lastP);
        QVERIFY2(last.contains("B0") && last.contains("<w:moveTo "), last.constData());
        const int pPr = last.indexOf("</w:pPr>");
        QVERIFY2(pPr < 0 || !last.left(pPr).contains("moveTo"), last.constData());
        auto again = open(saved);
        QVERIFY(again);
        QCOMPARE(documentXml(again->toDocx()), x);
        auto back = open(saved);
        rejectAll(*back);
        auto first = open(package);
        QCOMPARE(documentXml(back->toDocx()), documentXml(first->toDocx()));
        auto kept = open(saved);
        acceptAll(*kept);
        QCOMPARE(documentXml(kept->toDocx()), documentXml(open(savedAfterAnUntrackedMoveDown(package, "H0"))->toDocx()));
    }

    // With Track Changes off the section goes to the end as it did: no marks, no notice.
    void aSectionMovedToTheEndWithTrackingOffIsNotMarked()
    {
        MoveWindow m(makeDocx(longTailBody(5)), false);
        QString why;
        QVERIFY(moveSectionBy(*m.doc, headingPosition(*m.doc, QStringLiteral("H0")), false, &why));
        QCOMPARE(revisionCount(m.doc->story()), 0);
        QCOMPARE(bodyTexts(*m.doc), longTailAfter(5));
    }

    // A section with a section break in it is still refused at the end, with the message that says why.
    void aSectionWithASectionBreakMovedToTheEndStaysRefused()
    {
        const QByteArray body = para(run("H0"), "<w:outlineLvl w:val=\"0\"/>") + para(run("B0"), "<w:sectPr><w:pgSz w:w=\"9999\" w:h=\"9999\"/></w:sectPr>") + para(run("H1"), "<w:outlineLvl w:val=\"0\"/>") + para(run("B1"));
        SectionWindow s(body);
        const QStringList before = bodyTexts(*s.m.doc);
        QString why;
        QVERIFY(!moveSectionBy(*s.m.doc, headingPosition(*s.m.doc, QStringLiteral("H0")), false, &why));
        QCOMPARE(why, QStringLiteral("This section includes a section break, and moving it would change the page layout of other text, so it can't be moved."));
        QCOMPARE(bodyTexts(*s.m.doc), before);
    }

    // ---------------------------------------------------------------- what a moved section holds
    // The body of a document: three sections, the middle one of them (H1) of three paragraphs with the object in the middle one.
    static QByteArray heldBody(Held what)
    {
        QByteArray in;
        switch (what) {
        case Held::Bookmark: in = "<w:bookmarkStart w:id=\"4\" w:name=\"mid\"/>" + run("inside") + "<w:bookmarkEnd w:id=\"4\"/>"; break;
        case Held::Comment: in = commented(2, "inside"); break;
        case Held::Field: in = "<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> PAGE </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r>" + run("inside") + "<w:r><w:fldChar w:fldCharType=\"end\"/></w:r>"; break;
        case Held::Control: in = "<w:sdt><w:sdtPr><w:alias w:val=\"Nm\"/><w:tag w:val=\"t1\"/></w:sdtPr><w:sdtContent>" + run("inside") + "</w:sdtContent></w:sdt>"; break;
        case Held::Note: in = run("inside") + "<w:r><w:footnoteReference w:id=\"2\"/></w:r>"; break;
        }
        auto head = [](const char *t) { return para(run(t), "<w:outlineLvl w:val=\"0\"/>"); };
        return head("H0") + para(run("B0")) + head("H1") + para(run("B1a")) + para(run("before ") + in + run(" after")) + para(run("B1c")) + head("H2") + para(run("B2"));
    }
    static QByteArray heldDocx(Held what)
    {
        const QByteArray body = heldBody(what);
        if (what == Held::Comment) return makeDocxWithComments(body, commentElement(2, "Ann", "COMMENTWORDS", "10000001"));
        if (what != Held::Note) return makeDocx(body);
        const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
        const QByteArray ns = QByteArray(kNs) + " xmlns:v=\"urn:schemas-microsoft-com:vml\"";
        office::PackageWriter w;
        w.addPart(QStringLiteral("/word/document.xml"), xml("<w:document " + ns + "><w:body>" + body + "<w:sectPr/></w:body></w:document>"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
        w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
        w.addPart(QStringLiteral("/word/footnotes.xml"), xml("<w:footnotes " + ns + "><w:footnote w:id=\"2\">" + para(run("NOTEWORDS")) + "</w:footnote></w:footnotes>"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.footnotes+xml"));
        w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("footnotes"), QStringLiteral("/word/footnotes.xml"));
        return w.finish();
    }
    // What a saved file holds of the object: how many of each of its pieces, as text (the same text means the same holdings).
    static QString heldIn(Held what, const QByteArray &zip)
    {
        const QByteArray x = documentXml(zip);
        auto order = [&](const char *a, const char *b, const char *c) { return x.indexOf(a) < x.indexOf(b) && x.indexOf(b) < x.indexOf(c) ? "ordered" : "disordered"; };
        switch (what) {
        case Held::Bookmark: return QStringLiteral("%1 %2 %3 %4").arg(count(x, "<w:bookmarkStart")).arg(count(x, "<w:bookmarkEnd")).arg(count(x, "w:name=\"mid\"")).arg(QLatin1String(order("<w:bookmarkStart", "inside", "<w:bookmarkEnd")));
        case Held::Comment: return QStringLiteral("%1 %2 %3 %4 %5").arg(count(x, "<w:commentRangeStart")).arg(count(x, "<w:commentRangeEnd")).arg(count(x, "<w:commentReference")).arg(count(partOf(zip, "/word/comments.xml"), "COMMENTWORDS")).arg(QLatin1String(order("<w:commentRangeStart", "inside", "<w:commentRangeEnd")));
        case Held::Field: return QStringLiteral("%1 %2 %3 %4 %5").arg(count(x, "w:fldCharType=\"begin\"")).arg(count(x, "w:fldCharType=\"separate\"")).arg(count(x, "w:fldCharType=\"end\"")).arg(count(x, "PAGE")).arg(QLatin1String(order("w:fldCharType=\"begin\"", "inside", "w:fldCharType=\"end\"")));
        case Held::Control: return QStringLiteral("%1 %2 %3 %4").arg(count(x, "<w:sdt>")).arg(count(x, "</w:sdt>")).arg(count(x, "w:val=\"t1\"")).arg(QLatin1String(order("<w:sdtContent>", "inside", "</w:sdtContent>")));
        case Held::Note: return QStringLiteral("%1 %2").arg(count(x, "<w:footnoteReference")).arg(count(partOf(zip, "/word/footnotes.xml"), "NOTEWORDS"));
        }
        return QString();
    }
    // The section moved up with Track Changes on, then settled each way, in the window and in the file saved and opened again: the object is in the text once, whole, and in the same place.
    void checkMovedSectionHolds(Held what, const char *label)
    {
        const QString once = heldIn(what, heldDocx(what));
        const QStringList texts = {"H0", "B0", "H1", "B1a", "before inside after", "B1c", "H2", "B2"};
        const QStringList moved = {"H1", "B1a", "before inside after", "B1c", "H0", "B0", "H2", "B2"};
        for (int way = 0; way < 4; ++way) {   // accept, reject, in the window; accept, reject, in the file opened again
            SectionWindow s(heldDocx(what), SectionWindow::Package());
            QVERIFY2(bodyTexts(*s.m.doc).mid(0, 8).join(QLatin1Char('|')).remove(QChar::ObjectReplacementCharacter) == texts.join(QLatin1Char('|')), label);
            s.command("H1", true);
            const bool recordedMove = true;
            QVERIFY2(recordedMove ? s.signals == 0 && s.m.count(Revision::MovedFrom) > 0 : s.signals == 1 && s.m.count(Revision::MovedFrom) == 0, label);
            const bool accept = way % 2 == 0;
            std::unique_ptr<WriteDoc> reopened;
            WriteDoc *doc = s.m.doc;
            const QByteArray saved = savedByWindow(s.m.w);
            QVERIFY2(packageProblem(saved).isEmpty(), label);
            if (way >= 2) {
                reopened = open(saved);
                QVERIFY2(reopened, label);
                doc = reopened.get();
            }
            QVERIFY2((accept ? acceptAll(*doc) : rejectAll(*doc)) > 0 || !recordedMove, label);
            QStringList got = bodyTexts(*doc);
            QVERIFY2(got == (accept || !recordedMove ? moved : texts), qPrintable(QString::fromLatin1(label) + QStringLiteral(" text: ") + got.join(QLatin1Char('|'))));
            const QByteArray after = doc->toDocx();
            QVERIFY2(packageProblem(after).isEmpty(), label);
            QCOMPARE(heldIn(what, after) + QStringLiteral(" (") + QString::fromLatin1(label) + (accept ? " accepted" : " rejected") + (way >= 2 ? " reopened)" : ")"), once + QStringLiteral(" (") + QString::fromLatin1(label) + (accept ? " accepted" : " rejected") + (way >= 2 ? " reopened)" : ")"));
        }
    }
    void aMovedSectionHoldingABookmarkKeepsItOnce() { checkMovedSectionHolds(Held::Bookmark, "bookmark"); }
    void aMovedSectionHoldingACommentKeepsItOnce() { checkMovedSectionHolds(Held::Comment, "comment"); }
    void aMovedSectionHoldingAFieldKeepsItOnce() { checkMovedSectionHolds(Held::Field, "field"); }
    void aMovedSectionHoldingAContentControlKeepsItOnce() { checkMovedSectionHolds(Held::Control, "content control"); }
    void aMovedSectionHoldingANoteReferenceKeepsItOnce() { checkMovedSectionHolds(Held::Note, "note reference"); }

    // ---------------------------------------------------------------- a section with comments, moved as one tracked move
    // The comments of a document and the words each covers, as text, in order of Id.
    static QStringList commentSummary(WriteDoc &doc)
    {
        QStringList out;
        const QString all = doc.story()->toPlainText();
        for (const Comment &c : comments(doc)) {
            QString covered = c.from >= 0 && c.to >= c.from ? all.mid(c.from, c.to - c.from) : QString();
            covered.remove(QChar::ObjectReplacementCharacter);
            out << QStringLiteral("%1 %2 [%3]").arg(c.id, 4).arg(c.text, covered);
        }
        out.sort();
        return out;
    }
    // The body of the document: three sections, the middle one (H1) with `count` comments (1: one on "inside"; 2: a second in the paragraph before; 3: two in the same paragraph).
    static QByteArray commentedBody(int count)
    {
        auto head = [](const char *t) { return para(run(t), "<w:outlineLvl w:val=\"0\"/>"); };
        QByteArray first = para(run("B1a")), middle = para(run("before ") + commented(2, "inside") + run(" after"));
        if (count == 2) first = para(run("B1a ") + commented(3, "second"));
        if (count == 3) middle = para(run("before ") + commented(2, "inside") + run(" and ") + commented(3, "second") + run(" after"));
        return head("H0") + para(run("B0")) + head("H1") + first + middle + para(run("B1c")) + head("H2") + para(run("B2")) + head("H3") + para(run("B3"));
    }
    static QByteArray commentedDocx(int count)
    {
        QByteArray list = commentElement(2, "Ann", "FIRSTWORDS", "10000001");
        if (count > 1) list += commentElement(3, "Bo", "SECONDWORDS", "10000002");
        return makeDocxWithComments(commentedBody(count), list);
    }
    // What the saved document holds of the comments: each Id's range start, range end, and reference once, in the new place of the move (between the marks of its range) when `marked`.
    static void checkCommentsOnce(const QByteArray &zip, int count, bool marked, const QString &label)
    {
        const QByteArray x = documentXml(zip);
        for (int id = 2; id < (count > 1 ? 4 : 3); ++id) {
            const QByteArray n = QByteArray::number(id);
            QVERIFY2(count_(x, "<w:commentRangeStart w:id=\"" + n + "\"/>") == 1 && count_(x, "<w:commentRangeEnd w:id=\"" + n + "\"/>") == 1 && count_(x, "<w:commentReference w:id=\"" + n + "\"/>") == 1, qPrintable(label + QStringLiteral(": comment %1 is not in the file once").arg(id)));
            QVERIFY2(x.indexOf("<w:commentRangeStart w:id=\"" + n + "\"/>") < x.indexOf("<w:commentRangeEnd w:id=\"" + n + "\"/>") && x.indexOf("<w:commentRangeEnd w:id=\"" + n + "\"/>") < x.indexOf("<w:commentReference w:id=\"" + n + "\"/>"), qPrintable(label + QStringLiteral(": the marks of comment %1 are out of order").arg(id)));
            if (marked) {
                const int start = x.indexOf("<w:commentRangeStart w:id=\"" + n + "\"/>");
                QVERIFY2(x.lastIndexOf("<w:moveToRangeStart", start) > x.lastIndexOf("<w:moveToRangeEnd", start), qPrintable(label + QStringLiteral(": comment %1 is not in the new place").arg(id)));
            }
        }
        QVERIFY2(count_(partOf(zip, "/word/comments.xml"), "FIRSTWORDS") == 1 && count_(partOf(zip, "/word/comments.xml"), "SECONDWORDS") == (count > 1 ? 1 : 0), qPrintable(label + QStringLiteral(": the comments part")));
    }
    static int count_(const QByteArray &hay, const QByteArray &needle) { return int(hay.count(needle)); }
    // Where the first comment's range starts, relative to the texts of two paragraphs: before the first, between them, or after the second.
    static int placeOf(const QByteArray &zip, const char *a, const char *b)
    {
        const QByteArray x = documentXml(zip);
        const int at = int(x.indexOf("<w:commentRangeStart w:id=\"2\"/>"));
        return at < x.indexOf(QByteArray(">") + a + "</w:t>") ? 0 : at < x.indexOf(QByteArray(">") + b + "</w:t>") ? 1 : 2;
    }
    void checkMovedSectionWithComments(int count, bool up)
    {
        const QString label = QStringLiteral("%1 comment(s), %2").arg(count).arg(up ? "up" : "down");
        auto note = [&](const char *what) { return (label + QStringLiteral(": ") + QLatin1String(what)).toLocal8Bit(); };   // (the bytes themselves: a pointer into a temporary would be read after it is gone)
        const QByteArray package = commentedDocx(count);
        const QStringList texts = {"H0", "B0", "H1", count == 2 ? "B1a second" : "B1a", count == 3 ? "before inside and second after" : "before inside after", "B1c", "H2", "B2", "H3", "B3"};
        QStringList moved = up ? QStringList{texts[2], texts[3], texts[4], texts[5], texts[0], texts[1], texts[6], texts[7], texts[8], texts[9]} : QStringList{texts[0], texts[1], texts[6], texts[7], texts[2], texts[3], texts[4], texts[5], texts[8], texts[9]};
        SectionWindow s(package, SectionWindow::Package());
        auto plain = [&](WriteDoc &d) {
            QStringList t = bodyTexts(d);
            for (QString &x : t) x.remove(QChar::ObjectReplacementCharacter);
            return t;
        };
        QVERIFY2(plain(*s.m.doc) == texts, note("start text"));
        const QStringList list = commentSummary(*s.m.doc);
        QVERIFY2(list.size() == (count > 1 ? 2 : 1), note("the comments are not read"));
        s.command("H1", up);
        QVERIFY2(s.signals == 0 && s.m.count(Revision::MovedFrom) > 0 && s.m.count(Revision::MovedTo) > 0 && s.m.count(Revision::Deletion) + s.m.count(Revision::Insertion) == 0, note("not recorded as a move"));
        const QStringList marked = plain(*s.m.doc);   // (both places show while the move is marked)
        QVERIFY2(marked.size() > texts.size() && commentSummary(*s.m.doc) == list, note("moved: text or comments"));
        const QVector<Revision::Kind> done = s.m.kinds();
        QVERIFY2(s.m.doc->undo() && plain(*s.m.doc) == texts && commentSummary(*s.m.doc) == list, note("undo: text or comments"));
        QVERIFY2(s.m.doc->redo() && plain(*s.m.doc) == marked && commentSummary(*s.m.doc) == list && s.m.kinds() == done, note("redo: text or comments"));
        // Saved with the marks: each comment once, in the new place; opened again, it is as it was.
        const QByteArray saved = savedByWindow(s.m.w);
        QVERIFY2(packageProblem(saved).isEmpty(), note("the saved file has a problem"));
        checkCommentsOnce(saved, count, true, label);
        auto reopened = open(saved);
        QVERIFY2(reopened && plain(*reopened) == marked && commentSummary(*reopened) == list, note("reopened: text or comments"));
        QVector<Revision::Kind> kinds;
        for (const Revision &r : revisionsIn(reopened->story())) kinds.push_back(r.kind);
        QVERIFY2(kinds == done, note("reopened: the marks"));
        QVERIFY2(documentXml(reopened->toDocx()) == documentXml(saved), note("saved again: not the same file"));
        // Accept and Reject, in the file opened again and in the window: the text and the comments are all there, the comment at the new place after Accept and at the old one after Reject.
        auto kept = open(saved);
        acceptAll(*kept);
        QVERIFY2(plain(*kept) == moved && commentSummary(*kept) == list, note("accepted: text or comments"));
        const QByteArray keptFile = kept->toDocx();
        checkCommentsOnce(keptFile, count, false, label);
        QVERIFY2(placeOf(keptFile, "H0", "H2") == (up ? 0 : 2), note("accepted: the comment is not at the new place"));
        auto back = open(saved);
        rejectAll(*back);
        QVERIFY2(plain(*back) == texts && commentSummary(*back) == list, note("rejected: text or comments"));
        const QByteArray backFile = back->toDocx();
        checkCommentsOnce(backFile, count, false, label);
        QVERIFY2(placeOf(backFile, "B0", "H2") == 1, note("rejected: the comment is not at the old place"));
        QVERIFY2(acceptAll(*s.m.doc) > 0 && plain(*s.m.doc) == moved && commentSummary(*s.m.doc) == list, note("accepted in the window: text or comments"));
        SectionWindow r(package, SectionWindow::Package());
        r.command("H1", up);
        QVERIFY2(rejectAll(*r.m.doc) > 0 && plain(*r.m.doc) == texts && commentSummary(*r.m.doc) == list, note("rejected in the window: text or comments"));
        // An .odt saves the move as already made, with the comments of the text where it went.
        SectionWindow o(package, SectionWindow::Package());
        o.command("H1", up);
        QString err;
        const QByteArray odt = o.m.doc->toOdt(&err);
        QVERIFY2(!odt.isEmpty(), qPrintable(err));
        auto odtKept = WriteDoc::fromOdt(odt, &err), odtBack = WriteDoc::fromOdt(odt, &err);
        QVERIFY2(odtKept && odtBack, note("the .odt does not open"));
        acceptAll(*odtKept);
        rejectAll(*odtBack);
        auto words = [&](WriteDoc &d) {
            QStringList t = plain(d);
            t.removeAll(QString());
            return t;
        };
        QVERIFY2(words(*odtKept) == moved && words(*odtBack) == moved, note("the .odt settles to other words"));   // (the move is saved as already made: Reject has nothing to take back)
        // (An .odt holds a comment once, in the new place, which Reject takes out with the text put there: only Accept keeps it.)
        auto said = [](WriteDoc &d) {
            QStringList t;
            for (const Comment &c : comments(d)) t << c.text;
            t.sort();
            return t;
        };
        QVERIFY2(said(*odtKept) == said(*s.m.doc) && said(*odtKept).size() == list.size(), qPrintable(note("the .odt accepted: the comments") + said(*odtKept).join(QLatin1Char('|'))));
    }
    void aMovedSectionWithOneCommentIsOneTrackedMoveUp() { checkMovedSectionWithComments(1, true); }
    void aMovedSectionWithOneCommentIsOneTrackedMoveDown() { checkMovedSectionWithComments(1, false); }
    void aMovedSectionWithTwoCommentsIsOneTrackedMoveUp() { checkMovedSectionWithComments(2, true); }
    void aMovedSectionWithTwoCommentsIsOneTrackedMoveDown() { checkMovedSectionWithComments(2, false); }
    void aMovedSectionWithTwoCommentsInOneParagraphIsOneTrackedMove() { checkMovedSectionWithComments(3, true); checkMovedSectionWithComments(3, false); }
    // The comments of a document as "text [covered words] @paragraph number", in order of place (the Id an .odt gives them may differ).
    static QStringList commentsByPlace(WriteDoc &doc)
    {
        QStringList out;
        const QString all = doc.story()->toPlainText();
        for (const Comment &c : comments(doc)) {
            QString covered = c.from >= 0 && c.to >= c.from ? all.mid(c.from, c.to - c.from) : QString();
            covered.remove(QChar::ObjectReplacementCharacter);
            out << QStringLiteral("%1 [%2] @%3").arg(c.text, covered).arg(doc.story()->findBlock(c.from).blockNumber());
        }
        return out;
    }
    // The comments with the paragraph number left off.
    static QStringList commentsWithoutPlace(WriteDoc &doc)
    {
        QStringList out;
        for (const QString &c : commentsByPlace(doc)) out << c.left(c.lastIndexOf(QLatin1Char('@')));
        return out;
    }
    // A moved section with comments, saved as an .odt (which has no old place for a comment): the move is saved as already made, the comments are all there after Reject All and Accept All, and the open
    // document keeps its tracked move.
    void checkMovedSectionWithCommentsInAnOdt(int count, bool up)
    {
        const QString label = QStringLiteral("%1 comment(s), %2").arg(count).arg(up ? "up" : "down");
        auto note = [&](const char *what) { return (label + QStringLiteral(": ") + QLatin1String(what)).toLocal8Bit(); };   // (the bytes themselves: a pointer into a temporary would be read after it is gone)
        SectionWindow start(commentedDocx(count), SectionWindow::Package());
        const QStringList before = commentsWithoutPlace(*start.m.doc);
        const QStringList texts = bodyTexts(*start.m.doc);
        SectionWindow o(commentedDocx(count), SectionWindow::Package());
        o.command("H1", up);
        QVERIFY2(o.signals == 0 && o.m.count(Revision::MovedFrom) > 0, note("not recorded as a move"));
        const int halves = o.m.count(Revision::MovedFrom) + o.m.count(Revision::MovedTo);
        QString err;
        QStringList told;
        const QByteArray odt = o.m.doc->toOdt(&err, &told);
        QVERIFY2(!odt.isEmpty(), qPrintable(err));
        QVERIFY2(told.filter(QStringLiteral("tracked moves of text that holds comments")).size() == 1, note("the person is not told"));
        // The open document is as it was: its tracked move, and a .docx with it.
        QVERIFY2(o.m.count(Revision::MovedFrom) + o.m.count(Revision::MovedTo) == halves && documentXml(o.m.doc->toDocx()).contains("<w:moveFromRangeStart"), note("the open document lost its move"));
        auto reopened = WriteDoc::fromOdt(odt, &err);
        QVERIFY2(reopened, note("the .odt does not open"));
        QVERIFY2(revisionCount(reopened->story()) == 0, note("the move is still a tracked change"));
        QVERIFY2(commentsWithoutPlace(*reopened) == before, note("the comments differ"));
        auto kept = WriteDoc::fromOdt(odt, &err), back = WriteDoc::fromOdt(odt, &err);
        acceptAll(*kept);
        rejectAll(*back);
        QVERIFY2(commentsWithoutPlace(*kept) == before && commentsWithoutPlace(*back) == before, note("Accept All or Reject All lost a comment"));
        QVERIFY2(bodyTexts(*kept) == bodyTexts(*reopened) && bodyTexts(*back) == bodyTexts(*reopened) && bodyTexts(*reopened) != texts, note("the words"));
    }
    void aMovedSectionWithCommentsSavedAsAnOdtIsSavedAsAlreadyMoved()
    {
        for (int count : {1, 2, 3})
            for (bool up : {true, false}) checkMovedSectionWithCommentsInAnOdt(count, up);
    }
    // One move that holds a comment and one ordinary move: the ordinary one is still tracked in the .odt.
    void anOrdinaryMoveStaysTrackedInAnOdtBesideAMoveWithAComment()
    {
        SectionWindow s(commentedDocx(1), SectionWindow::Package());
        s.command("H1", true);
        s.command("H3", true);
        QVERIFY2(s.signals == 0, "the second move was not recorded");
        QString err;
        auto reopened = WriteDoc::fromOdt(s.m.doc->toOdt(&err), &err);
        QVERIFY2(reopened, qPrintable(err));
        QVERIFY2(revisionCount(reopened->story()) > 0, "the ordinary move is no longer tracked");
        auto back = WriteDoc::fromOdt(s.m.doc->toOdt(&err), &err);
        rejectAll(*back);
        QStringList words = bodyTexts(*back);
        for (QString &w : words) w.remove(QChar::ObjectReplacementCharacter);
        words.removeAll(QString());
        // (H1's section stays where the comment move put it; H3's goes back below H2's.)
        QCOMPARE(words.mid(0, 2), (QStringList{QStringLiteral("H1"), QStringLiteral("B1a")}));
        QCOMPARE(words.mid(words.size() - 4), (QStringList{QStringLiteral("H2"), QStringLiteral("B2"), QStringLiteral("H3"), QStringLiteral("B3")}));
        QCOMPARE(commentsWithoutPlace(*back).size(), 1);
    }
    // ---------------------------------------------------------------- review of the move with comments: threads, a resolved comment, a comment on the heading, two moves in a row
    // Every comment as "id parent done text [covered words] @paragraph", in order of Id.
    static QStringList commentFacts(WriteDoc &doc)
    {
        QStringList out;
        const QString all = doc.story()->toPlainText();
        for (const Comment &c : comments(doc)) {
            QString covered = c.from >= 0 && c.to >= c.from ? all.mid(c.from, c.to - c.from) : QString();
            covered.remove(QChar::ObjectReplacementCharacter);
            out << QStringLiteral("%1 %2 %3 %4 [%5] @%6").arg(c.id).arg(c.parent).arg(c.done).arg(c.text, covered).arg(doc.story()->findBlock(c.from).blockNumber());
        }
        return out;
    }
    // Facts without the paragraph number.
    static QStringList withoutPlace(const QStringList &facts)
    {
        QStringList out;
        for (const QString &f : facts) out << f.left(f.lastIndexOf(QLatin1Char('@')));
        return out;
    }
    static QByteArray threadedDocx()
    {
        auto head = [](const QByteArray &content) { return para(content, "<w:outlineLvl w:val=\"0\"/>"); };
        // H0; H1 (a comment on the heading); a comment with a reply on the same words; a resolved comment; H2; H3 with a comment
        const QByteArray twice = "<w:commentRangeStart w:id=\"3\"/><w:commentRangeStart w:id=\"4\"/>" + run("alpha") + "<w:commentRangeEnd w:id=\"3\"/><w:r><w:commentReference w:id=\"3\"/></w:r><w:commentRangeEnd w:id=\"4\"/><w:r><w:commentReference w:id=\"4\"/></w:r>";
        const QByteArray body = head(run("H0")) + para(run("B0")) + head(commented(2, "Head one")) + para(run("x ") + twice + run(" y")) + para(commented(5, "settled")) + head(run("H2")) + para(run("B2")) + head(run("H3")) + para(run("z ") + commented(6, "last"));
        const QByteArray list = commentElement(2, "Ann", "TITLE", "0000000A") + commentElement(3, "Ann", "ASK", "0000000B") + commentElement(4, "Bo", "ANSWER", "0000000C") + commentElement(5, "Ann", "DONE", "0000000D") + commentElement(6, "Cy", "LAST", "0000000E");
        const QByteArray ext = "<w15:commentEx w15:paraId=\"0000000A\" w15:done=\"0\"/><w15:commentEx w15:paraId=\"0000000B\" w15:done=\"0\"/><w15:commentEx w15:paraId=\"0000000C\" w15:paraIdParent=\"0000000B\" w15:done=\"0\"/>"
                               "<w15:commentEx w15:paraId=\"0000000D\" w15:done=\"1\"/><w15:commentEx w15:paraId=\"0000000E\" w15:done=\"0\"/>";
        return makeDocxWithComments(body, list, ext);
    }
    // Each comment's three marks once in the file, and each comment once in the parts that name it.
    static void checkThreadsOnce(const QByteArray &zip, const QString &label)
    {
        const QByteArray x = documentXml(zip);
        for (int id = 2; id <= 6; ++id) {
            const QByteArray n = QByteArray::number(id);
            QVERIFY2(count_(x, "<w:commentRangeStart w:id=\"" + n + "\"/>") == 1 && count_(x, "<w:commentRangeEnd w:id=\"" + n + "\"/>") == 1 && count_(x, "<w:commentReference w:id=\"" + n + "\"/>") == 1, qPrintable(label + QStringLiteral(": comment %1 is not in the file once").arg(id)));
        }
        const QByteArray ext = partOf(zip, "/word/commentsExtended.xml");
        QVERIFY2(count_(ext, "<w15:commentEx ") == 5 && count_(ext, "w15:done=\"1\"") == 1 && count_(ext, "w15:paraIdParent=") == 1, qPrintable(label + QStringLiteral(": the extensions")));
        QVERIFY2(count_(partOf(zip, "/word/comments.xml"), "<w:comment ") == 5, qPrintable(label + QStringLiteral(": the comments part")));
    }
    void aMovedSectionWithAThreadAResolvedCommentAndAHeadingCommentLosesNone()
    {
        for (bool up : {true, false}) {
            const QString label = up ? "up" : "down";
            auto note = [&](const char *what) { return (label + QStringLiteral(": ") + QLatin1String(what)).toLocal8Bit(); };   // (the bytes themselves: a pointer into a temporary would be read after it is gone)
            const QByteArray package = threadedDocx();
            SectionWindow s(package, SectionWindow::Package());
            const QStringList start = commentFacts(*s.m.doc);
            QVERIFY2(start.size() == 5, note("not read"));
            const QStringList startBodies = bodyTexts(*s.m.doc);
            s.command(up ? "Head one" : "Head one", up);
            QVERIFY2(s.signals == 0 && s.m.count(Revision::MovedFrom) > 0, note("not recorded"));
            const QStringList marked = bodyTexts(*s.m.doc);
            QVERIFY2(withoutPlace(commentFacts(*s.m.doc)) == withoutPlace(start), note("moved: the comments"));
            QVERIFY2(s.m.doc->undo() && commentFacts(*s.m.doc) == start && bodyTexts(*s.m.doc) == startBodies, note("undo"));
            QVERIFY2(s.m.doc->redo() && bodyTexts(*s.m.doc) == marked && withoutPlace(commentFacts(*s.m.doc)) == withoutPlace(start), note("redo"));
            const QByteArray saved = savedByWindow(s.m.w);
            QVERIFY2(packageProblem(saved).isEmpty(), note("saved file"));
            checkThreadsOnce(saved, label);
            auto again = open(saved);
            QVERIFY2(again && bodyTexts(*again) == marked && commentFacts(*again) == commentFacts(*s.m.doc), note("reopened"));
            QVERIFY2(documentXml(again->toDocx()) == documentXml(saved), note("saved again differs"));
            auto kept = open(saved), back = open(saved);
            acceptAll(*kept);
            rejectAll(*back);
            QVERIFY2(withoutPlace(commentFacts(*kept)) == withoutPlace(start) && commentFacts(*back) == start, note("accept or reject of the reopened file"));
            checkThreadsOnce(kept->toDocx(), label + QStringLiteral(" accepted"));
            checkThreadsOnce(back->toDocx(), label + QStringLiteral(" rejected"));
            QVERIFY2(bodyTexts(*back) == startBodies, note("rejected text"));
            QVERIFY2(rejectAll(*s.m.doc) > 0 && commentFacts(*s.m.doc) == start && bodyTexts(*s.m.doc) == startBodies, note("rejected in the window"));
            SectionWindow t(package, SectionWindow::Package());
            t.command("Head one", up);
            QVERIFY2(acceptAll(*t.m.doc) > 0 && withoutPlace(commentFacts(*t.m.doc)) == withoutPlace(start), note("accepted in the window"));
        }
    }
    void twoSectionsMovedOneAfterAnotherLoseNoComment()
    {
        const QByteArray package = threadedDocx();
        SectionWindow s(package, SectionWindow::Package());
        const QStringList start = commentFacts(*s.m.doc);
        const QStringList startBodies = bodyTexts(*s.m.doc);
        s.command("Head one", true);
        s.command("H3", true);
        QVERIFY2(s.signals == 0, "the second move was not recorded");
        const QStringList marked = bodyTexts(*s.m.doc);
        QVERIFY(withoutPlace(commentFacts(*s.m.doc)) == withoutPlace(start));
        const QByteArray saved = savedByWindow(s.m.w);
        checkThreadsOnce(saved, QStringLiteral("two moves"));
        auto again = open(saved);
        QVERIFY(again && bodyTexts(*again) == marked && commentFacts(*again) == commentFacts(*s.m.doc));
        auto kept = open(saved), back = open(saved);
        acceptAll(*kept);
        rejectAll(*back);
        QVERIFY(withoutPlace(commentFacts(*kept)) == withoutPlace(start));
        QVERIFY2(commentFacts(*back) == start && bodyTexts(*back) == startBodies, "rejected");
        QVERIFY(s.m.doc->undo() && s.m.doc->undo() && commentFacts(*s.m.doc) == start && bodyTexts(*s.m.doc) == startBodies);
        QVERIFY(s.m.doc->redo() && s.m.doc->redo() && bodyTexts(*s.m.doc) == marked && withoutPlace(commentFacts(*s.m.doc)) == withoutPlace(start));
        QVERIFY(rejectAll(*s.m.doc) > 0 && commentFacts(*s.m.doc) == start && bodyTexts(*s.m.doc) == startBodies);
    }
    // A section moved a second time: over a neighbor that has a change, and down over its own old place; Undo takes both moves back.
    void aSecondMoveOverAChangedNeighborOrItsOwnOldPlaceKeepsEveryComment()
    {
        for (int way = 0; way < 2; ++way) {
            const QString label = way == 0 ? "changed neighbor" : "own old place";
            auto note = [&](const char *what) { return (label + QStringLiteral(": ") + QLatin1String(what)).toLocal8Bit(); };   // (the bytes themselves: a pointer into a temporary would be read after it is gone)
            SectionWindow s(threadedDocx(), SectionWindow::Package());
            const QStringList start = commentFacts(*s.m.doc);
            const QStringList startBodies = bodyTexts(*s.m.doc);
            if (way == 0) {
                // The first move: "Head one" up over H0's section; then a tracked edit in H0's section, which the new place now has below it.
                s.command("Head one", true);
                QTextCursor c(s.m.doc->story());
                c.setPosition(headingPosition(*s.m.doc, QStringLiteral("H0")));
                c.movePosition(QTextCursor::NextBlock);
                c.movePosition(QTextCursor::EndOfBlock);
                insertText(*s.m.doc, c, QStringLiteral(" new"));
                const QStringList before = bodyTexts(*s.m.doc);
                s.command("Head one", false);   // down over the neighbor that now has a change
                QVERIFY2(!s.m.doc->story()->toPlainText().isEmpty() && withoutPlace(commentFacts(*s.m.doc)) == withoutPlace(start), note("moved: the comments"));
                Q_UNUSED(before);
            } else {
                s.command("Head one", true);
                s.command("Head one", false);   // the new place down: over H0's section (no change)
                const QStringList mid = bodyTexts(*s.m.doc);
                s.again(false);                 // and again: over its own old place
                QVERIFY2(withoutPlace(commentFacts(*s.m.doc)) == withoutPlace(start), note("moved: the comments"));
                Q_UNUSED(mid);
            }
            const QByteArray saved = savedByWindow(s.m.w);
            QVERIFY2(packageProblem(saved).isEmpty(), note("the saved file"));
            checkThreadsOnce(saved, label);
            auto back = open(saved), kept = open(saved);
            rejectAll(*back);
            acceptAll(*kept);
            QVERIFY2(withoutPlace(commentFacts(*back)) == withoutPlace(start), note("rejected: the comments"));
            QVERIFY2(withoutPlace(commentFacts(*kept)) == withoutPlace(start), note("accepted: the comments"));
            int steps = 0;
            while (steps < 20 && s.m.doc->undo()) ++steps;
            QVERIFY2(commentFacts(*s.m.doc) == start && bodyTexts(*s.m.doc) == startBodies, note("undone across both moves"));
        }
    }
    // A file from elsewhere with a tracked move: the comments inside are read as the file has them (the marks of a comment are copied to the old place only for a comment that is in the new place alone, and only when the two places are the same length).
    static QByteArray movedBody(int comments, bool commentsInOld, bool sameId, bool shortOld)
    {
        QByteArray fresh, old;
        for (int i = 0; i < comments; ++i) {
            const QByteArray w = "w" + QByteArray::number(i) + " ";
            fresh += "<w:commentRangeStart w:id=\"" + QByteArray::number(10 + i) + "\"/><w:r><w:t>" + w + "</w:t></w:r><w:commentRangeEnd w:id=\"" + QByteArray::number(10 + i) + "\"/><w:r><w:commentReference w:id=\"" + QByteArray::number(10 + i) + "\"/></w:r>";
            const int id = sameId ? 10 + i : 5000 + i;
            old += commentsInOld ? "<w:commentRangeStart w:id=\"" + QByteArray::number(id) + "\"/><w:r><w:delText>" + w + "</w:delText></w:r><w:commentRangeEnd w:id=\"" + QByteArray::number(id) + "\"/><w:r><w:commentReference w:id=\"" + QByteArray::number(id) + "\"/></w:r>"
                                : "<w:r><w:delText>" + (shortOld ? QByteArray("w") : w) + "</w:delText></w:r>";
        }
        return para("<w:moveFromRangeStart w:id=\"1\" w:name=\"mv\"/><w:moveFrom" + rev(2) + ">" + old + "</w:moveFrom><w:moveFromRangeEnd w:id=\"1\"/>") + para(run("middle")) +
               para("<w:moveToRangeStart w:id=\"3\" w:name=\"mv\"/><w:moveTo" + rev(4) + ">" + fresh + "</w:moveTo><w:moveToRangeEnd w:id=\"3\"/>");
    }
    static QByteArray movedComments(int comments, bool commentsInOld, bool sameId)
    {
        QByteArray list;
        for (int i = 0; i < comments; ++i) {
            list += commentElement(10 + i, "Ann", "N", "00000001");
            if (commentsInOld && !sameId) list += commentElement(5000 + i, "Ann", "O", "00000002");
        }
        return list;
    }
    void aFileWithATrackedMoveAndCommentsInItIsReadAsItIs()
    {
        struct Case { int count; bool inOld, sameId, shortOld; int want; const char *label; };
        const Case cases[] = {{2, false, false, false, 2, "comments in the new place only: marks copied, one list entry each"},
                              {2, true, false, false, 4, "a comment in each place: both stay"},
                              {2, true, true, false, 2, "the same Id in both places: one comment"},
                              {2, false, false, true, 2, "places of other lengths: not copied, the comments are still there"}};
        for (const Case &c : cases) {
            const QByteArray package = makeDocxWithComments(movedBody(c.count, c.inOld, c.sameId, c.shortOld), movedComments(c.count, c.inOld, c.sameId));
            QString err;
            auto doc = WriteDoc::fromDocx(package, &err);
            QVERIFY2(doc, c.label);
            QVERIFY2(int(comments(*doc).size()) == c.want, c.label);
            const QByteArray saved = doc->toDocx();
            QVERIFY2(packageProblem(saved).isEmpty(), c.label);
            auto again = open(saved);
            QVERIFY2(again && int(comments(*again).size()) == c.want && bodyTexts(*again) == bodyTexts(*doc), c.label);
            const QByteArray x = documentXml(saved);
            for (int i = 0; i < c.count; ++i) QVERIFY2(count_(x, "<w:commentRangeStart w:id=\"" + QByteArray::number(10 + i) + "\"/>") == 1, c.label);
        }
    }
    // A file with no move at all that uses one comment Id twice saves as before: the first pair stays, the second one's range marks are left out (its reference stays).
    void aCommentIdUsedTwiceWithNoMoveKeepsTheFirstPair()
    {
        auto doc = open(makeDocxWithComments(para(commented(2, "first")) + para(commented(2, "second")), commentElement(2, "Ann", "N", "00000001")));
        QVERIFY(doc);
        const QByteArray x = documentXml(doc->toDocx());
        QCOMPARE(count_(x, "<w:commentRangeStart w:id=\"2\"/>"), 1);
        QCOMPARE(count_(x, "<w:commentRangeEnd w:id=\"2\"/>"), 1);
        QVERIFY(x.indexOf("<w:commentRangeStart w:id=\"2\"/>") < x.indexOf(">first</w:t>"));
        QVERIFY(x.indexOf("<w:commentRangeEnd w:id=\"2\"/>") < x.indexOf(">second</w:t>"));
    }
    // A file with thousands of comments in the new place of a move opens whole, and the old place gets each one's marks once; one with the places of other lengths stays as it is.
    void aFileWithThousandsOfCommentsInAMoveIsBounded()
    {
        const int n = 4000;
        QString err;
        auto doc = WriteDoc::fromDocx(makeDocxWithComments(movedBody(n, false, false, false), movedComments(n, false, false)), &err);
        QVERIFY2(doc, qPrintable(err));
        QCOMPARE(int(comments(*doc).size()), n);
        const QString all = doc->story()->toPlainText();
        QVERIFY2(all.count(QStringLiteral("w3999")) == 2, qPrintable(QStringLiteral("%1 in %2 characters").arg(all.count(QStringLiteral("w3999"))).arg(all.size())));   // (both places show: the old one by its deleted words)
        const QByteArray saved = doc->toDocx();
        QCOMPARE(count_(documentXml(saved), "<w:commentRangeStart "), n);
        QCOMPARE(count_(documentXml(saved), "<w:commentReference "), n);
        auto odd = WriteDoc::fromDocx(makeDocxWithComments(movedBody(n, false, false, true), movedComments(n, false, false)), &err);
        QVERIFY2(odd, qPrintable(err));
        QCOMPARE(int(comments(*odd).size()), n);
    }
    // ---------------------------------------------------------------- a section moved again while its first move is still marked
    void aSectionMovedAgainWhileItsFirstMoveIsMarkedIsOneMove()
    {
        struct Case {
            const char *heading;
            bool up;
            QStringList accepted;
        };
        const Case cases[] = {{"H2", true, {"H2", "B2", "H0", "B0", "H1", "B1", "H3", "B3"}}, {"H0", false, {"H1", "B1", "H2", "B2", "H0", "B0", "H3", "B3"}}};
        for (const Case &c : cases) {
            const QString label = QStringLiteral("%1 %2 twice").arg(QLatin1String(c.heading), c.up ? "up" : "down");
            auto note = [&](const char *what) { return (label + QStringLiteral(": ") + QLatin1String(what)).toLocal8Bit(); };   // (the bytes themselves: a pointer into a temporary would be read after it is gone)
            SectionWindow s(fourSectionsBody());
            const QStringList before = bodyTexts(*s.m.doc);
            s.command(c.heading, c.up);
            QVERIFY2(s.signals == 0 && s.m.count(Revision::MovedFrom) > 0, note("the first move"));
            const int halves = s.m.count(Revision::MovedFrom) + s.m.count(Revision::MovedTo);
            s.again(c.up);
            QVERIFY2(s.signals == 0, note("not recorded: the notice was given"));
            QVERIFY2(s.m.w.statusBar()->currentMessage() != untrackedNoticeText(), note("the notice is on the status bar"));
            QVERIFY2(s.m.count(Revision::MovedFrom) + s.m.count(Revision::MovedTo) == halves && s.m.count(Revision::Deletion) + s.m.count(Revision::Insertion) == 0, note("not still one move"));
            const QStringList &accepted = c.accepted;
            const QByteArray saved = savedByWindow(s.m.w);
            QVERIFY2(packageProblem(saved).isEmpty(), note("the saved file has a problem"));
            auto kept = open(saved);
            acceptAll(*kept);
            QVERIFY2(bodyTexts(*kept) == accepted && revisionCount(kept->story()) == 0, note("accepted text"));
            auto back = open(saved);
            rejectAll(*back);
            QVERIFY2(bodyTexts(*back) == before && revisionCount(back->story()) == 0, note("rejected text"));
            QVERIFY2(s.m.doc->undo() && s.m.doc->undo() && bodyTexts(*s.m.doc) == before && revisionCount(s.m.doc->story()) == 0, note("two undos take it all back"));
            QVERIFY2(s.m.doc->redo() && s.m.doc->redo(), note("two redos"));
            QVERIFY2(rejectAll(*s.m.doc) > 0 && bodyTexts(*s.m.doc) == before, note("rejected text in the window"));
        }
    }
    // A comment that starts in the section and ends outside it: the section does not move (it says so), and nothing is lost.
    void aSectionWithHalfACommentRangeStaysWhereItIs()
    {
        auto head = [](const char *t) { return para(run(t), "<w:outlineLvl w:val=\"0\"/>"); };
        const QByteArray body = head("H0") + para(run("B0")) + head("H1") + para("<w:commentRangeStart w:id=\"2\"/>" + run("B1")) + head("H2") + para(run("B2 ") + "<w:commentRangeEnd w:id=\"2\"/><w:r><w:commentReference w:id=\"2\"/></w:r>");
        SectionWindow s(makeDocxWithComments(body, commentElement(2, "Ann", "FIRSTWORDS", "10000001")), SectionWindow::Package());
        const QStringList before = bodyTexts(*s.m.doc), list = commentSummary(*s.m.doc);
        s.command("H1", true);
        QVERIFY(bodyTexts(*s.m.doc) == before && commentSummary(*s.m.doc) == list && s.m.count(Revision::MovedFrom) == 0 && s.m.count(Revision::Deletion) + s.m.count(Revision::Insertion) == 0);
    }

    // ---------------------------------------------------------------- the paragraphs that end the document: which look each keeps
    // The look of each paragraph of a saved document (its words, style, alignment, and list), as text, in order.
    static QStringList looksOf(WriteDoc &doc)
    {
        static const QRegularExpression words(QStringLiteral("<w:t[^>]*>([^<]*)</w:t>")), style(QStringLiteral("<w:pStyle w:val=\"([^\"]*)\"")), align(QStringLiteral("<w:jc w:val=\"([^\"]*)\""));
        QStringList out;
        for (const QString &p : savedParagraphs(doc))
            out << words.match(p).captured(1) + QLatin1Char('|') + style.match(p).captured(1) + QLatin1Char('|') + align.match(p).captured(1) + QLatin1Char('|') + listOf(p);
        return out;
    }
    static QByteArray lookBody()
    {
        return para(run("P0 words")) + para(run("P1 words")) +
               para(run("P2 words"), "<w:pStyle w:val=\"Fancy\"/>" + numPr(1, 0) + "<w:jc w:val=\"center\"/>") +   // (the one before the cut: styled, in a list, centered)
               para(run("P3 words"), "<w:pStyle w:val=\"Other\"/><w:jc w:val=\"right\"/>") +
               para(run("P4 words"), "<w:pStyle w:val=\"Other\"/>" + numPr(2, 0) + "<w:jc w:val=\"both\"/>");
    }
    static QByteArray lookDocx()
    {
        return makeDocxNumbered(lookBody(), "<w:style w:type=\"paragraph\" w:styleId=\"Fancy\"><w:name w:val=\"Fancy\"/><w:pPr><w:spacing w:before=\"120\"/></w:pPr></w:style>"
                                            "<w:style w:type=\"paragraph\" w:styleId=\"Other\"><w:name w:val=\"Other\"/><w:pPr><w:spacing w:after=\"240\"/></w:pPr></w:style>");
    }
    // The paragraph before the paragraphs that are cut from the end, and each of those, keep their own style, alignment, and list, when the cut is accepted, rejected, and saved and opened again.
    void paragraphsCutFromTheEndOfTheDocumentKeepTheirStyleAlignmentAndList()
    {
        QStringList original;
        {
            auto plain = open(lookDocx());
            original = looksOf(*plain);
        }
        QCOMPARE(int(original.size()), 5);
        QVERIFY2(original.at(2).contains(QStringLiteral("Fancy|center|1/0")) && original.at(3).contains(QStringLiteral("Other|right|-")) && original.at(4).contains(QStringLiteral("Other|both|2/0")), qPrintable(original.join(QLatin1Char(','))));
        QStringList moved = {original.at(0), original.at(3), original.at(4), original.at(1), original.at(2)};
        for (int way = 0; way < 4; ++way) {   // accept, reject, in the window; accept, reject, in the file opened again
            MoveWindow m(lookDocx());
            m.cutToEndAndPasteBefore(3, 1);
            QVERIFY2(m.count(Revision::MovedTo) == 2, qPrintable(QString::number(m.kinds().size()) + QStringLiteral(" changes, kinds ") + [&] { QStringList k; for (auto x : m.kinds()) k << QString::number(int(x)); return k.join(QLatin1Char(',')); }()));
            const bool accept = way % 2 == 0;
            std::unique_ptr<WriteDoc> reopened;
            WriteDoc *doc = m.doc;
            if (way >= 2) {
                reopened = open(savedByWindow(m.w));
                QVERIFY(reopened);
                doc = reopened.get();
            }
            QVERIFY((accept ? acceptAll(*doc) : rejectAll(*doc)) > 0);
            const QStringList got = looksOf(*doc);
            QVERIFY2(got == (accept ? moved : original), qPrintable(QStringLiteral("way %1: ").arg(way) + got.join(QLatin1Char(',')) + QStringLiteral(" instead of ") + (accept ? moved : original).join(QLatin1Char(','))));
        }
    }

    // The mark of the paragraph before a cut that ends the document goes with the cut. Where that mark is another person's change already, Reject All and Accept All give what they give when the
    // same words are deleted with Track Changes on and no move is recorded: the move adds nothing to what the deletion does with that change.
    void aCutFromTheEndWhoseFormerParagraphMarkHoldsAChangeIsSettledAsAPlainDeletionIs()
    {
        auto plainDelete = [](const QByteArray &body, int firstBlock, bool accept) {
            MoveWindow d(makeDocx(body));
            QTextCursor c(d.doc->story());
            c.setPosition(d.start(firstBlock) - 1);
            c.setPosition(d.doc->story()->characterCount() - 1, QTextCursor::KeepAnchor);
            d.w.view()->setCursor(c);
            QTest::keyClick(d.w.view(), Qt::Key_Delete);
            auto settled = open(savedByWindow(d.w));
            if (accept) acceptAll(*settled);
            else rejectAll(*settled);
            return bodyTexts(*settled);
        };
        {   // Cut and paste.
            const QByteArray body = para(run("P0 words")) + para(run("P1 words")) + para(run("P2 words"), "<w:rPr><w:ins" + rev(5) + "/></w:rPr>") + para(run("P3 words")) + para(run("P4 words"));
            MoveWindow m(makeDocx(body));
            m.cutToEndAndPasteBefore(3, 1);
            QCOMPARE(m.count(Revision::MovedTo), 2);
            const QByteArray saved = savedByWindow(m.w);
            auto back = open(saved);
            rejectAll(*back);
            QCOMPARE(bodyTexts(*back), plainDelete(body, 3, false));
            auto kept = open(saved);
            acceptAll(*kept);
            QCOMPARE(bodyTexts(*kept), QStringList({"P0 words", "P3 words", "P4 words", "P1 words", "P2 words"}));
        }
        {   // The last section moved up.
            const QByteArray sections = para(run("H0"), "<w:outlineLvl w:val=\"0\"/>") + para(run("B0")) + para(run("B0b"), "<w:rPr><w:ins" + rev(5) + "/></w:rPr>") + para(run("H1"), "<w:outlineLvl w:val=\"0\"/>") + para(run("B1"));
            SectionWindow s(sections);
            s.command("H1", true);
            QCOMPARE(s.m.count(Revision::MovedTo), 2);
            const QByteArray saved = savedByWindow(s.m.w);
            auto back = open(saved);
            rejectAll(*back);
            QCOMPARE(bodyTexts(*back), plainDelete(sections, 3, false));
            auto kept = open(saved);
            acceptAll(*kept);
            QCOMPARE(bodyTexts(*kept), QStringList({"H1", "B1", "H0", "B0", "B0b"}));
        }
    }

    // The words of a cut that ends the document, pasted in the middle of a paragraph or in another document, make the same paragraphs as the same cut with Track Changes off: the copy has no paragraph break
    // that the untracked cut has not (the spaces that smart cut and paste adds are not what is looked at).
    void aCutFromTheEndOfTheDocumentPastedInTheMiddleOfAParagraphAddsNoParagraphBreak()
    {
        auto withoutTrailingBlank = [](QStringList texts) {   // (and without the spaces that smart cut and paste adds, which are not what is looked at here)
            if (!texts.isEmpty() && texts.last().isEmpty()) texts.removeLast();
            for (QString &t : texts) t.remove(QLatin1Char(' '));
            return texts;
        };
        auto pasteInTheMiddle = [&](bool tracking, QStringList *texts) {
            MoveWindow m(5, tracking);
            m.selectToEnd(3);
            QTRY_VERIFY(m.w.act("edit.cut")->isEnabled());
            m.w.act("edit.cut")->trigger();
            QTextCursor mid(m.doc->story());
            mid.setPosition(m.start(1) + 2);
            m.w.view()->setCursor(mid);
            m.w.act("edit.paste")->trigger();
            QCOMPARE(m.count(Revision::MovedFrom) + m.count(Revision::MovedTo), 0);
            if (tracking) acceptAll(*m.doc);
            *texts = withoutTrailingBlank(bodyTexts(*m.doc));
        };
        QStringList off, on;
        pasteInTheMiddle(false, &off);
        pasteInTheMiddle(true, &on);
        QVERIFY2(on == off, qPrintable(on.join(QLatin1Char('|')) + QStringLiteral(" instead of ") + off.join(QLatin1Char('|'))));
    }

    void aCutFromTheEndOfTheDocumentPastedInAnotherDocumentAddsNoParagraphBreak()
    {
        auto pasteInAnotherDocument = [&](bool tracking, QStringList *texts) {
            MoveWindow from(5, tracking), to(3, tracking);
            from.selectToEnd(3);
            QTRY_VERIFY(from.w.act("edit.cut")->isEnabled());
            from.w.act("edit.cut")->trigger();
            QTextCursor mid(to.doc->story());
            mid.setPosition(to.start(1) + 2);
            to.w.view()->setCursor(mid);
            QTRY_VERIFY(to.w.act("edit.paste")->isEnabled());
            to.w.act("edit.paste")->trigger();
            QCOMPARE(to.count(Revision::MovedFrom) + to.count(Revision::MovedTo), 0);
            if (tracking) acceptAll(*to.doc);
            *texts = bodyTexts(*to.doc);
            for (QString &t : *texts) t.remove(QLatin1Char(' '));
        };
        QStringList other, otherOn;
        pasteInAnotherDocument(false, &other);
        pasteInAnotherDocument(true, &otherOn);
        QCOMPARE(int(other.size()), 3 + 1);   // (P3's words and P4's are put into the middle of one paragraph: one more)
        QCOMPARE(otherOn, other);
    }

    // ---------------------------------------------------------------- a recorded move that fails late leaves nothing behind
    // The place the paragraphs go to is the first paragraph of a table: a paste there lands in the cell, so the move can't be recorded, and that is seen after the cut and paste were made.
    static QByteArray beforeATableBody()
    {
        const QByteArray table = "<w:tbl><w:tblPr/><w:tblGrid><w:gridCol w:w=\"4000\"/></w:tblGrid><w:tr><w:tc><w:tcPr><w:tcW w:w=\"4000\" w:type=\"dxa\"/></w:tcPr>" + para(run("T")) + "</w:tc></w:tr></w:tbl>";
        return para(run("A")) + para(run("B")) + para(run("C")) + table + para(run("D"));
    }
    void aRecordedMoveThatFailsLateLeavesTheDocumentAsItWas()
    {
        for (const bool first : {true, false}) {   // (the paragraphs that go are the first of the text, whose mark is kept apart, or are not)
            const QByteArray body = first ? beforeATableBody() : para(run("X")) + beforeATableBody();
            MoveWindow m(makeDocx(body));
            const int a = first ? 0 : 1;   // (the number of the paragraph A)
            const QStringList before = bodyTexts(*m.doc);
            const int changes = revisionCount(m.doc->story());
            const bool hadSteps = m.doc->canUndo();
            bool recorded = true;
            int movedTo = -1;
            QString why;
            // (A goes to between C and the table: before the table's first paragraph.)
            QVERIFY(moveBlocks(*m.doc, m.start(a), m.start(a), m.start(a + 3), &why, &movedTo, &recorded));
            QCOMPARE(recorded, false);
            QCOMPARE(revisionCount(m.doc->story()), 0);   // (no half of the tracked attempt is left in the text)
            QStringList moved = QStringList({"B", "C", "A", "T", "D"});
            if (!first) moved.prepend(QStringLiteral("X"));
            QCOMPARE(bodyTexts(*m.doc), moved);
            // One Undo takes the whole command back, and nothing of the attempt is under it.
            QVERIFY(m.doc->undo());
            QCOMPARE(bodyTexts(*m.doc), before);
            QCOMPARE(revisionCount(m.doc->story()), changes);
            QCOMPARE(m.doc->canUndo(), hadSteps);
        }
    }

    // A person's Redo steps are kept when a move is turned down before anything is done (here: a part that still holds the old place of a recorded move).
    void aSectionMoveThatIsTurnedDownKeepsThePersonsRedoSteps()
    {
        SectionWindow s(fourSectionsBody());
        s.command("H3", true);
        const QStringList moved = bodyTexts(*s.m.doc);
        // The person types, and takes it back: that can be done again.
        QTextCursor c(s.m.doc->story());
        c.setPosition(s.m.start(1));
        s.m.w.view()->setCursor(c);
        QTest::keyClick(s.m.w.view(), Qt::Key_X);
        QVERIFY(s.m.doc->undo());
        QVERIFY(s.m.doc->canRedo());
        // The old place of the move (the last section, whose text is deleted) is asked to move: turned down.
        QTextCursor ghost(s.m.doc->story());
        ghost.setPosition(s.m.doc->story()->lastBlock().previous().position());
        s.m.w.view()->setCursor(ghost);
        s.m.w.statusBar()->clearMessage();
        s.again(true);
        QCOMPARE(bodyTexts(*s.m.doc), moved);
        QVERIFY(!s.m.w.statusBar()->currentMessage().isEmpty());
        QVERIFY(s.m.doc->canRedo());
        QVERIFY(s.m.doc->redo());
        QCOMPARE(bodyTexts(*s.m.doc).at(1), QStringLiteral("xB0"));
    }

    // ---------------------------------------------------------------- the first paragraph of a moved run keeps its own look
    // A heading in a list moved before a plain one, and a plain one moved before a heading in a list: each lands with its own list and alignment (the paste puts the first paragraph in at the start of the
    // paragraph it goes before, which would give it that one's look), recorded as a move, and settled either way.
    void theFirstParagraphOfAMovedSectionKeepsItsOwnListAndAlignment()
    {
        auto head = [](const char *t, const QByteArray &look) { return para(run(t), "<w:outlineLvl w:val=\"0\"/>" + look); };
        struct Case {
            const char *name;
            QByteArray body;
            const char *heading;
            bool recorded;
        };
        const QList<Case> cases = {
            {"a list heading before a plain one", head("H0", "<w:jc w:val=\"center\"/>") + para(run("B0")) + head("H1", numPr(1, 0) + "<w:jc w:val=\"right\"/>") + para(run("B1")), "H1", true},
            {"a plain heading before a list heading", head("H0", numPr(1, 0) + "<w:jc w:val=\"center\"/>") + para(run("B0")) + head("H1", "<w:jc w:val=\"right\"/>") + para(run("B1")), "H1", true},
            {"a list heading before a list heading of another list", head("H0", numPr(1, 0) + "<w:jc w:val=\"center\"/>") + para(run("B0")) + head("H1", numPr(2, 0) + "<w:jc w:val=\"right\"/>") + para(run("B1")), "H1", true},
        };
        for (const Case &c : cases) {
            const QByteArray package = makeDocxNumbered(c.body);
            QMap<QString, QString> own;   // (the look each paragraph has in the file, by its words)
            {
                auto plain = open(package);
                QVERIFY2(plain, c.name);
                for (const QString &look : looksOf(*plain)) own.insert(look.section(QLatin1Char('|'), 0, 0), look);
            }
            for (int way = 0; way < 2; ++way) {   // accepted, rejected
                SectionWindow s(package, SectionWindow::Package());
                s.command(c.heading, true);
                QVERIFY2(c.recorded ? s.signals == 0 && s.m.count(Revision::MovedFrom) > 0 : s.signals == 1 && s.m.count(Revision::MovedFrom) == 0, c.name);
                auto doc = open(savedByWindow(s.m.w));
                QVERIFY2(doc, c.name);
                if (way == 0) acceptAll(*doc);
                else rejectAll(*doc);
                const QStringList got = looksOf(*doc);
                QCOMPARE(int(got.size()), 4);
                for (const QString &look : got)
                    QVERIFY2(look == own.value(look.section(QLatin1Char('|'), 0, 0)), qPrintable(QString::fromLatin1(c.name) + (way == 0 ? " accepted: " : " rejected: ") + got.join(QLatin1Char(','))));
                QVERIFY2((way == 0 || s.m.count(Revision::MovedFrom) == 0) == (got.at(0).startsWith(QStringLiteral("H1"))), c.name);
            }
        }
    }

    // A name that a move already has in the document is not given to a new one (two moves of one name are paired as one).
    void aNewMoveDoesNotTakeTheNameOfAMoveTheDocumentHas()
    {
        // One move made in a document that has one: the names of every move range in the saved text, and the words with every move rejected.
        QStringList before;
        auto moveOnce = [&](const char *oldName, QStringList *rejected) {
            const QByteArray body = para(moveFromOf(oldName, 4, "old")) + para(moveToOf(oldName, 2, "old")) + MoveWindow::bodyOf(5);
            MoveWindow m(makeDocx(body));
            auto untouched = open(makeDocx(body));
            rejectAll(*untouched);
            before = bodyTexts(*untouched);
            m.cutAndPasteBefore(3, 4, 6);   // P1 goes before P4
            const QByteArray saved = savedByWindow(m.w);
            auto again = open(saved);
            rejectAll(*again);
            *rejected = bodyTexts(*again);
            static const QRegularExpression names(QStringLiteral("<w:move(?:From|To)RangeStart[^>]*w:name=\"([^\"]+)\""));
            QStringList all;
            const QString xml = QString::fromUtf8(documentXml(saved));
            for (auto it = names.globalMatch(xml); it.hasNext();) all << it.next().captured(1);
            return all;
        };
        QStringList rejected;
        // The first time, the name the new move takes is learned (the document's own is another one, and its numbers are the same either way).
        QStringList first = moveOnce("old", &rejected);
        first.removeAll(QStringLiteral("old"));
        QCOMPARE(int(first.size()), 2);
        const QString taken = first.at(0);
        QCOMPARE(first.at(1), taken);
        // The second time the document holds a move of that name, and the new move takes another.
        const QStringList second = moveOnce(taken.toUtf8().constData(), &rejected);
        QCOMPARE(int(second.size()), 4);
        QCOMPARE(int(second.count(taken)), 2);
        QCOMPARE(rejected, before);
    }

    // Saved as .odt, which can hold no move: the move is an insertion and a deletion there, and the save names it.
    void aMoveSavedAsOdtIsAnInsertionAndADeletionAndTheSaveSaysSo()
    {
        MoveWindow m;
        const QStringList before = bodyTexts(*m.doc);
        m.cutAndPasteBefore(1, 3, 4);
        QCOMPARE(m.count(Revision::MovedFrom), 2);
        QStringList said;
        m.w.setNotifier([&said](const QString &, const QString &text) { said << text; });
        QTemporaryDir dir;
        const QString path = dir.filePath(QStringLiteral("moved.odt"));
        QVERIFY(m.w.saveTo(path, true));
        m.w.setNotifier([](const QString &, const QString &) {});
        QVERIFY2(said.filter(QStringLiteral("tracked moves of text (saved as a deletion and an insertion)")).size() == 1, qPrintable(said.join(QLatin1Char('|'))));
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        const QByteArray odt = f.readAll();
        f.close();
        QString err;
        auto back = WriteDoc::fromFile(odt, &err);
        QVERIFY2(back, qPrintable(err));
        QVector<Revision::Kind> kinds;
        for (const Revision &r : revisionsIn(back->story())) kinds.push_back(r.kind);
        QVERIFY(kinds.contains(Revision::Insertion));
        QVERIFY(kinds.contains(Revision::Deletion));
        QVERIFY(!kinds.contains(Revision::MovedFrom) && !kinds.contains(Revision::MovedTo));
        auto nonEmpty = [](QStringList texts) {
            texts.removeAll(QString());
            return texts;
        };
        auto accepted = WriteDoc::fromFile(odt, &err);
        acceptAll(*accepted);
        QCOMPARE(nonEmpty(bodyTexts(*accepted)), QStringList({QStringLiteral("P0 words"), QStringLiteral("P3 words"), QStringLiteral("P1 words"), QStringLiteral("P2 words"), QStringLiteral("P4 words")}));
        rejectAll(*back);
        QCOMPARE(nonEmpty(bodyTexts(*back)), before);
    }
};

// (the shared runner, not QTEST_MAIN: it runs part k of n of the test functions for --part k/n, dealt by the weights below, so CI runs this one big class in two parts side by side)
#include "review_weights.inc"
JP_TEST_WEIGHTS(ReviewTests, reviewWeights, 101)
JP_TEST_CLASS(ReviewTests)
#include "tst_write_review.moc"
