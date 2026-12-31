// Tests of libs/office/wml: the tree the word processing parts are read into, and reading and writing a .docx.

#include <QCryptographicHash>
#include <QElapsedTimer>
#include "office/package.h"
#include "../isolatesettings.h"
#include "office/xml.h"
#include "wml/wml.h"
#include "wml/wmlhtml.h"
#include "wml/wmlhtmlread.h"
#include "wml/wmlmath.h"
#include "wml/wmlwrap.h"
#include "core/picturecrop.h"
#include "core/wrapoutline.h"
#include "wml/xmltree.h"

#include "core/fonts.h"

#include <QBuffer>
#include <QDir>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextDocumentFragment>
#include <QTextFragment>
#include <QTextList>
#include <QTextTable>
#include <QMap>
#include <functional>
#include <QMimeData>
#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <QFontDatabase>
#include <QPainterPath>
#include <QRandomGenerator>
#include <QImage>
#include <QTemporaryDir>
#include <QUrl>
#include <QElapsedTimer>
#include <QRegularExpression>
#include <QTest>

using namespace jp::office;
using namespace jp::office::wml;

namespace {

const char kW[] = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"";

QByteArray xmlDoc(const QByteArray &body) { return QByteArray("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\r\n") + body; }

// A package of a document whose body is `body` (the XML inside w:body), with the parts given.
struct Made {
    QByteArray body;
    QByteArray styles, numbering;
    QMap<QString, QByteArray> extra;   // more parts, by name, each related to the document (type: other)
    QByteArray build() const
    {
        PackageWriter w;
        w.addPart(QStringLiteral("/word/document.xml"), xmlDoc(QByteArray("<w:document ") + kW + "><w:body>" + body + "</w:body></w:document>"),
                  QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
        w.addRelationship(QStringLiteral("/"), QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument"), QStringLiteral("/word/document.xml"));
        if (!styles.isEmpty()) {
            w.addPart(QStringLiteral("/word/styles.xml"), xmlDoc(QByteArray("<w:styles ") + kW + ">" + styles + "</w:styles>"),
                      QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"));
            w.addRelationship(QStringLiteral("/word/document.xml"), QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles"), QStringLiteral("/word/styles.xml"));
        }
        if (!numbering.isEmpty()) {
            w.addPart(QStringLiteral("/word/numbering.xml"), xmlDoc(QByteArray("<w:numbering ") + kW + ">" + numbering + "</w:numbering>"),
                      QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.numbering+xml"));
            w.addRelationship(QStringLiteral("/word/document.xml"), QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/numbering"), QStringLiteral("/word/numbering.xml"));
        }
        for (auto it = extra.cbegin(); it != extra.cend(); ++it) {
            w.addPart(it.key(), it.value(), it.key().endsWith(QLatin1String(".png")) ? QStringLiteral("image/png") : QStringLiteral("application/xml"));
            w.addRelationship(QStringLiteral("/word/document.xml"), QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/other"), it.key());
        }
        return w.finish();
    }
};

QByteArray stylesXmlOf(const QByteArray &zip)
{
    Package p;
    p.read(zip);
    return p.part(QStringLiteral("/word/styles.xml"));
}

QByteArray documentXmlOf(const QByteArray &zip)
{
    Package p;
    p.read(zip);
    return p.part(QStringLiteral("/word/document.xml"));
}

int count(const QByteArray &hay, const QByteArray &needle)
{
    int n = 0;
    for (qsizetype at = hay.indexOf(needle); at >= 0; at = hay.indexOf(needle, at + 1)) ++n;
    return n;
}

} // namespace

namespace {
// What a page is made of once the page's parser has read it: its words and how many of each look it has.
struct Look {
    QString text;
    QMap<QString, int> n;
    bool operator==(const Look &o) const { return text == o.text && n == o.n; }
};
Look lookOf(const QString &html)
{
    QTextDocument d;
    d.setUndoRedoEnabled(false);
    d.setHtml(html);
    Look l;
    l.text = d.toPlainText();
    for (QTextBlock b = d.begin(); b.isValid(); b = b.next()) {
        ++l.n[QStringLiteral("blocks")];
        if (b.blockFormat().hasProperty(QTextFormat::LayoutDirection)) ++l.n[QStringLiteral("directed")];
        if (b.blockFormat().layoutDirection() == Qt::RightToLeft) ++l.n[QStringLiteral("right to left")];
        if (b.textList()) ++l.n[QStringLiteral("list items")];
        if (b.blockFormat().alignment() & (Qt::AlignRight | Qt::AlignHCenter)) ++l.n[QStringLiteral("aligned")];
        for (auto it = b.begin(); !it.atEnd(); ++it) {
            const QTextCharFormat c = it.fragment().charFormat();
            if (c.fontWeight() >= QFont::Bold) ++l.n[QStringLiteral("bold")];
            if (c.fontItalic()) ++l.n[QStringLiteral("italic")];
            if (c.fontUnderline()) ++l.n[QStringLiteral("underline")];
            if (c.fontStrikeOut()) ++l.n[QStringLiteral("strike")];
            if (c.foreground().style() != Qt::NoBrush) ++l.n[QStringLiteral("color")];
            if (c.background().style() != Qt::NoBrush) ++l.n[QStringLiteral("text background")];
            if (!c.fontFamilies().toStringList().isEmpty()) ++l.n[QStringLiteral("font family")];
            if (c.fontPointSize() > 0) ++l.n[QStringLiteral("font size")];
            if (c.isAnchor()) ++l.n[QStringLiteral("link")];
            if (c.isImageFormat()) ++l.n[QStringLiteral("picture")];
            if (c.verticalAlignment() != QTextCharFormat::AlignNormal) ++l.n[QStringLiteral("sub or super")];
        }
    }
    std::function<void(QTextFrame *)> walk = [&](QTextFrame *f) {
        for (auto it = f->begin(); !it.atEnd(); ++it) {
            auto *table = qobject_cast<QTextTable *>(it.currentFrame());
            if (!table) continue;
            ++l.n[QStringLiteral("tables")];
            l.n[QStringLiteral("table cells")] += table->rows() * table->columns();
            if (table->format().border() > 0) ++l.n[QStringLiteral("bordered tables")];
            for (int r = 0; r < table->rows(); ++r)
                for (int c = 0; c < table->columns(); ++c) {
                    const QTextTableCell cell = table->cellAt(r, c);
                    if (cell.row() != r || cell.column() != c) continue;
                    if (cell.rowSpan() > 1) ++l.n[QStringLiteral("row spans")];
                    if (cell.columnSpan() > 1) ++l.n[QStringLiteral("column spans")];
                    if (cell.format().background().style() != Qt::NoBrush) ++l.n[QStringLiteral("cell backgrounds")];
                }
            walk(table);
        }
    };
    walk(d.rootFrame());
    return l;
}
QString lookText(const Look &l)
{
    QString s;
    for (auto it = l.n.begin(); it != l.n.end(); ++it) s += it.key() + QLatin1Char('=') + QString::number(it.value()) + QLatin1Char(' ');
    return s;
}
} // namespace

namespace {
// ---- a clipboard table that keeps the look its page gave it (the tests below)
struct LookCell {
    int span = 1;
    QString vMerge, fill, vAlign, jc, text, font, color;
    TableBorder top, left, bottom, right;
    bool bold = false, italic = false, underline = false;
    int size = 0, width = 0;
};
// The cells of the document's first table, in reading order, as the reader gave them.
QVector<LookCell> lookCellsOf(const Document &d, QVector<int> *grid = nullptr)
{
    QVector<LookCell> out;
    for (const Block &b : d.body) {
        if (b.isRaw && b.table && b.table->kind == TableMark::Table && b.role == Inline::Open && grid && grid->isEmpty()) *grid = b.table->grid;
        if (b.isRaw && b.table && b.table->kind == TableMark::Cell && b.role == Inline::Open) {
            LookCell c;
            const TableMark &m = *b.table;
            c.span = m.span, c.vMerge = m.vMerge, c.fill = m.shdFill, c.vAlign = m.vAlign, c.top = m.top, c.left = m.left, c.bottom = m.bottom, c.right = m.right, c.width = m.cellWidth.w;
            out.push_back(c);
        } else if (!b.isRaw && !out.isEmpty()) {
            LookCell &c = out.last();
            if (!b.para.props.jc.isEmpty() && c.jc.isEmpty()) c.jc = b.para.props.jc;
            for (const Inline &in : b.para.content) {
                if (in.kind != Inline::Text) continue;
                c.text += in.text;
                if (in.props.bold.value_or(false)) c.bold = true;
                if (in.props.italic.value_or(false)) c.italic = true;
                if (in.props.underline) c.underline = true;
                if (in.props.fonts) c.font = in.props.fonts->ascii;
                if (in.props.size) c.size = *in.props.size;
                if (in.props.color) c.color = in.props.color->val;
            }
        }
    }
    return out;
}
QString crunchCopy()
{
    return QStringLiteral("<html><body><table><tr><td style=\"font-weight:bold;background:#13773a;color:#ffffff;font-size:14pt;text-align:center;vertical-align:middle;\">Household Budget 2026</td><td></td></tr>"
                          "<tr><td style=\"font-weight:bold;background:#e2f0e6;text-align:center;border-bottom:2px solid #13773a;\">Category</td><td style=\"font-style:italic;text-decoration:underline;text-align:right;font-family:Georgia;border-left:1px solid #000000;\">$100.00</td></tr></table></body></html>");
}

} // namespace

class WmlTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void xmlTreeReadsElementsAndKeepsTheirBytes()
    {
        const QByteArray xml = "<?xml version=\"1.0\"?><a:r xmlns:a=\"urn:a\" xmlns=\"urn:d\"><a:x k='1&amp;2' a:j=\"v\"><y>t&lt;1</y>\n<![CDATA[<c>]]></a:x><!-- c --><a:z/></a:r>";
        XmlTree t;
        QVERIFY(t.parse(xml));
        const int root = t.root();
        QCOMPARE(t.localName(root), QByteArray("r"));
        const int x = t.firstChild(root);
        QCOMPARE(t.localName(x), QByteArray("x"));
        QCOMPARE(t.attr(x, "k", NsNone), QStringLiteral("1&2"));
        QCOMPARE(t.raw(x), QByteArray("<a:x k='1&amp;2' a:j=\"v\"><y>t&lt;1</y>\n<![CDATA[<c>]]></a:x>"));
        QCOMPARE(t.text(x), QStringLiteral("t<1\n<c>"));
        const int z = t.next(x);
        QVERIFY(t.isEmptyElement(z));
        QCOMPARE(t.raw(z), QByteArray("<a:z/>"));
        QCOMPARE(t.endTag(z), QByteArray());
        QCOMPARE(t.endTag(x), QByteArray("</a:x>"));
    }

    void xmlTreeMakesAFragmentWholeWhenAnInnerElementDeclaredItsPrefix()
    {
        const QByteArray xml = "<w:body xmlns:w=\"urn:w\"><w:p xmlns:q=\"urn:q\"><w:r q:a=\"1\"/><w:s xmlns:q=\"urn:own\"/></w:p></w:body>";
        XmlTree t;
        QVERIFY(t.parse(xml));
        const int p = t.firstChild(t.root());
        const int r = t.firstChild(p), s = t.next(r);
        // The prefix q was declared by the paragraph, outside the slice: it is declared on the slice again.
        QCOMPARE(t.raw(r), QByteArray("<w:r xmlns:q=\"urn:q\" q:a=\"1\"/>"));
        // A slice that declares the prefix itself is left as it is.
        QCOMPARE(t.raw(s), QByteArray("<w:s xmlns:q=\"urn:own\"/>"));
        // What stands under the root's own declarations needs nothing.
        QCOMPARE(t.raw(p), QByteArray("<w:p xmlns:q=\"urn:q\"><w:r q:a=\"1\"/><w:s xmlns:q=\"urn:own\"/></w:p>"));
    }

    void xmlTreeRefusesWhatIsNotWellFormedOrPassesALimit()
    {
        XmlTree t;
        QString why;
        QVERIFY(!t.parse("<!DOCTYPE a [<!ENTITY e \"x\">]><a>&e;</a>", &why));
        QVERIFY(why.contains(QLatin1String("DOCTYPE")));
        QVERIFY(!t.parse("<a><b></a></b>"));
        QVERIFY(!t.parse("<a>"));
        QVERIFY(!t.parse("<a/><b/>"));
        QVERIFY(!t.parse("<a>&nbsp;</a>"));
        QVERIFY(!t.parse("<p:a/>"));
        QVERIFY(!t.parse("text"));
        // Nested past the depth limit.
        QByteArray deep;
        for (int i = 0; i < kMaxXmlDepth + 5; ++i) deep += "<a>";
        for (int i = 0; i < kMaxXmlDepth + 5; ++i) deep += "</a>";
        QVERIFY(!t.parse(deep, &why));
        QVERIFY(why.contains(QLatin1String("deep")));
        // Too many attributes on one element.
        QByteArray many = "<a";
        for (int i = 0; i <= kMaxAttributesPerElement; ++i) many += " a" + QByteArray::number(i) + "=\"1\"";
        many += "/>";
        QVERIFY(!t.parse(many, &why));
        QVERIFY(why.contains(QLatin1String("attributes")));
        // An element count past the limit is refused before the memory goes.
        QVERIFY(t.parse("<a><b/><b/></a>"));
        QCOMPARE(t.count(), 3);
    }

    // A symbol (w:sym) of a symbol font that this machine lacks shows as the picture it is: a degree sign from Symbol, an arrow from Wingdings, a banner's block from
    // Webdings; one of any other font, or a symbol that has no known picture, shows a box. The element is kept as written.
    void aSymbolOfAMissingSymbolFontShowsItsPicture()
    {
        for (const char *family : {"Symbol", "Wingdings", "Webdings"})
            if (QFontDatabase::hasFamily(QString::fromLatin1(family))) QSKIP("a symbol font is installed here: its symbols are not made into pictures");
        Made m;
        m.body = R"(<w:p><w:r><w:sym w:font="Symbol" w:char="F0B0"/></w:r><w:r><w:sym w:font="Wingdings" w:char="F0EA"/></w:r><w:r><w:sym w:font="Webdings" w:char="F067"/></w:r>)"
                 R"(<w:r><w:sym w:font="No Such Face" w:char="F0B0"/></w:r><w:r><w:sym w:font="Wingdings" w:char="F021"/></w:r></w:p>)";
        Document d;
        QVERIFY(readDocx(m.build(), &d));
        QCOMPARE(d.body.size(), 1);
        QStringList shown;
        for (const Inline &in : d.body[0].para.content)
            if (in.kind == Inline::RunAtom && in.tag == QLatin1String("sym")) shown << in.display;
        QCOMPARE(shown, (QStringList{QString(QChar(0x00B0)), QString(QChar(0x2B07)), QString(QChar(0x2588)), QString(QChar(0x25A1)), QString(QChar(0x25A1))}));
        QVERIFY(d.body[0].para.content[0].raw.contains("F0B0"));
    }

    // Where the symbol font is installed, the symbol is not made into a picture: it is the character the file has (U+F0B0, in the font's own range), which the font draws.
    void aSymbolOfAnInstalledSymbolFontIsTheFilesOwnCharacter()
    {
        QString path;
        for (const QString &dir : jp::bundledFontDirs())
            if (QFileInfo::exists(dir + QStringLiteral("/Oswald-Regular.ttf"))) path = dir + QStringLiteral("/Oswald-Regular.ttf");
        if (path.isEmpty()) QSKIP("the bundled fonts are not beside the test");
        if (QFontDatabase::hasFamily(QStringLiteral("Symbol"))) QSKIP("Symbol is installed here already");
        QFile f(path);
        QVERIFY(f.open(QIODevice::ReadOnly));
        QByteArray font = f.readAll();
        // (Oswald, renamed Symbol: six letters for six.)
        font.replace(QByteArray("\x00" "O\x00s\x00w\x00" "a\x00l\x00" "d", 12), QByteArray("\x00" "S\x00y\x00m\x00" "b\x00o\x00l", 12));
        font.replace(QByteArray("Oswald"), QByteArray("Symbol"));
        const int id = QFontDatabase::addApplicationFontFromData(font);
        QVERIFY(id >= 0);
        jp::fontsChanged();
        QString shown;
        const bool installed = QFontDatabase::hasFamily(QStringLiteral("Symbol"));
        if (installed) {
            Made m;
            m.body = R"(<w:p><w:r><w:sym w:font="Symbol" w:char="F0B0"/></w:r></w:p>)";
            Document d;
            QVERIFY(readDocx(m.build(), &d));
            for (const Inline &in : d.body[0].para.content)
                if (in.kind == Inline::RunAtom && in.tag == QLatin1String("sym")) shown = in.display;
        }
        QFontDatabase::removeApplicationFont(id);
        jp::fontsChanged();
        QVERIFY(installed);
        QCOMPARE(shown, QString(QChar(0xF0B0)));
    }

    void readsParagraphsRunsAndTheirProperties()
    {
        Made m;
        m.body = R"(<w:p><w:pPr><w:pStyle w:val="Heading1"/><w:keepNext/><w:spacing w:before="240" w:after="60" w:line="276" w:lineRule="auto"/><w:ind w:left="720" w:hanging="360"/><w:jc w:val="center"/></w:pPr>)"
                 R"(<w:r><w:rPr><w:rFonts w:ascii="Georgia" w:hAnsi="Georgia"/><w:b/><w:i w:val="0"/><w:color w:val="FF0000"/><w:sz w:val="28"/><w:u w:val="double"/></w:rPr><w:t>Hello</w:t><w:tab/><w:t xml:space="preserve"> there &amp; all</w:t><w:br/><w:t>x</w:t></w:r></w:p>)"
                 R"(<w:sectPr><w:pgSz w:w="15840" w:h="12240" w:orient="landscape"/><w:pgMar w:top="720" w:right="1080" w:bottom="720" w:left="1080" w:header="360" w:footer="360" w:gutter="0"/><w:cols w:num="2" w:space="360"/></w:sectPr>)";
        Document d;
        QString err;
        QVERIFY2(readDocx(m.build(), &d, &err), qPrintable(err));
        QCOMPARE(d.body.size(), 1);
        const Paragraph &p = d.body[0].para;
        QCOMPARE(p.props.style, QStringLiteral("Heading1"));
        QCOMPARE(p.props.keepNext, std::optional<bool>(true));
        QCOMPARE(p.props.before, std::optional<int>(240));
        QCOMPARE(p.props.after, std::optional<int>(60));
        QCOMPARE(p.props.line, std::optional<int>(276));
        QCOMPARE(p.props.indLeft, std::optional<int>(720));
        QCOMPARE(p.props.indFirst, std::optional<int>(-360));
        QCOMPARE(p.props.jc, QStringLiteral("center"));
        QCOMPARE(p.content.size(), 1);
        const Inline &r = p.content[0];
        QCOMPARE(r.kind, Inline::Text);
        QCOMPARE(r.text, QStringLiteral("Hello\t there & all") + QChar(QChar::LineSeparator) + QStringLiteral("x"));
        QCOMPARE(r.props.fonts->ascii, QStringLiteral("Georgia"));
        QCOMPARE(r.props.bold, std::optional<bool>(true));
        QCOMPARE(r.props.italic, std::optional<bool>(false));
        QCOMPARE(r.props.color->val, QStringLiteral("FF0000"));
        QCOMPARE(r.props.size, std::optional<int>(28));
        QCOMPARE(r.props.underline->val, QStringLiteral("double"));
        QVERIFY(d.lastSectionStated);
        QCOMPARE(d.lastSection.pageW, 15840);
        QCOMPARE(d.lastSection.orient, QStringLiteral("landscape"));
        QCOMPARE(d.lastSection.left, 1080);
        QCOMPARE(d.lastSection.cols, 2);
        QCOMPARE(d.lastSection.colSpace, 360);
    }

    // Text that is not marked to keep its blanks has none at its ends (a space at the end of one run and the start of the next is no space between them); text that is
    // marked keeps every one, and the blanks inside are the text's own either way.
    void textWithoutPreserveLosesTheBlanksAtItsEnds()
    {
        Made m;
        m.body = R"(<w:p><w:r><w:t>Before </w:t></w:r><w:r><w:t> inside  twice </w:t></w:r><w:r><w:t xml:space="preserve"> kept </w:t></w:r><w:r><w:t> </w:t></w:r><w:r><w:t>After</w:t></w:r></w:p>)";
        Document d;
        QString err;
        QVERIFY2(readDocx(m.build(), &d, &err), qPrintable(err));
        QCOMPARE(d.body.size(), 1);
        QString all;
        for (const Inline &in : d.body[0].para.content) all += in.text;
        QCOMPARE(all, QStringLiteral("Beforeinside  twice kept After"));
    }

    // The words a tracked deletion holds (w:delText) are the paragraph's text, between the marks of the deletion; saved, they are w:delText inside it and w:t outside it, so a
    // deletion that a person makes in the program (text turned into text between the two marks) is a valid one.
    void deletedWordsAreTextBetweenTheMarksOfTheDeletionAndWrittenAsDelText()
    {
        Made m;
        m.body = R"(<w:p><w:r><w:t xml:space="preserve">keep </w:t></w:r><w:del w:id="3" w:author="Ann" w:date="2020-01-01T00:00:00Z"><w:r><w:delText xml:space="preserve">gone </w:delText></w:r></w:del><w:r><w:t>stay</w:t></w:r></w:p>)";
        Document d;
        QString err;
        QVERIFY2(readDocx(m.build(), &d, &err), qPrintable(err));
        const QVector<Inline> &c = d.body[0].para.content;
        QCOMPARE(c.size(), 5);
        QCOMPARE(c[0].text, QStringLiteral("keep "));
        QCOMPARE(c[1].tag, QStringLiteral("del"));
        QCOMPARE(c[1].role, Inline::Open);
        QCOMPARE(c[2].kind, Inline::Text);
        QCOMPARE(c[2].text, QStringLiteral("gone "));
        QCOMPARE(c[3].role, Inline::Close);
        const QByteArray out = documentXmlOf(writeDocx(d));
        QVERIFY2(out.contains("<w:del w:id=\"3\" w:author=\"Ann\" w:date=\"2020-01-01T00:00:00Z\"><w:r><w:delText xml:space=\"preserve\">gone </w:delText></w:r></w:del>"), out.constData());
        QCOMPARE(count(out, "<w:delText"), 1);
        QVERIFY(out.contains("<w:t xml:space=\"preserve\">keep </w:t>"));
        // (Moved-away text is deleted text too, and a deletion inside an insertion.)
        Made n;
        n.body = R"(<w:p><w:moveFrom w:id="4" w:author="Ann" w:date="2020-01-01T00:00:00Z"><w:r><w:delText>moved</w:delText></w:r></w:moveFrom><w:ins w:id="5" w:author="Bob" w:date="2020-01-01T00:00:00Z"><w:del w:id="6" w:author="Ann" w:date="2020-01-01T00:00:00Z"><w:r><w:delText>both</w:delText></w:r></w:del></w:ins></w:p>)";
        Document e;
        QVERIFY2(readDocx(n.build(), &e, &err), qPrintable(err));
        const QByteArray out2 = documentXmlOf(writeDocx(e));
        QCOMPARE(count(out2, "<w:delText"), 2);
        QCOMPARE(count(out2, "<w:t"), 0);
    }

    // A carriage return (w:cr) is shown as a line break and kept as the element it is, so that it saves as it was (and the program can tell it from a line break, which the original
    // program's text counts as the end of a paragraph).
    void aCarriageReturnIsKeptAsItsElementAndShownAsALineBreak()
    {
        Made m;
        m.body = R"(<w:p><w:r><w:t>one</w:t></w:r><w:r><w:cr/></w:r><w:r><w:t>two</w:t><w:br/><w:t>three</w:t></w:r></w:p>)";
        Document d;
        QString err;
        QVERIFY2(readDocx(m.build(), &d, &err), qPrintable(err));
        const QVector<Inline> &c = d.body[0].para.content;
        QCOMPARE(c.size(), 3);
        QCOMPARE(c[1].kind, Inline::RunAtom);
        QCOMPARE(c[1].tag, QStringLiteral("cr"));
        QCOMPARE(c[1].display, QString(QChar(QChar::LineSeparator)));
        QCOMPARE(c[2].text, QStringLiteral("two") + QChar(QChar::LineSeparator) + QStringLiteral("three"));
        const QByteArray out = documentXmlOf(writeDocx(d));
        QVERIFY2(out.contains("<w:r><w:cr/></w:r>") && out.contains("<w:br/>"), out.constData());
    }

    // Ruby text is shown with its base text where the pages cannot set it above: the base, and the ruby after it in brackets (an atom that is kept as it is written).
    void rubyShowsItsBaseTextAndItsRuby()
    {
        Made m;
        m.body = R"(<w:p><w:r><w:ruby><w:rubyPr><w:rubyAlign w:val="distributeSpace"/></w:rubyPr><w:rt><w:r><w:t>とうきょう</w:t></w:r></w:rt><w:rubyBase><w:r><w:t>東京</w:t></w:r></w:rubyBase></w:ruby></w:r></w:p>)";
        Document d;
        QVERIFY(readDocx(m.build(), &d));
        QString shown;
        for (const Inline &in : d.body[0].para.content)
            if (in.kind == Inline::RunAtom && in.tag == QLatin1String("ruby")) shown = in.display;
        QCOMPARE(shown, QString::fromUtf8("東京(とうきょう)"));
        QVERIFY(documentXmlOf(writeDocx(d)).contains("<w:ruby>"));
    }

    // The ruby of a file that is written with its elements on lines of their own is the text of its runs, as the text of runs is read (the blanks between the elements are not
    // text).
    void rubyOfAnIndentedFileHasNoIndentationInIt()
    {
        Made m;
        m.body = "<w:p><w:r><w:ruby>\n  <w:rubyPr><w:rubyAlign w:val=\"center\"/></w:rubyPr>\n  <w:rt>\n    <w:r>\n      <w:t>\xe3\x81\xa8\xe3\x81\x86</w:t>\n    </w:r>\n  </w:rt>\n  <w:rubyBase>\n    <w:r>\n      <w:t>\xe6\x9d\xb1\xe4\xba\xac</w:t>\n    </w:r>\n  </w:rubyBase>\n</w:ruby></w:r></w:p>";
        Document d;
        QVERIFY(readDocx(m.build(), &d));
        QString shown;
        for (const Inline &in : d.body[0].para.content)
            if (in.kind == Inline::RunAtom && in.tag == QLatin1String("ruby")) shown = in.display;
        QCOMPARE(shown, QString::fromUtf8("\xe6\x9d\xb1\xe4\xba\xac(\xe3\x81\xa8\xe3\x81\x86)"));
    }

    // An equation (m:oMath, m:oMathPara) shows every character it has, in order, as a line of text on the baseline: a fraction is its numerator and then its denominator, a script comes
    // after its base, a delimiter's characters round what is in it, an n-ary operator is followed by its limits and then what it works on, and a matrix goes row by row. The
    // element itself is kept as it was written.
    void anEquationShowsItsCharactersInOrderAsALine()
    {
        const QByteArray ns = "xmlns:m=\"http://schemas.openxmlformats.org/officeDocument/2006/math\"";
        auto run = [](const QByteArray &text) { return "<m:r><m:t>" + text + "</m:t></m:r>"; };
        auto arg = [&](const char *name, const QByteArray &text) { return QByteArray("<m:") + name + ">" + run(text) + "</m:" + name + ">"; };
        auto shown = [&](const QByteArray &inner, bool para = false) {
            Made m;
            m.body = "<w:p>" + QByteArray(para ? "<m:oMathPara " : "<m:oMath ") + ns + ">" + inner + (para ? "</m:oMathPara>" : "</m:oMath>") + "</w:p>";
            Document d;
            if (!readDocx(m.build(), &d)) return QStringLiteral("READ FAILED");
            QString out = QStringLiteral("NO EQUATION");
            for (const Inline &in : d.body[0].para.content)
                if (in.kind == Inline::ParaAtom && (in.tag == QLatin1String("oMath") || in.tag == QLatin1String("oMathPara"))) out = in.display;
            if (!documentXmlOf(writeDocx(d)).contains(m.body.mid(5, m.body.size() - 11))) out = QStringLiteral("NOT KEPT: ") + out;
            return out;
        };
        QCOMPARE(shown("<m:f>" + arg("num", "a") + arg("den", "b") + "</m:f>"), QStringLiteral("a/b"));
        QCOMPARE(shown("<m:f>" + arg("num", "x+1") + arg("den", "y") + "</m:f>"), QStringLiteral("(x + 1)/y"));
        QCOMPARE(shown("<m:sSup>" + arg("e", "x") + arg("sup", "2") + "</m:sSup>"), QStringLiteral("x2"));
        QCOMPARE(shown("<m:sSub>" + arg("e", "x") + arg("sub", "i") + "</m:sSub>"), QStringLiteral("xi"));
        QCOMPARE(shown("<m:sSubSup>" + arg("e", "x") + arg("sub", "i") + arg("sup", "n") + "</m:sSubSup>"), QStringLiteral("xin"));
        QCOMPARE(shown("<m:sPre>" + arg("sub", "1") + arg("sup", "2") + arg("e", "C") + "</m:sPre>"), QStringLiteral("12C"));
        QCOMPARE(shown("<m:rad><m:radPr><m:degHide m:val=\"1\"/></m:radPr><m:deg/>" + arg("e", "x+1") + "</m:rad>"), QStringLiteral("\u221a(x + 1)"));
        QCOMPARE(shown("<m:rad>" + arg("deg", "3") + arg("e", "x") + "</m:rad>"), QStringLiteral("3\u221ax"));
        QCOMPARE(shown("<m:nary><m:naryPr><m:chr m:val=\"\u2211\"/></m:naryPr>" + arg("sub", "i=1") + arg("sup", "n") + arg("e", "x") + "</m:nary>"), QStringLiteral("\u2211 (i = 1) n x"));
        QCOMPARE(shown("<m:nary><m:naryPr><m:subHide m:val=\"1\"/><m:supHide m:val=\"1\"/></m:naryPr><m:sub/><m:sup/>" + arg("e", "f(x)dx") + "</m:nary>"), QStringLiteral("\u222b f(x)dx"));
        QCOMPARE(shown("<m:d><m:dPr><m:begChr m:val=\"[\"/><m:sepChr m:val=\",\"/><m:endChr m:val=\"]\"/></m:dPr>" + arg("e", "a") + arg("e", "b") + "</m:d>"), QStringLiteral("[a,b]"));
        QCOMPARE(shown("<m:d>" + arg("e", "a") + "</m:d>"), QStringLiteral("(a)"));
        QCOMPARE(shown("<m:func>" + arg("fName", "sin") + arg("e", "x") + "</m:func>"), QStringLiteral("sin x"));
        QCOMPARE(shown("<m:limLow>" + arg("e", "lim") + arg("lim", "x\u21920") + "</m:limLow>"), QStringLiteral("lim x \u2192 0"));
        QCOMPARE(shown("<m:m><m:mr>" + arg("e", "a") + arg("e", "b") + "</m:mr><m:mr>" + arg("e", "c") + arg("e", "d") + "</m:mr></m:m>"), QStringLiteral("a b; c d"));
        // An equation of its own paragraph holds equations that are lines of their own.
        QCOMPARE(shown("<m:oMath>" + run("a") + "</m:oMath><m:oMath>" + run("b=c") + "</m:oMath>", true), QStringLiteral("a\u2028b = c"));
        // Operators have blanks round them where they work on two things, and none where they sign one.
        QCOMPARE(shown(run("a+b=-c")), QStringLiteral("a + b = -c"));
        // A run's own text of normal letters (w:t in an m:r) counts as well.
        QCOMPARE(shown("<m:r><m:rPr><m:nor/></m:rPr><w:t>if</w:t></m:r>" + run("x")), QStringLiteral("ifx"));
    }

    // The characters of the mathematical alphanumeric block (U+1D400 to U+1D7FF) are shown as the letters and digits they are styles of, and how most of an equation's letters are
    // set (italic, bold, both, or neither) is kept with it.
    void anEquationsStyledLettersAreShownAsTheirLetters()
    {
        const QByteArray ns = "xmlns:m=\"http://schemas.openxmlformats.org/officeDocument/2006/math\"";
        auto read = [&](const QByteArray &text, QString *style) {
            Made m;
            m.body = "<w:p><m:oMath " + ns + "><m:r><m:t>" + text + "</m:t></m:r></m:oMath></w:p>";
            Document d;
            if (!readDocx(m.build(), &d)) return QStringLiteral("READ FAILED");
            for (const Inline &in : d.body[0].para.content)
                if (in.kind == Inline::ParaAtom && in.tag == QLatin1String("oMath")) {
                    *style = in.key;
                    return in.display;
                }
            return QStringLiteral("NO EQUATION");
        };
        QString style;
        QCOMPARE(read(QString::fromUtf8("\xf0\x9d\x91\xa5=\xf0\x9d\x9b\xbc+\xf0\x9d\x9f\x91").toUtf8(), &style), QStringLiteral("x = \u03b1 + 3"));   // (math italic x, italic alpha, bold digit 3)
        QCOMPARE(style, QStringLiteral("i"));
        QCOMPARE(read(QString::fromUtf8("\xf0\x9d\x90\x80\xf0\x9d\x90\x81").toUtf8(), &style), QStringLiteral("AB"));   // (bold A and B)
        QCOMPARE(style, QStringLiteral("b"));
        QCOMPARE(read("xy", &style), QStringLiteral("xy"));   // (letters a run has no style for are italic, as an equation's are)
        QCOMPARE(style, QStringLiteral("i"));
        QCOMPARE(read("12", &style), QStringLiteral("12"));
        QCOMPARE(style, QString());
    }

    // A mathematical alphanumeric in a paragraph's text (as a run in Cambria Math has it) is kept as the text it is, written back as it was, and shown as its letter: an atom that holds the
    // characters and shows the letters, its style in its key (italic i, bold b, bold italic ib; d for double-struck, which is shown as it is: a face has it).
    void aStyledLetterInTextIsKeptAndShownAsItsLetter()
    {
        Made m;
        m.body = QString::fromUtf8("<w:p><w:r><w:rPr><w:b/></w:rPr><w:t>a \xf0\x9d\x91\x86 b \xf0\x9d\x90\x80\xf0\x9d\x90\x81 c \xf0\x9d\x94\xb8</w:t></w:r></w:p>").toUtf8();
        Document d;
        QVERIFY(readDocx(m.build(), &d));
        QStringList parts;
        for (const Inline &in : d.body[0].para.content) {
            if (in.kind == Inline::Text) parts << QStringLiteral("T:") + in.text;
            else if (in.kind == Inline::RunAtom && in.tag == QLatin1String("t")) parts << QStringLiteral("A:") + in.display + QLatin1Char('/') + in.key;
        }
        QCOMPARE(parts, (QStringList{QStringLiteral("T:a "), QStringLiteral("A:S/i"), QStringLiteral("T: b "), QStringLiteral("A:AB/b"), QStringLiteral("T: c "), QString::fromUtf8("A:\xf0\x9d\x94\xb8/d")}));
        const QByteArray written = documentXmlOf(writeDocx(d));
        QVERIFY(written.contains("\xf0\x9d\x91\x86") && written.contains("\xf0\x9d\x90\x80\xf0\x9d\x90\x81") && written.contains("\xf0\x9d\x94\xb8"));
        Document again;
        QVERIFY(readDocx(writeDocx(d), &again));
        QCOMPARE(documentXmlOf(writeDocx(again)), written);
    }

    // What a file controls about an equation is bounded: how deep it nests (what is deeper is left out of the line), and how much text the line holds.
    void anEquationsDepthAndSizeAreBounded()
    {
        const QByteArray ns = "xmlns:m=\"http://schemas.openxmlformats.org/officeDocument/2006/math\"";
        QByteArray nested = "<m:r><m:t>x</m:t></m:r>";
        for (int i = 0; i < 200; ++i) nested = "<m:sSup><m:e>" + nested + "</m:e><m:sup><m:r><m:t>y</m:t></m:r></m:sup></m:sSup>";
        Made m;
        m.body = "<w:p><m:oMath " + ns + ">" + nested + "</m:oMath></w:p><w:p><m:oMath " + ns + "><m:r><m:t>" + QByteArray(100000, 'z') + "</m:t></m:r></m:oMath></w:p>";
        Document d;
        QVERIFY(readDocx(m.build(), &d));
        QVERIFY(d.body.size() >= 2);
        for (int i = 0; i < 2; ++i) {
            QString shown;
            for (const Inline &in : d.body[i].para.content)
                if (in.kind == Inline::ParaAtom && in.tag == QLatin1String("oMath")) shown = in.display;
            QVERIFY2(!shown.isEmpty() && shown.size() <= kMaxEquationChars, qPrintable(QStringLiteral("equation %1 shows %2 characters").arg(i).arg(shown.size())));
        }
        QVERIFY(documentXmlOf(writeDocx(d)).contains(nested.left(200)));   // (kept whole, whatever was drawn)
    }

    // What a file controls about an equation costs work that is bounded: a separator of thousands of characters between thousands of empty arguments, brackets and operators of
    // thousands of characters, and a very long run of empty arguments put no more together, and look at no more elements, than the most a line may hold (a few characters stand
    // for each of those characters, and each argument counts, empty or not).
    void anEquationsDelimitersAndEmptyArgumentsCostBoundedWork()
    {
        const QByteArray ns = "xmlns:m=\"http://schemas.openxmlformats.org/officeDocument/2006/math\"";
        auto shown = [&](const QByteArray &inner, QString *line) {
            Made m;
            m.body = "<w:p><m:oMath " + ns + ">" + inner + "</m:oMath></w:p>";
            Document d;
            resetEquationWorkForTest();
            if (!readDocx(m.build(), &d)) return false;
            for (const Inline &in : d.body[0].para.content)
                if (in.kind == Inline::ParaAtom && in.tag == QLatin1String("oMath")) *line = in.display;
            return documentXmlOf(writeDocx(d)).contains(inner);
        };
        const qint64 most = 100000;
        QString line;
        // Thousands of empty arguments with a long separator between them.
        QByteArray args;
        for (int i = 0; i < 3000; ++i) args += "<m:e/>";
        QVERIFY(shown("<m:d><m:dPr><m:sepChr m:val=\"" + QByteArray(20000, 'x') + "\"/></m:dPr>" + args + "</m:d>", &line));
        QVERIFY2(equationWorkForTest() <= most, qPrintable(QStringLiteral("a long separator took %1 steps").arg(equationWorkForTest())));
        QVERIFY(line.size() <= kMaxEquationChars);
        // A run of 150,000 empty arguments.
        args.clear();
        for (int i = 0; i < 150000; ++i) args += "<m:e/>";
        QVERIFY(shown("<m:d>" + args + "</m:d>", &line));
        QVERIFY2(equationWorkForTest() <= most, qPrintable(QStringLiteral("150,000 empty arguments took %1 steps").arg(equationWorkForTest())));
        QVERIFY(line.size() <= kMaxEquationChars);
        // Brackets, a sign, and an accent of thousands of characters are a few.
        const QByteArray big(20000, 'B');
        QVERIFY(shown("<m:d><m:dPr><m:begChr m:val=\"" + big + "\"/><m:endChr m:val=\"" + big + "\"/></m:dPr><m:e><m:r><m:t>x</m:t></m:r></m:e></m:d>", &line));
        QVERIFY2(line.size() <= 20, qPrintable(QStringLiteral("brackets of 20,000 characters show %1").arg(line.size())));
        QVERIFY(shown("<m:nary><m:naryPr><m:chr m:val=\"" + big + "\"/></m:naryPr><m:e><m:r><m:t>x</m:t></m:r></m:e></m:nary>", &line));
        QVERIFY2(line.size() <= 20, qPrintable(QStringLiteral("a sign of 20,000 characters shows %1").arg(line.size())));
        QVERIFY(shown("<m:acc><m:accPr><m:chr m:val=\"" + big + "\"/></m:accPr><m:e><m:r><m:t>x</m:t></m:r></m:e></m:acc>", &line));
        QVERIFY2(line.size() <= 20, qPrintable(QStringLiteral("an accent of 20,000 characters shows %1").arg(line.size())));
    }

    // A paragraph's text of thousands of styled letters (the characters of the mathematical alphanumeric block between others) makes atoms only up to the most a document may have:
    // the rest of the text is left as text, so that what is written back is the text that was read.
    void styledLettersMakeAtomsOnlyUpToTheMost()
    {
        const QString pair = QString::fromUtf8("a\xf0\x9d\x90\x80");
        QString text;
        for (int i = 0; i < 30000; ++i) text += pair;
        Made m;
        m.body = "<w:p><w:r><w:t>" + text.toUtf8() + "</w:t></w:r></w:p>";
        resetStyledAtomsMadeForTest();
        Document d;
        QVERIFY(readDocx(m.build(), &d));
        QVERIFY2(styledAtomsMadeForTest() <= kMaxStyledAtoms, qPrintable(QStringLiteral("%1 atoms were made").arg(styledAtomsMadeForTest())));
        QVERIFY(d.body[0].para.content.size() <= 2 * kMaxStyledAtoms + 2);
        // (The text, joined, is what was read.)
        const QString written = QString::fromUtf8(documentXmlOf(writeDocx(d)));
        QString joined;
        static const QRegularExpression piece(QStringLiteral("<w:t[^>]*>([^<]*)</w:t>"));
        for (auto it = piece.globalMatch(written); it.hasNext();) joined += it.next().captured(1);
        QCOMPARE(joined, text);
    }

    void sectionBreaksAreInTheParagraphThatEndsThem()
    {
        Made m;
        m.body = R"(<w:p><w:pPr><w:sectPr><w:type w:val="continuous"/><w:pgSz w:w="12240" w:h="15840"/></w:sectPr></w:pPr><w:r><w:t>one</w:t></w:r></w:p><w:p><w:r><w:t>two</w:t></w:r></w:p>)";
        Document d;
        QVERIFY(readDocx(m.build(), &d));
        QVERIFY(d.body[0].para.props.section);
        QCOMPARE(d.body[0].para.props.section->type, QStringLiteral("continuous"));
        QVERIFY(!d.body[1].para.props.section);
    }

    // A section names its headers and footers by relationship Id, a slot each for the first page, the ordinary pages, and the even pages.
    void sectionsNameTheirHeadersAndFooters()
    {
        Made m;
        m.body = R"(<w:p><w:pPr><w:sectPr><w:headerReference w:type="default" r:id="rId11"/><w:headerReference w:type="first" r:id="rId12"/><w:footerReference w:type="even" r:id="rId13"/><w:footerReference w:type="default" r:id="rId14"/><w:titlePg/><w:pgSz w:w="12240" w:h="15840"/></w:sectPr></w:pPr><w:r><w:t>one</w:t></w:r></w:p><w:p><w:r><w:t>two</w:t></w:r></w:p>)";
        Document d;
        QVERIFY(readDocx(m.build(), &d));
        const HeaderRefs refs = headerRefsOf(*d.body[0].para.props.section);
        QCOMPARE(refs.header[0], QStringLiteral("rId11"));
        QCOMPARE(refs.header[1], QStringLiteral("rId12"));
        QCOMPARE(refs.header[2], QString());
        QCOMPARE(refs.footer[0], QStringLiteral("rId14"));
        QCOMPARE(refs.footer[1], QString());
        QCOMPARE(refs.footer[2], QStringLiteral("rId13"));
        QVERIFY(refs.any());
        // (A section that names none, and one that was written with the references kept.)
        QVERIFY(!headerRefsOf(d.lastSection).any());
        QVERIFY(d.body[0].para.props.section->titlePg);
        const QByteArray out = documentXmlOf(writeDocx(d));
        QCOMPARE(count(out, "headerReference"), 2);
        QCOMPARE(count(out, "footerReference"), 2);
    }

    // The paragraphs of a header, footer, or note part are read as the body's are.
    void readsTheParagraphsOfAHeaderPart()
    {
        const QByteArray part = xmlDoc(QByteArray("<w:hdr ") + kW + R"(><w:p><w:pPr><w:pStyle w:val="Header"/><w:jc w:val="center"/></w:pPr><w:r><w:t>Top</w:t></w:r></w:p><w:tbl><w:tr><w:tc><w:p/></w:tc></w:tr></w:tbl><w:p><w:r><w:t>Bottom</w:t></w:r></w:p></w:hdr>)");
        QVector<Block> blocks;
        QVERIFY(readBlocks(part, &blocks));
        QCOMPARE(int(blocks.size()), 3);
        QVERIFY(!blocks[0].isRaw);
        QCOMPARE(blocks[0].para.props.style, QStringLiteral("Header"));
        QCOMPARE(blocks[0].para.content.first().text, QStringLiteral("Top"));
        QVERIFY(blocks[1].isRaw);
        QCOMPARE(blocks[1].tag, QStringLiteral("tbl"));
        QCOMPARE(blocks[2].para.content.first().text, QStringLiteral("Bottom"));
        QVERIFY(!readBlocks("<w:hdr", &blocks));
    }

    // A header part is written back from its blocks with the root it was read with, and what the program does not edit (a drawing in a run, a bookmark, a content control's
    // ends, a table) comes out as it was, at its place.
    void aHeaderPartIsWrittenBackFromItsBlocks()
    {
        const QByteArray root = QByteArray("<w:hdr ") + kW + R"( xmlns:wp="http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing" xmlns:a="http://schemas.openxmlformats.org/drawingml/2006/main" xmlns:mc="http://schemas.openxmlformats.org/markup-compatibility/2006" mc:Ignorable="w14" xmlns:w14="urn:example:extension">)";
        const QByteArray drawing = R"(<w:drawing><wp:inline><wp:extent cx="95250" cy="95250"/><wp:docPr id="1" name="Logo"/><a:graphic><a:graphicData uri="x"><a:blip r:embed="rId9"/></a:graphicData></a:graphic></wp:inline></w:drawing>)";
        const QByteArray part = xmlDoc(root + R"(<w:p><w:pPr><w:pStyle w:val="Header"/></w:pPr><w:bookmarkStart w:id="3" w:name="top"/><w:r><w:t>Top</w:t></w:r><w:r>)" + drawing +
                                       R"(</w:r><w:bookmarkEnd w:id="3"/></w:p><w:sdt><w:sdtPr><w:alias w:val="x"/></w:sdtPr><w:sdtContent><w:p><w:r><w:t>In control</w:t></w:r></w:p></w:sdtContent></w:sdt></w:hdr>)");
        QVector<Block> blocks;
        QByteArray read;
        QVERIFY(readBlocks(part, &blocks, true, &read));
        QCOMPARE(read, root);
        // Edited: the first text changes; everything else is as it was.
        for (Inline &in : blocks[0].para.content)
            if (in.kind == Inline::Text) in.text = QStringLiteral("Changed");
        const QByteArray written = blocksPartXml(blocks, read, "w:hdr");
        QVERIFY2(written.startsWith("<?xml"), written.left(80).constData());
        QVERIFY2(written.contains(root), written.left(400).constData());
        QVERIFY(written.contains("<w:t xml:space=\"preserve\">Changed</w:t>"));
        QVERIFY(written.contains(drawing));
        QVERIFY(written.contains("<w:bookmarkStart w:id=\"3\" w:name=\"top\"/>"));
        QVERIFY(written.contains("<w:bookmarkEnd w:id=\"3\"/>"));
        QVERIFY(written.contains("<w:sdtPr><w:alias w:val=\"x\"/></w:sdtPr>"));
        QVERIFY(written.contains("In control"));
        QVERIFY(written.endsWith("</w:hdr>"));
        // And it reads again as the same blocks.
        QVector<Block> again;
        QVERIFY(readBlocks(written, &again, true));
        QCOMPARE(blocksFingerprint(again, 0, again.size()), blocksFingerprint(blocks, 0, blocks.size()));
    }

    // The start of a table, a row, or a cell that the program makes is read as a file's would be: the grid and where it is in the bytes, the width, the borders, the
    // shading, the merge, and the row's height.
    void theStartOfATableRowOrCellIsReadAsAFilesWouldBe()
    {
        const QByteArray table = "<w:tbl><w:tblPr><w:tblStyle w:val=\"TableGrid\"/><w:tblW w:w=\"4000\" w:type=\"dxa\"/><w:jc w:val=\"center\"/><w:tblLayout w:type=\"fixed\"/></w:tblPr>"
                                 "<w:tblGrid><w:gridCol w:w=\"1500\"/><w:gridCol w:w=\"2500\"/></w:tblGrid>";
        const TableMark t = readTableMark(TableMark::Table, table);
        QCOMPARE(t.kind, TableMark::Table);
        QCOMPARE(t.style, QStringLiteral("TableGrid"));
        QCOMPARE(t.width.w, 4000);
        QCOMPARE(t.jc, QStringLiteral("center"));
        QCOMPARE(t.layout, QStringLiteral("fixed"));
        QCOMPARE(t.grid, (QVector<int>{1500, 2500}));
        QCOMPARE(table.mid(t.gridBegin, t.gridEnd - t.gridBegin), QByteArray("<w:tblGrid><w:gridCol w:w=\"1500\"/><w:gridCol w:w=\"2500\"/></w:tblGrid>"));
        // A grid that holds the record of an earlier grid ends at its own closing tag, not the record's, however deep the records inside records go.
        for (const int records : {1, 2, 100}) {
            QByteArray grid = "<w:tblGrid><w:gridCol w:w=\"1500\"/><w:gridCol w:w=\"2500\"/>";
            for (int i = 0; i < records; ++i) grid += "<w:tblGridChange w:id=\"" + QByteArray::number(i) + "\"><w:tblGrid><w:gridCol w:w=\"1000\"/>";
            for (int i = 0; i < records; ++i) grid += "</w:tblGrid></w:tblGridChange>";
            grid += "</w:tblGrid>";
            const QByteArray held = "<w:tbl><w:tblPr><w:tblW w:w=\"4000\" w:type=\"dxa\"/></w:tblPr>" + grid;
            const TableMark h = readTableMark(TableMark::Table, held);
            QCOMPARE(h.grid, (QVector<int>{1500, 2500}));
            QCOMPARE(held.mid(h.gridBegin, h.gridEnd - h.gridBegin), grid);
        }
        // A grid written as an empty element has its place too, so a later column change replaces it instead of adding a second grid.
        const QByteArray empty = "<w:tbl><w:tblPr><w:tblW w:w=\"4000\" w:type=\"dxa\"/></w:tblPr><w:tblGrid/>";
        const TableMark e = readTableMark(TableMark::Table, empty);
        QVERIFY(e.grid.isEmpty());
        QCOMPARE(empty.mid(e.gridBegin, e.gridEnd - e.gridBegin), QByteArray("<w:tblGrid/>"));
        const TableMark r = readTableMark(TableMark::Row, "<w:tr><w:trPr><w:cantSplit/><w:trHeight w:val=\"600\" w:hRule=\"exact\"/><w:tblHeader/></w:trPr>");
        QCOMPARE(r.kind, TableMark::Row);
        QVERIFY(r.cantSplit && r.header);
        QCOMPARE(r.height, 600);
        QCOMPARE(r.heightRule, QStringLiteral("exact"));
        const TableMark c = readTableMark(TableMark::Cell, "<w:tc><w:tcPr><w:tcW w:w=\"2000\" w:type=\"dxa\"/><w:gridSpan w:val=\"2\"/><w:vMerge w:val=\"restart\"/>"
                                                           "<w:tcBorders><w:top w:val=\"double\" w:sz=\"6\" w:space=\"0\" w:color=\"FF0000\"/></w:tcBorders>"
                                                           "<w:shd w:val=\"clear\" w:color=\"auto\" w:fill=\"FFFF00\"/><w:vAlign w:val=\"center\"/></w:tcPr>");
        QCOMPARE(c.kind, TableMark::Cell);
        QCOMPARE(c.span, 2);
        QCOMPARE(c.vMerge, QStringLiteral("restart"));
        QCOMPARE(c.top.val, QStringLiteral("double"));
        QCOMPARE(c.top.color, QStringLiteral("FF0000"));
        QCOMPARE(c.shdFill, QStringLiteral("FFFF00"));
        QCOMPARE(c.vAlign, QStringLiteral("center"));
    }

    // A part with no root of its own gets the usual one, and the prefixes its pieces use are declared on it.
    void aNewHeaderPartHasTheUsualRoot()
    {
        Block p;
        Inline atom;
        atom.kind = Inline::ParaAtom;
        atom.tag = QStringLiteral("drawingHolder");
        atom.raw = "<w:r><w:drawing><wp:inline><wp:extent cx=\"1\" cy=\"1\"/></wp:inline></w:drawing></w:r>";
        p.para.content.push_back(atom);
        const QByteArray out = blocksPartXml({p}, QByteArray(), "w:ftr");
        QVERIFY2(out.contains("<w:ftr ") && out.contains("xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\""), out.constData());
        QVERIFY(out.contains("xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\""));
        QVERIFY(out.contains("xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\""));
        QVERIFY(out.endsWith("</w:ftr>"));
        QVector<Block> back;
        QVERIFY(readBlocks(out, &back));
        QCOMPARE(int(back.size()), 1);
    }

    // A field that is edited as one piece is written as the runs it is made of, each with the properties of its atom.
    void aFieldGroupIsWrittenWithThePropertiesOfItsAtom()
    {
        Block p;
        Inline field;
        field.kind = Inline::ParaAtom;
        field.tag = kFieldGroupTag;
        field.raw = "<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> PAGE </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r><w:r><w:t>1</w:t></w:r><w:r><w:fldChar w:fldCharType=\"end\"/></w:r>";
        field.props.bold = true;
        p.para.content.push_back(field);
        const QByteArray xml = inlinesXml(p.para.content, 0, p.para.content.size());
        QCOMPARE(count(xml, "<w:r><w:rPr><w:b/></w:rPr>"), 5);
        QVERIFY(xml.contains("<w:instrText xml:space=\"preserve\"> PAGE </w:instrText>"));
        // The same field in a part, with no properties: as it is.
        field.props = RunProps();
        p.para.content[0] = field;
        QVERIFY(blocksPartXml({p}, QByteArray(), "w:hdr").contains(field.raw));
    }

    // A section's reference to a header or footer is set, replaced, and taken out by its slot.
    void aSectionsHeaderReferencesAreSetAndTakenOut()
    {
        SectionProps s;
        s.pageW = 12240;
        QVERIFY(!headerRefsOf(s).any());
        setHeaderReference(&s, false, 0, QStringLiteral("rId5"));
        setHeaderReference(&s, false, 1, QStringLiteral("rId6"));
        setHeaderReference(&s, true, 2, QStringLiteral("rId7"));
        HeaderRefs refs = headerRefsOf(s);
        QCOMPARE(refs.header[0], QStringLiteral("rId5"));
        QCOMPARE(refs.header[1], QStringLiteral("rId6"));
        QCOMPARE(refs.header[2], QString());
        QCOMPARE(refs.footer[2], QStringLiteral("rId7"));
        // Replaced, not added again.
        setHeaderReference(&s, false, 0, QStringLiteral("rId8"));
        QCOMPARE(headerRefsOf(s).header[0], QStringLiteral("rId8"));
        QCOMPARE(count(sectionPropsXml(s), "headerReference"), 2);
        // The references come before the page size, as the schema has it.
        const QByteArray xml = sectionPropsXml(s);
        QVERIFY(xml.indexOf("<w:headerReference") < xml.indexOf("<w:pgSz"));
        QVERIFY(xml.indexOf("<w:footerReference") < xml.indexOf("<w:pgSz"));
        QVERIFY(xml.contains("w:type=\"first\""));
        // Taken out with an empty Id; the rest stay.
        setHeaderReference(&s, false, 0, QString());
        refs = headerRefsOf(s);
        QCOMPARE(refs.header[0], QString());
        QCOMPARE(refs.header[1], QStringLiteral("rId6"));
        QCOMPARE(refs.footer[2], QStringLiteral("rId7"));
        // Other things the section kept as written are not touched.
        SectionProps t;
        t.extra.push_back(RawChild{sectionChildRank("pgBorders"), "<w:pgBorders><w:top w:val=\"single\"/></w:pgBorders>"});
        setHeaderReference(&t, false, 0, QStringLiteral("rId1"));
        QVERIFY(sectionPropsXml(t).contains("<w:pgBorders>"));
    }

    // The ruler guides are our own element at the end of the settings, in a namespace the root declares ignorable; they read back equal, and a part with none is left exactly as it is.
    void rulerGuidesAreKeptInTheSettingsAsAnIgnorableElementOfOurs()
    {
        const QByteArray settings = xmlDoc(QByteArray("<w:settings ") + kW + "><w:zoom w:percent=\"100\"/><w:compat/></w:settings>");
        RulerGuideSet g;
        g.h << 36.5 << 200.123456789;
        g.v << 72;
        const QByteArray with = settingsWithRulerGuides(settings, g);
        QVERIFY2(with.contains("mc:Ignorable=\"jwr\"") && with.contains("xmlns:jwr=\"http://jeffoffice.com/ns/write/2026\""), with.constData());
        QVERIFY(with.indexOf("<w:compat/>") < with.indexOf("<jwr:rulerGuides>"));
        QVERIFY(with.endsWith("</jwr:rulerGuides></w:settings>"));
        QVERIFY(with.contains("<w:zoom w:percent=\"100\"/><w:compat/>"));
        QCOMPARE(settingsRulerGuides(with), g);
        // none: the part as it is, whether or not it is empty
        QCOMPARE(settingsWithRulerGuides(settings, RulerGuideSet()), settings);
        QCOMPARE(settingsWithRulerGuides(QByteArray(), RulerGuideSet()), QByteArray());
        QCOMPARE(settingsRulerGuides(settings), RulerGuideSet());
        // the same guides again: untouched; other guides: one element, not two; taken away: none
        QCOMPARE(settingsWithRulerGuides(with, g), with);
        RulerGuideSet other;
        other.v << 10;
        const QByteArray changed = settingsWithRulerGuides(with, other);
        QCOMPARE(changed.count("<jwr:rulerGuides>"), 1);
        QCOMPARE(settingsRulerGuides(changed), other);
        const QByteArray gone = settingsWithRulerGuides(changed, RulerGuideSet());
        QVERIFY(!gone.contains("rulerGuides"));
        QCOMPARE(settingsRulerGuides(gone), RulerGuideSet());
        // a part that is made for them, an empty root, and a root that already has the other namespaces and an ignorable list
        QCOMPARE(settingsRulerGuides(settingsWithRulerGuides(QByteArray(), g)), g);
        QCOMPARE(settingsRulerGuides(settingsWithRulerGuides(xmlDoc(QByteArray("<w:settings ") + kW + "/>"), g)), g);
        const QByteArray listed = xmlDoc(QByteArray("<w:settings ") + kW + " xmlns:m=\"urn:x:m\" xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\" mc:Ignorable=\"m\"><w:zoom w:percent=\"100\"/></w:settings>");
        const QByteArray both = settingsWithRulerGuides(listed, g);
        QVERIFY2(both.contains("mc:Ignorable=\"m jwr\""), both.constData());
        QCOMPARE(settingsRulerGuides(both), g);
        // data of ours that is not the guides, and elements of the other namespaces, stay as they are
        const QByteArray unknown = xmlDoc(QByteArray("<w:settings ") + kW + " xmlns:jwr=\"http://jeffoffice.com/ns/write/2026\" xmlns:x=\"urn:x\"><jwr:other jwr:a=\"1\"/><x:keep/></w:settings>");
        const QByteArray kept = settingsWithRulerGuides(unknown, g);
        QVERIFY(kept.contains("<jwr:other jwr:a=\"1\"/><x:keep/>"));
        QVERIFY(settingsWithRulerGuides(kept, RulerGuideSet()).contains("<jwr:other jwr:a=\"1\"/><x:keep/>"));
        QCOMPARE(settingsRulerGuides(kept), g);
        // a prefix of ours taken by another namespace: the guides go under another prefix, and still read back
        const QByteArray taken = xmlDoc(QByteArray("<w:settings ") + kW + " xmlns:jwr=\"urn:not:ours\"><w:zoom w:percent=\"100\"/></w:settings>");
        const QByteArray moved = settingsWithRulerGuides(taken, g);
        QVERIFY2(moved.contains("xmlns:jwg=") && moved.contains("mc:Ignorable=\"jwg\""), moved.constData());
        QCOMPARE(settingsRulerGuides(moved), g);
    }

    // What a file's guides are read as: the namespace decides (not the prefix), in range, no more than the limit, junk and repeats dropped, unknown attributes ignored.
    void rulerGuidesReadFromAHostileFileAreBounded()
    {
        const QByteArray head = QByteArray("<w:settings ") + kW + " xmlns:a=\"http://jeffoffice.com/ns/write/2026\" xmlns:b=\"urn:other\">";
        auto read = [&](const QByteArray &body) { return settingsRulerGuides(xmlDoc(head + body + "</w:settings>")); };
        // another prefix for our namespace reads; our prefix for another namespace does not
        QCOMPARE(read("<a:rulerGuides><a:guide dir=\"h\" at=\"10\"/></a:rulerGuides>").h, QVector<double>{10});
        QVERIFY(read("<b:rulerGuides><b:guide dir=\"h\" at=\"10\"/></b:rulerGuides>").isEmpty());
        QVERIFY(read("<a:rulerGuides><b:guide dir=\"h\" at=\"10\"/></a:rulerGuides>").isEmpty());
        QVERIFY(read("<a:rulerGuides><a:guide a:dir=\"h\" a:at=\"10\"/></a:rulerGuides>").isEmpty());
        // junk is dropped, in range is kept, unknown attributes and children are ignored
        const RulerGuideSet g = read("<a:rulerGuides><a:guide dir=\"h\" at=\"nan\"/><a:guide dir=\"h\" at=\"inf\"/><a:guide dir=\"h\" at=\"1e999\"/><a:guide dir=\"h\" at=\"\"/><a:guide dir=\"x\" at=\"5\"/>"
                                     "<a:guide at=\"5\"/><a:guide dir=\"h\" at=\"-40\"/><a:guide dir=\"v\" at=\"99999\" color=\"red\"><a:deep><a:guide dir=\"h\" at=\"7\"/></a:deep></a:guide>"
                                     "<a:guide dir=\"h\" at=\"36\"/><a:guide dir=\"h\" at=\"36\"/><a:guide dir=\"v\" at=\"36\"/><a:other/></a:rulerGuides>");
        QCOMPARE(g.h, (QVector<double>{0, 36}));
        QCOMPARE(g.v, (QVector<double>{kFarthestRulerGuide, 36}));
        // the first element of the kind is the one
        QCOMPARE(read("<a:rulerGuides><a:guide dir=\"h\" at=\"1\"/></a:rulerGuides><a:rulerGuides><a:guide dir=\"h\" at=\"2\"/></a:rulerGuides>").h, QVector<double>{1});
        // not too many, in the order the file has them
        QByteArray many = "<a:rulerGuides>";
        for (int i = 0; i < 1000; ++i) many += QByteArray("<a:guide dir=\"") + (i % 2 ? "v" : "h") + "\" at=\"" + QByteArray::number(i) + "\"/>";
        const RulerGuideSet capped = read(many + "</a:rulerGuides>");
        QCOMPARE(int(capped.h.size() + capped.v.size()), kMostRulerGuides);
        QCOMPARE(capped.h.first(), 0.0);
        // a part that is not XML, or is cut short, gives none
        QVERIFY(settingsRulerGuides("not xml at all").isEmpty());
        QVERIFY(settingsRulerGuides(head + "<a:rulerGuides><a:guide dir=\"h\" at=\"3\"/>").isEmpty());
        // and a part that cannot be read is not changed
        const QByteArray cut = head + "<w:zoom";
        RulerGuideSet one;
        one.h << 1;
        QCOMPARE(settingsWithRulerGuides(cut, one), cut);
    }

    // The .odt's one line of places keeps the same limits.
    void rulerGuidesLineOfTextKeepsTheSameLimits()
    {
        RulerGuideSet g;
        g.h << 36.5 << 0.1;
        g.v << 72 << 1.0 / 3;
        QCOMPARE(rulerGuidesText(g), QStringLiteral("h:36.5 h:0.1 v:72 v:0.3333333333333333"));
        QCOMPARE(rulerGuidesFromText(rulerGuidesText(g)), g);
        QVERIFY(rulerGuidesFromText(QStringLiteral("h:x v: :5 q:3 h:nan v:inf 7 h")).isEmpty());
        QCOMPARE(rulerGuidesFromText(QStringLiteral("h:-5 v:1e9 h:-5 h:2")).h, (QVector<double>{0, 2}));
        QCOMPARE(rulerGuidesFromText(QStringLiteral("h:-5 v:1e9")).v, QVector<double>{kFarthestRulerGuide});
        QString many;
        for (int i = 0; i < 1000; ++i) many += QStringLiteral("h:%1 ").arg(i);
        QCOMPARE(int(rulerGuidesFromText(many).h.size()), kMostRulerGuides);
        QCOMPARE(rulerGuidesFromText(QString(100000, QLatin1Char(' ')) + QStringLiteral("h:5")), RulerGuideSet());
        // any XML whitespace separates two places
        const RulerGuideSet apart = rulerGuidesFromText(QStringLiteral("h:1\tv:2\nh:3\r\nv:4  h:5"));
        QCOMPARE(apart.h, (QVector<double>{1, 3, 5}));
        QCOMPARE(apart.v, (QVector<double>{2, 4}));
    }

    // Many old elements of ours are replaced in one pass over the text: one element is left, and the work does not grow with the square of their number.
    void rulerGuidesRepeatedElementsAreReplacedInOnePass()
    {
        const char *ns = "http://jeffoffice.com/ns/write/2026";
        QByteArray part = xmlDoc(QByteArray("<w:settings ") + kW + " xmlns:jwr=\"" + ns + "\" xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\" mc:Ignorable=\"jwr\"><w:zoom w:percent=\"100\"/>");
        for (int i = 0; i < 20000; ++i) part += "<jwr:rulerGuides><jwr:guide dir=\"h\" at=\"" + QByteArray::number(i % 100) + "\"/></jwr:rulerGuides>";
        part += "<w:compat/></w:settings>";
        RulerGuideSet g;
        g.v << 5;
        QElapsedTimer t;
        t.start();
        const QByteArray out = settingsWithRulerGuides(part, g);
        // A loose limit: this guards against a blow-up, not a busy machine.
        QVERIFY2(t.elapsed() < 20000, qPrintable(QString::number(t.elapsed())));
        QCOMPARE(out.count("<jwr:rulerGuides>"), 1);
        QVERIFY(out.contains("<w:zoom w:percent=\"100\"/>") && out.contains("<w:compat/>"));
        QCOMPARE(settingsRulerGuides(out), g);
        QVERIFY(out.size() < 1000);
    }

    // The cut is made where the reader counted: markup in an earlier child that has a '>' in it (a quoted value, a comment, CDATA, an instruction) moves nothing, and the other children stay byte for byte.
    void rulerGuidesCutAgreesWithTheReaderAfterTrickyMarkup()
    {
        const char *ns = "http://jeffoffice.com/ns/write/2026";
        const QByteArray head = QByteArray("<w:settings ") + kW + " xmlns:jwr=\"" + ns + "\" xmlns:x=\"urn:x\" xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\" mc:Ignorable=\"jwr\">";
        const QList<QByteArray> earlier = {QByteArray("<x:a n=\"1>2\" m='>'/>"), QByteArray("<x:a n=\"1>2\"><x:b q='>>'/></x:a>"), QByteArray("<!-- <x:a> > --><x:a/>"),
                                           QByteArray("<x:a><!-- > <w:zoom/> --></x:a>"), QByteArray("<x:a><![CDATA[ <x:b> > </x:a> ]]></x:a>"), QByteArray("<x:a/><?p a > b?>"),
                                           QByteArray("<x:a><?p <jwr:rulerGuides> ?></x:a>")};
        RulerGuideSet before, after;
        before.h << 11;
        after.v << 22 << 33;
        for (const QByteArray &e : earlier) {
            const QByteArray prefix = head + e + "<w:zoom w:percent=\"100\"/>";
            const QByteArray later = "<w:compat/><x:z/></w:settings>";
            const QByteArray input = xmlDoc(prefix + "<jwr:rulerGuides><jwr:guide dir=\"h\" at=\"11\"/></jwr:rulerGuides>" + later);
            QCOMPARE(settingsRulerGuides(input), before);
            const QByteArray out = settingsWithRulerGuides(input, after);
            QVERIFY2(out.startsWith(xmlDoc(prefix)), e.constData());
            QCOMPARE(out.count("<jwr:rulerGuides>"), 1 + e.count("<jwr:rulerGuides>"));
            QCOMPARE(settingsRulerGuides(out), after);
            QCOMPARE(out, xmlDoc(prefix + "<w:compat/><x:z/><jwr:rulerGuides><jwr:guide dir=\"v\" at=\"22\"/><jwr:guide dir=\"v\" at=\"33\"/></jwr:rulerGuides></w:settings>"));
            // and taken away: only the element goes
            QCOMPARE(settingsWithRulerGuides(input, RulerGuideSet()), xmlDoc(prefix + later));
        }
        // a part the scan cannot place things in (a document type) or that is not UTF-8 is not changed
        const QByteArray doctype = xmlDoc(QByteArray("<!DOCTYPE w:settings [<!ENTITY e \"v\">]>") + head + "<w:zoom/></w:settings>");
        QCOMPARE(settingsWithRulerGuides(doctype, after), doctype);
        QByteArray latin = doctype;
        latin.replace("<!DOCTYPE w:settings [<!ENTITY e \"v\">]>", "").replace("UTF-8", "ISO-8859-1");
        QCOMPARE(settingsWithRulerGuides(latin, after), latin);
    }

    // The root's start tag keeps the file's own text for everything that is not added: quotes, order, an ignorable list, and a value that is not ASCII.
    void rulerGuidesRootTagKeepsItsOwnAttributeText()
    {
        const QByteArray w = "xmlns:w='http://schemas.openxmlformats.org/wordprocessingml/2006/main'";
        const QByteArray mc = "xmlns:mc = 'http://schemas.openxmlformats.org/markup-compatibility/2006'";
        const QByteArray attrs[] = {QByteArray("w:note='caf\xc3\xa9 \"q\" &amp;'"), mc, QByteArray("xmlns:m='urn:x:m'"), w, QByteArray("xmlns:r\n='urn:r'"), QByteArray("w:other=\"1\"")};
        QByteArray tag = "<w:settings";
        for (const QByteArray &a : attrs) tag += " " + a;
        tag += " mc:Ignorable = 'm'";
        const QByteArray input = xmlDoc(tag + "><w:zoom w:percent=\"100\"/></w:settings>");
        RulerGuideSet g;
        g.h << 40;
        const QByteArray out = settingsWithRulerGuides(input, g);
        for (const QByteArray &a : attrs) QVERIFY2(out.contains(" " + a), a.constData());
        QVERIFY2(out.contains("mc:Ignorable = 'm jwr'") && out.contains("xmlns:jwr=\"http://jeffoffice.com/ns/write/2026\""), out.constData());
        QVERIFY(out.contains("<w:zoom w:percent=\"100\"/><jwr:rulerGuides>"));
        QCOMPARE(settingsRulerGuides(out), g);
        // a root with no list, and one that closes itself, also keep what they had
        const QByteArray plain = xmlDoc("<w:settings w:a='x' " + w + "/>");
        const QByteArray made = settingsWithRulerGuides(plain, g);
        QVERIFY2(made.contains(" w:a='x' " + w) && made.endsWith("</jwr:rulerGuides></w:settings>"), made.constData());
        QCOMPARE(settingsRulerGuides(made), g);
    }

    // evenAndOddHeaders goes in the place the settings' schema gives it, is put right if it is there, and goes out when off.
    void evenAndOddHeadersAreSetInTheSettings()
    {
        const QByteArray settings = xmlDoc(QByteArray("<w:settings ") + kW + "><w:zoom w:percent=\"100\"/><w:defaultTabStop w:val=\"720\"/><w:characterSpacingControl w:val=\"doNotCompress\"/><w:compat/></w:settings>");
        QByteArray on = settingsWithEvenAndOddHeaders(settings, true);
        QVERIFY2(on.contains("<w:evenAndOddHeaders/>"), on.constData());
        QVERIFY(on.indexOf("<w:defaultTabStop") < on.indexOf("<w:evenAndOddHeaders/>"));
        QVERIFY(on.indexOf("<w:evenAndOddHeaders/>") < on.indexOf("<w:characterSpacingControl"));
        QCOMPARE(settingsWithEvenAndOddHeaders(on, true), on);
        QVERIFY(!settingsWithEvenAndOddHeaders(on, false).contains("evenAndOddHeaders"));
        QCOMPARE(settingsWithEvenAndOddHeaders(settings, false), settings);
        // One that says it is off is put right; the rest of the part is as it was.
        const QByteArray off = xmlDoc(QByteArray("<w:settings ") + kW + "><w:evenAndOddHeaders w:val=\"0\"/><w:compat/></w:settings>");
        QByteArray fixed = settingsWithEvenAndOddHeaders(off, true);
        QVERIFY(fixed.contains("<w:evenAndOddHeaders/>"));
        QVERIFY(!fixed.contains("w:val=\"0\""));
        QVERIFY(fixed.contains("<w:compat/>"));
        // With no settings, a minimal part that reads back.
        const QByteArray fresh = settingsWithEvenAndOddHeaders(QByteArray(), true);
        QVERIFY2(fresh.contains("<w:settings") && fresh.contains("<w:evenAndOddHeaders/>"), fresh.constData());
        QCOMPARE(settingsWithEvenAndOddHeaders(QByteArray(), false), QByteArray());
        // A part with none of the later elements puts it last.
        const QByteArray bare = xmlDoc(QByteArray("<w:settings ") + kW + "><w:zoom w:percent=\"100\"/></w:settings>");
        const QByteArray last = settingsWithEvenAndOddHeaders(bare, true);
        QVERIFY(last.indexOf("<w:zoom") < last.indexOf("<w:evenAndOddHeaders/>"));
        QVERIFY(last.endsWith("</w:settings>"));
    }

    // Header and Footer are styles a document may lack and a person gets by making a header.
    void headerAndFooterStylesAreBuiltIn()
    {
        for (const char *id : {"Header", "Footer"}) {
            const Style s = builtinStyle(QString::fromLatin1(id));
            QCOMPARE(s.id, QString::fromLatin1(id));
            QCOMPARE(s.basedOn, QStringLiteral("Normal"));
            QVERIFY(s.pPr.tabs && s.pPr.tabs->size() == 2);
            QCOMPARE(s.pPr.tabs->at(0).val, QStringLiteral("center"));
            QCOMPARE(s.pPr.tabs->at(0).pos, 4680);
            QCOMPARE(s.pPr.tabs->at(1).val, QStringLiteral("right"));
            QCOMPARE(s.pPr.tabs->at(1).pos, 9360);
            QVERIFY(!s.qFormat);
        }
        // (A new document does not carry them until a header is made.)
        QVERIFY(!builtinStyleIds().contains(QStringLiteral("Header")));
    }

    // The drawn objects of a run: the pictures, rules, boxes, and text boxes of VML, with where they are set and how text goes round them; and the
    // pictures of DrawingML.
    void readsTheShapesOfARun()
    {
        const QByteArray ns = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:v=\"urn:schemas-microsoft-com:vml\" xmlns:o=\"urn:schemas-microsoft-com:office:office\" "
                              "xmlns:w10=\"urn:schemas-microsoft-com:office:word\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
                              "xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
                              "xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"";
        // A picture in the line.
        QVector<Shape> shapes = readShapes("<w:pict " + ns + "><v:shapetype id='t75'/><v:shape id='s1' type='#t75' style='width:54pt;height:36pt'><v:imagedata r:id='rId4' o:title=''/></v:shape></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QCOMPARE(shapes[0].kind, Shape::Picture);
        QVERIFY(!shapes[0].floating);
        QCOMPARE(shapes[0].embed, QStringLiteral("rId4"));
        QCOMPARE(shapes[0].width, 54.0);
        QCOMPARE(shapes[0].height, 36.0);
        // A picture set at a place, with the text going round it.
        shapes = readShapes("<w:pict " + ns + "><v:shape id='s2' style='position:absolute;margin-left:228.7pt;margin-top:61.25pt;width:198pt;height:142.5pt;z-index:251654144;mso-position-horizontal-relative:margin;mso-position-vertical-relative:page'><v:imagedata r:id='rId8'/><w10:wrap type='tight'/></v:shape></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QVERIFY(shapes[0].floating);
        QCOMPARE(shapes[0].left, 228.7);
        QCOMPARE(shapes[0].top, 61.25);
        QCOMPARE(shapes[0].hRel, Shape::Margin);
        QCOMPARE(shapes[0].vRel, Shape::Page);
        QCOMPARE(shapes[0].wrap, Shape::Tight);
        QVERIFY(!shapes[0].behind);
        // A picture with a negative z-index and a wrap that keeps text off is not behind the text (the text goes round it); one with no wrap is.
        shapes = readShapes("<w:pict " + ns + "><v:shape id='s8' style='position:absolute;margin-left:180pt;margin-top:5.1pt;width:309.7pt;height:220.5pt;z-index:-251657728'><v:imagedata r:id='rId8'/><w10:wrap type='tight'/></v:shape></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QCOMPARE(shapes[0].wrap, Shape::Tight);
        QVERIFY(!shapes[0].behind);
        shapes = readShapes("<w:pict " + ns + "><v:shape id='s9' style='position:absolute;margin-left:180pt;margin-top:5.1pt;width:309.7pt;height:220.5pt;z-index:-251657728'><v:imagedata r:id='rId8'/></v:shape></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QCOMPARE(shapes[0].wrap, Shape::WrapNone);
        QVERIFY(shapes[0].behind);
        shapes = readShapes("<w:pict " + ns + "><v:shape id='s9b' style='position:absolute;margin-left:180pt;margin-top:5.1pt;width:309.7pt;height:220.5pt;z-index:-251657728'><v:imagedata r:id='rId8'/><w10:wrap type='topAndBottom'/></v:shape></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QCOMPARE(shapes[0].wrap, Shape::TopBottom);
        QVERIFY(shapes[0].behind);
        // A shape filled with a picture stretched over it is what it is, with the picture as its fill: a box keeps its outline, and a text box its text (a tiled fill is not read).
        shapes = readShapes("<w:pict " + ns + "><v:rect id='s6' style='position:absolute;margin-left:-40pt;margin-top:1.8pt;width:81pt;height:45pt;z-index:251655168' stroked='f'><v:fill r:id='rId1' o:title='logo' type='frame'/></v:rect></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QCOMPARE(shapes[0].kind, Shape::Rect);
        QCOMPARE(shapes[0].fillEmbed, QStringLiteral("rId1"));
        QVERIFY(shapes[0].floating && !shapes[0].filled && !shapes[0].stroked);
        shapes = readShapes("<w:pict " + ns + "><v:rect id='s6b' style='position:absolute;width:81pt;height:45pt' strokecolor='#0000FF' strokeweight='2pt'><v:fill r:id='rId1' type='frame'/></v:rect></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QCOMPARE(shapes[0].kind, Shape::Rect);
        QCOMPARE(shapes[0].fillEmbed, QStringLiteral("rId1"));
        QVERIFY(!shapes[0].filled && shapes[0].stroked);
        QCOMPARE(shapes[0].strokeColor, QStringLiteral("0000FF"));
        QCOMPARE(shapes[0].strokeWeight, 2.0);
        shapes = readShapes("<w:pict " + ns + "><v:rect id='s6c' style='position:absolute;width:81pt;height:45pt'><v:fill r:id='rId1' type='frame'/><v:textbox><w:txbxContent><w:p><w:r><w:t>Over a picture</w:t></w:r></w:p></w:txbxContent></v:textbox></v:rect></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QCOMPARE(shapes[0].kind, Shape::TextBox);
        QVERIFY(shapes[0].textBox.contains("Over a picture"));
        QCOMPARE(shapes[0].fillEmbed, QStringLiteral("rId1"));
        shapes = readShapes("<w:pict " + ns + "><v:rect id='s7' style='position:absolute;width:81pt;height:45pt' fillcolor='red'><v:fill r:id='rId1' type='tile'/></v:rect></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QCOMPARE(shapes[0].kind, Shape::Rect);
        QVERIFY(shapes[0].fillEmbed.isEmpty());
        // A rule drawn as a filled rectangle behind the text, and a line from point to point.
        shapes = readShapes("<w:pict " + ns + "><v:rect id='s3' style='position:absolute;margin-left:1.5pt;margin-top:-2.25pt;width:543.75pt;height:1.4pt;z-index:-251657216' fillcolor='black' stroked='f' strokeweight='0'/></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QCOMPARE(shapes[0].kind, Shape::Rect);
        QVERIFY(shapes[0].behind && shapes[0].filled && !shapes[0].stroked);
        QCOMPARE(shapes[0].fillColor, QStringLiteral("000000"));
        QCOMPARE(shapes[0].top, -2.25);
        shapes = readShapes("<w:pict " + ns + "><v:line id='s4' style='position:absolute;left:0;text-align:left;z-index:5' from='-4.95pt,18.2pt' to='481.05pt,18.2pt' strokeweight='1.25pt'/></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QCOMPARE(shapes[0].kind, Shape::Line);
        QCOMPARE(shapes[0].x1, -4.95);
        QCOMPARE(shapes[0].x2, 481.05);
        QCOMPARE(shapes[0].y1, 18.2);
        QCOMPARE(shapes[0].strokeWeight, 1.25);
        QVERIFY(shapes[0].stroked);
        // A text box: its content as written, its insets, and no fill or line when it says so.
        shapes = readShapes("<w:pict " + ns + "><v:shape id='s5' type='#t202' style='position:absolute;margin-left:171.75pt;margin-top:.6pt;width:206.35pt;height:18pt' filled='f' stroked='f'><v:textbox inset='0,0,0,0'><w:txbxContent><w:p><w:r><w:t>Inside</w:t></w:r></w:p></w:txbxContent></v:textbox></v:shape></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QCOMPARE(shapes[0].kind, Shape::TextBox);
        QVERIFY(!shapes[0].filled && !shapes[0].stroked);
        QVERIFY(shapes[0].textBox.contains("Inside"));
        QCOMPARE(shapes[0].inset[0], 0.0);
        // A picture of DrawingML, set behind the text at a place from the page's edge.
        shapes = readShapes("<w:drawing " + ns + "><wp:anchor behindDoc='1' distT='0' distB='0' distL='114300' distR='114300'><wp:positionH relativeFrom='page'><wp:posOffset>127000</wp:posOffset></wp:positionH><wp:positionV relativeFrom='paragraph'><wp:align>top</wp:align></wp:positionV><wp:extent cx='2540000' cy='1270000'/><wp:wrapSquare wrapText='bothSides'/><wp:docPr id='1' name='p' descr='a logo'/><a:graphic><a:graphicData><pic:pic><pic:blipFill><a:blip r:embed='rId7'/></pic:blipFill></pic:pic></a:graphicData></a:graphic></wp:anchor></w:drawing>");
        QCOMPARE(int(shapes.size()), 1);
        QVERIFY(shapes[0].floating && !shapes[0].behind);   // (a square wrap casts a wall whatever the order: the text goes round it)
        QCOMPARE(shapes[0].embed, QStringLiteral("rId7"));
        QCOMPARE(shapes[0].width, 200.0);
        QCOMPARE(shapes[0].height, 100.0);
        QCOMPARE(shapes[0].left, 10.0);
        QCOMPARE(shapes[0].hRel, Shape::Page);
        QCOMPARE(shapes[0].vAlign, Shape::Start);
        QCOMPARE(shapes[0].wrap, Shape::Square);
        QCOMPARE(shapes[0].gapLeft, 9.0);
        QCOMPARE(shapes[0].alt, QStringLiteral("a logo"));
        QCOMPARE(shapes[0].z, 0);
        // Behind the text with the other wraps: tight is a wall as square is; one that keeps text off by its top and bottom, or none at all, stays behind the text.
        auto behindWith = [&](const QByteArray &wrap) {
            const QVector<Shape> one = readShapes("<w:drawing " + ns + "><wp:anchor behindDoc='1' distT='0' distB='0' distL='0' distR='0'><wp:positionH relativeFrom='page'><wp:posOffset>0</wp:posOffset></wp:positionH><wp:positionV relativeFrom='page'><wp:posOffset>0</wp:posOffset></wp:positionV><wp:extent cx='254000' cy='127000'/>" + wrap +
                                                  "<wp:docPr id='1' name='p'/><a:graphic><a:graphicData><pic:pic><pic:blipFill><a:blip r:embed='rId7'/></pic:blipFill></pic:pic></a:graphicData></a:graphic></wp:anchor></w:drawing>");
            return one.size() == 1 ? int(one[0].behind) : -1;
        };
        QCOMPARE(behindWith("<wp:wrapTight wrapText='bothSides'/>"), 0);
        QCOMPARE(behindWith("<wp:wrapTopAndBottom/>"), 1);
        QCOMPARE(behindWith("<wp:wrapNone/>"), 1);
        // Its height among the objects.
        shapes = readShapes("<w:drawing " + ns + "><wp:anchor behindDoc='0' relativeHeight='251658240' distT='0' distB='0' distL='0' distR='0'><wp:positionH relativeFrom='page'><wp:posOffset>0</wp:posOffset></wp:positionH><wp:positionV relativeFrom='page'><wp:posOffset>0</wp:posOffset></wp:positionV><wp:extent cx='254000' cy='127000'/><wp:wrapNone/><wp:docPr id='1' name='p'/><a:graphic><a:graphicData><pic:pic><pic:blipFill><a:blip r:embed='rId7'/></pic:blipFill></pic:pic></a:graphicData></a:graphic></wp:anchor></w:drawing>");
        QCOMPARE(int(shapes.size()), 1);
        QCOMPARE(shapes[0].z, 251658240);
        // A group's members, in its units: a coordinate space of 1000 by 500 over 100 by 50 points.
        shapes = readShapes("<w:pict " + ns + "><v:group id='g' style='position:absolute;margin-left:10pt;margin-top:20pt;width:100pt;height:50pt' coordsize='1000,500' coordorigin='0,0'><v:rect id='m' style='position:absolute;left:100;top:50;width:200;height:100' fillcolor='red'/></v:group></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QVERIFY(std::abs(shapes[0].left - 20) < 0.01 && std::abs(shapes[0].top - 25) < 0.01 && std::abs(shapes[0].width - 20) < 0.01 && std::abs(shapes[0].height - 10) < 0.01);
        QVERIFY(readShapes("not xml").isEmpty());
    }

    // A group inside a group: each shape of it is read once (the members of the outer group are not read again for each group in it), in the units of the groups it is in: the
    // outer group's coordinate space is 1000 by 500 over 100 by 50 points, the inner one's 40 by 20 over 400 by 200 of the outer's units.
    void readsEachShapeOfAGroupInAGroupOnce()
    {
        const QByteArray ns = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:v=\"urn:schemas-microsoft-com:vml\"";
        const QVector<Shape> shapes = readShapes("<w:pict " + ns + "><v:group id='g' style='position:absolute;margin-left:10pt;margin-top:20pt;width:100pt;height:50pt' coordsize='1000,500' coordorigin='0,0'>"
                                                 "<v:rect id='a' style='position:absolute;left:100;top:50;width:200;height:100' fillcolor='red'/>"
                                                 "<v:group id='n' style='position:absolute;left:400;top:200;width:400;height:200' coordsize='40,20' coordorigin='0,0'>"
                                                 "<v:rect id='b' style='position:absolute;left:10;top:5;width:20;height:10' fillcolor='blue'/></v:group>"
                                                 "<v:rect id='c' style='position:absolute;left:600;top:50;width:100;height:100' fillcolor='green'/></v:group></w:pict>");
        QCOMPARE(int(shapes.size()), 3);
        QVERIFY(std::abs(shapes[0].left - 20) < 0.01 && std::abs(shapes[0].top - 25) < 0.01 && std::abs(shapes[0].width - 20) < 0.01 && std::abs(shapes[0].height - 10) < 0.01);
        QVERIFY(std::abs(shapes[1].left - 60) < 0.01 && std::abs(shapes[1].top - 45) < 0.01 && std::abs(shapes[1].width - 20) < 0.01 && std::abs(shapes[1].height - 10) < 0.01);
        QVERIFY(std::abs(shapes[2].left - 70) < 0.01 && std::abs(shapes[2].top - 25) < 0.01);
    }

    // A line's turn and mirror are in its ends (a line has no frame of its own to turn about at draw time): a quarter turn
    // clockwise of a level segment about its middle makes a plumb one; a mirror of a steep one swaps its ends.
    void readsALineTurned()
    {
        const QByteArray ns = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:v=\"urn:schemas-microsoft-com:vml\"";
        QVector<Shape> shapes = readShapes("<w:pict " + ns + "><v:line id='l1' style='position:absolute;rotation:90' from='10pt,20pt' to='110pt,20pt'/></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QCOMPARE(shapes[0].kind, Shape::Line);
        QVERIFY(std::abs(shapes[0].x1 - 60) < 0.01 && std::abs(shapes[0].y1 - (-30)) < 0.01);
        QVERIFY(std::abs(shapes[0].x2 - 60) < 0.01 && std::abs(shapes[0].y2 - 70) < 0.01);
        QCOMPARE(shapes[0].rotation, 0.0);
        // A half turn swaps the ends.
        shapes = readShapes("<w:pict " + ns + "><v:line id='l2' style='position:absolute;rotation:180' from='10pt,20pt' to='110pt,40pt'/></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QVERIFY(std::abs(shapes[0].x1 - 110) < 0.01 && std::abs(shapes[0].y1 - 40) < 0.01);
        QVERIFY(std::abs(shapes[0].x2 - 10) < 0.01 && std::abs(shapes[0].y2 - 20) < 0.01);
        // A mirror across the segment's middle, no turn.
        shapes = readShapes("<w:pict " + ns + "><v:line id='l3' style='position:absolute;flip:x' from='10pt,20pt' to='110pt,40pt'/></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QVERIFY(std::abs(shapes[0].x1 - 110) < 0.01 && std::abs(shapes[0].y1 - 20) < 0.01);
        QVERIFY(std::abs(shapes[0].x2 - 10) < 0.01 && std::abs(shapes[0].y2 - 40) < 0.01);
        QVERIFY(!shapes[0].flipH && !shapes[0].flipV);
        // A mirror and a quarter turn after it: mirrored ends, then turned.
        shapes = readShapes("<w:pict " + ns + "><v:line id='l4' style='position:absolute;rotation:90;flip:x' from='1472,14543' to='1787,14543'/></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QVERIFY(std::abs(shapes[0].x1 - 1629.5) < 0.01 && std::abs(shapes[0].y1 - 14700.5) < 0.01);
        QVERIFY(std::abs(shapes[0].x2 - 1629.5) < 0.01 && std::abs(shapes[0].y2 - 14385.5) < 0.01);
        // None of it for a shape that is not a line: that one keeps its turn.
        shapes = readShapes("<w:pict " + ns + "><v:rect id='r1' style='position:absolute;left:0;top:0;width:10pt;height:20pt;rotation:90'/></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QCOMPARE(shapes[0].rotation, 90.0);
        // A line in a group: its ends carry the group's place, so the group's offset is not added to the line again beside them.
        shapes = readShapes("<w:pict " + ns + "><v:group id='g' style='position:absolute;margin-left:100pt;margin-top:50pt;width:20pt;height:20pt' coordsize='400,400' coordorigin='1000,1000'><v:line id='m' from='1000,1000' to='1400,1000'/></v:group></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QCOMPARE(shapes[0].kind, Shape::Line);
        QVERIFY(std::abs(shapes[0].x1 - 100) < 0.01 && std::abs(shapes[0].y1 - 50) < 0.01);
        QVERIFY(std::abs(shapes[0].x2 - 120) < 0.01 && std::abs(shapes[0].y2 - 50) < 0.01);
        QCOMPARE(shapes[0].left, 0.0);
        QCOMPARE(shapes[0].top, 0.0);
    }

    // A picture's cut edges (VML's crop attributes in sixty-five-thousandths, DrawingML's a:srcRect in thousandths of a percent), the color it makes clear
    // (chromakey), and its border (the sides' weights are in eighths of a point).
    void readsAPicturesCutEdgesClearColorAndBorder()
    {
        const QByteArray ns = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:v=\"urn:schemas-microsoft-com:vml\" xmlns:o=\"urn:schemas-microsoft-com:office:office\" "
                              "xmlns:w10=\"urn:schemas-microsoft-com:office:word\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
                              "xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
                              "xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"";
        QVector<Shape> shapes = readShapes("<w:pict " + ns + "><v:shape id='s1' type='#_x0000_t75' style='width:77.25pt;height:1in'><v:imagedata r:id='rId5' croptop='16384f' cropbottom='32768f' "
                                           "cropleft='10%' cropright='0.125' chromakey='black'/><w10:bordertop type='single' width='12'/><w10:borderleft type='single' width='12'/></v:shape></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QCOMPARE(shapes[0].kind, Shape::Picture);
        QVERIFY(std::abs(shapes[0].cropT - 0.25) < 1e-9);
        QVERIFY(std::abs(shapes[0].cropB - 0.5) < 1e-9);
        QVERIFY(std::abs(shapes[0].cropL - 0.1) < 1e-9);
        QVERIFY(std::abs(shapes[0].cropR - 0.125) < 1e-9);
        QCOMPARE(shapes[0].clearColor, QStringLiteral("000000"));
        QVERIFY(std::abs(shapes[0].borderWeight - 1.5) < 1e-9);
        // The other form of a picture (r:pict) is kept beside the picture's own (r:id); a picture that has only that one is that one.
        shapes = readShapes("<w:pict " + ns + "><v:shape id='sp' type='#_x0000_t75' style='width:54pt;height:36pt'><v:imagedata r:id='rId4' r:pict='rId5'/></v:shape></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QCOMPARE(shapes[0].embed, QStringLiteral("rId4"));
        QCOMPARE(shapes[0].pictEmbed, QStringLiteral("rId5"));
        shapes = readShapes("<w:pict " + ns + "><v:shape id='sq' type='#_x0000_t75' style='width:54pt;height:36pt'><v:imagedata r:pict='rId6'/></v:shape></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QCOMPARE(shapes[0].embed, QStringLiteral("rId6"));
        QCOMPARE(shapes[0].pictEmbed, QStringLiteral("rId6"));
        // A negative cut is room round the picture; a picture that says none is whole, with no clear color or border.
        shapes = readShapes("<w:pict " + ns + "><v:shape id='s2' type='#_x0000_t75' style='width:54pt;height:36pt'><v:imagedata r:id='rId5' croptop='-3277f' chromakey='#FFFFFF'/></v:shape></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QVERIFY(std::abs(shapes[0].cropT + 0.05) < 1e-4);
        QCOMPARE(shapes[0].cropL, 0.0);
        QCOMPARE(shapes[0].clearColor, QStringLiteral("FFFFFF"));
        shapes = readShapes("<w:pict " + ns + "><v:shape id='s3a' type='#_x0000_t75' style='width:54pt;height:36pt'><v:imagedata r:id='rId5' croptop='8192f' chromakey='white'/><w10:bordertop type='single' width='8'/></v:shape>"
                            "<v:shape id='s3' type='#_x0000_t75' style='width:54pt;height:36pt'><v:imagedata r:id='rId5'/></v:shape></w:pict>");
        QCOMPARE(int(shapes.size()), 2);
        QVERIFY(shapes[0].cropT > 0.1 && shapes[0].clearColor == QStringLiteral("FFFFFF") && shapes[0].borderWeight == 1.0);
        QCOMPARE(shapes[1].cropT + shapes[1].cropB + shapes[1].cropL + shapes[1].cropR, 0.0);
        QVERIFY(shapes[1].clearColor.isEmpty());
        QCOMPARE(shapes[1].borderWeight, 0.0);
        // A picture of DrawingML: the cut edges are of its blip fill.
        shapes = readShapes("<w:drawing " + ns + "><wp:inline><wp:extent cx='2540000' cy='1270000'/><wp:docPr id='1' name='p'/><a:graphic><a:graphicData><pic:pic><pic:blipFill><a:blip r:embed='rId7'/>"
                            "<a:srcRect l='10000' t='20000' r='5000' b='-2500'/><a:stretch><a:fillRect/></a:stretch></pic:blipFill></pic:pic></a:graphicData></a:graphic></wp:inline></w:drawing>");
        QCOMPARE(int(shapes.size()), 1);
        QVERIFY(std::abs(shapes[0].cropL - 0.1) < 1e-9 && std::abs(shapes[0].cropT - 0.2) < 1e-9);
        QVERIFY(std::abs(shapes[0].cropR - 0.05) < 1e-9 && std::abs(shapes[0].cropB + 0.025) < 1e-9);
        // (A cut that leaves nothing of the picture is read as none: it would draw nothing, and the file's frame is the one it means.)
        shapes = readShapes("<w:pict " + ns + "><v:shape id='s4' type='#_x0000_t75' style='width:54pt;height:36pt'><v:imagedata r:id='rId5' croptop='45000f' cropbottom='45000f'/></v:shape></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QCOMPARE(shapes[0].cropT + shapes[0].cropB, 0.0);
    }

    // The number of the drawing format's shape that a VML object is (from its type, or the o:spt of the shape type in the same element), text on a path
    // (a banner's lettering: the text, its font, and the shape's color and shadow), and a horizontal rule (its share of the text's width).
    void readsAShapeTypeTextOnAPathAndAHorizontalRule()
    {
        const QByteArray ns = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:v=\"urn:schemas-microsoft-com:vml\" xmlns:o=\"urn:schemas-microsoft-com:office:office\" "
                              "xmlns:w10=\"urn:schemas-microsoft-com:office:word\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"";
        QVector<Shape> shapes = readShapes("<w:pict " + ns + "><v:shape id='a' type='#_x0000_t19' style='position:absolute;margin-left:412.2pt;margin-top:-7.2pt;width:27pt;height:54pt' adj='-5898241'/></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QCOMPARE(shapes[0].shapeType, 19);
        // The shape type of the same element says the number itself.
        shapes = readShapes("<w:pict " + ns + "><v:shapetype id='mine' coordsize='21600,21600' o:spt='85' adj='1800'/><v:shape id='b' type='#mine' style='width:25.2pt;height:54pt'/></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QCOMPARE(shapes[0].shapeType, 85);
        shapes = readShapes("<w:pict " + ns + "><v:rect id='c' style='width:10pt;height:10pt'/></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QCOMPARE(shapes[0].shapeType, 0);
        // Text on a path.
        shapes = readShapes("<w:pict " + ns + "><v:shape id='w' type='#_x0000_t136' style='position:absolute;margin-left:14.4pt;margin-top:0;width:121.4pt;height:32.4pt' fillcolor='black' strokeweight='1.5pt'>"
                            "<v:shadow on='t' color='#969696' opacity='52429f' offset='1pt,2pt'/><v:textpath style='font-family:&quot;Arial Black&quot;;font-style:italic;v-text-kern:t' trim='t' fitpath='t' string='LTIMP'/></v:shape></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QCOMPARE(shapes[0].shapeType, 136);
        QCOMPARE(shapes[0].pathText, QStringLiteral("LTIMP"));
        QCOMPARE(shapes[0].pathFont, QStringLiteral("Arial Black"));
        QVERIFY(shapes[0].pathItalic && !shapes[0].pathBold);
        QCOMPARE(shapes[0].fillColor, QStringLiteral("000000"));
        QCOMPARE(shapes[0].strokeWeight, 1.5);
        QVERIFY(shapes[0].shadow);
        QCOMPARE(shapes[0].shadowColor, QStringLiteral("969696"));
        QVERIFY(std::abs(shapes[0].shadowX - 1) < 1e-9 && std::abs(shapes[0].shadowY - 2) < 1e-9);
        // A text path that is off is not one, beside one that is (so a reader that read none would fail on the first); a bold one is bold; no shadow is none.
        shapes = readShapes("<w:pict " + ns + "><v:shape id='x1' type='#_x0000_t136' style='width:100pt;height:20pt'><v:shadow on='t' offset='3pt'/><v:textpath style='font-family:Arial;font-weight:bold' string='shown'/></v:shape>"
                            "<v:shape id='x2' type='#_x0000_t136' style='width:100pt;height:20pt'><v:textpath on='f' style='font-family:Arial;font-weight:bold' string='off'/></v:shape></w:pict>");
        QCOMPARE(int(shapes.size()), 2);
        QCOMPARE(shapes[0].pathText, QStringLiteral("shown"));
        QVERIFY(shapes[0].pathBold && !shapes[0].pathItalic && shapes[0].shadow);
        QVERIFY(shapes[1].pathText.isEmpty() && !shapes[1].shadow);
        // A horizontal rule: its share of the text's width in tenths of a percent (960 is 96 percent); none given and no width is all of it; a width and no
        // share is that width.
        shapes = readShapes("<w:pict " + ns + "><v:rect id='h1' style='width:110.25pt;height:1pt;flip:y' o:hrpct='960' o:hralign='center' o:hrstd='t' o:hrnoshade='t' o:hr='t' fillcolor='black' stroked='f'/></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QVERIFY(shapes[0].rule && !shapes[0].floating);
        QCOMPARE(shapes[0].rulePercent, 96.0);
        QCOMPARE(shapes[0].hAlign, Shape::Center);
        QCOMPARE(shapes[0].height, 1.0);
        shapes = readShapes("<w:pict " + ns + "><v:rect id='h2' style='width:0;height:2.25pt' o:hralign='center' o:hrstd='t' o:hr='t' fillcolor='gray' stroked='f'/></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QVERIFY(shapes[0].rule);
        QCOMPARE(shapes[0].rulePercent, 100.0);
        QCOMPARE(shapes[0].fillColor, QStringLiteral("808080"));
        shapes = readShapes("<w:pict " + ns + "><v:rect id='h3' style='width:200pt;height:1pt' o:hr='t' o:hrpct='0'/></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QVERIFY(shapes[0].rule);
        QCOMPARE(shapes[0].rulePercent, 0.0);
        QCOMPARE(shapes[0].width, 200.0);
        // A rectangle that is not a rule, beside one that is.
        shapes = readShapes("<w:pict " + ns + "><v:rect id='h4' style='width:200pt;height:1pt'/><v:rect id='h5' style='width:200pt;height:1pt' o:hr='t'/></w:pict>");
        QCOMPARE(int(shapes.size()), 2);
        QVERIFY(!shapes[0].rule && shapes[1].rule);
    }

    // A fill's opacity (a number, a percent, or sixty-five-thousandths) is how much of the fill shows; a picture's gain is its contrast and its black level, doubled, its brightness.
    void readsAFillsOpacityAndAPicturesGainAndBlackLevel()
    {
        const QByteArray ns = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:v=\"urn:schemas-microsoft-com:vml\" xmlns:o=\"urn:schemas-microsoft-com:office:office\" "
                              "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"";
        auto fillOf = [&](const char *opacity) {
            const QVector<Shape> shapes = readShapes("<w:pict " + ns + "><v:rect id='f' style='width:10pt;height:10pt' fillcolor='red'><v:fill opacity='" + QByteArray(opacity) + "'/></v:rect></w:pict>");
            return shapes.size() == 1 && shapes[0].filled ? shapes[0].fillOpacity : -1.0;
        };
        QVERIFY(std::abs(fillOf(".5") - 0.5) < 1e-9);
        QVERIFY(std::abs(fillOf("25%") - 0.25) < 1e-9);
        QVERIFY(std::abs(fillOf("16384f") - 0.25) < 1e-9);
        QCOMPARE(fillOf("1"), 1.0);
        QCOMPARE(fillOf("word"), 1.0);
        QCOMPARE(fillOf("1e999"), 1.0);
        // (No opacity at all, and a fill that is clear, are as they were.)
        QCOMPARE(readShapes("<w:pict " + ns + "><v:rect id='g' style='width:10pt;height:10pt' fillcolor='red'/></w:pict>")[0].fillOpacity, 1.0);
        QVERIFY(!readShapes("<w:pict " + ns + "><v:rect id='h' style='width:10pt;height:10pt' fillcolor='red'><v:fill opacity='0'/></v:rect></w:pict>")[0].filled);
        QVector<Shape> shapes = readShapes("<w:pict " + ns + "><v:shape id='p' type='#_x0000_t75' style='width:54pt;height:36pt'><v:imagedata r:id='rId4' gain='19661f' blacklevel='22938f'/></v:shape></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QVERIFY(std::abs(shapes[0].contrast + 0.7) < 1e-3 && std::abs(shapes[0].bright - 0.7) < 1e-3);
        // A gain above one is more contrast (2 is half way to the most); a black level below zero is darker; neither said is none; a word is none.
        shapes = readShapes("<w:pict " + ns + "><v:shape id='q' type='#_x0000_t75' style='width:54pt;height:36pt'><v:imagedata r:id='rId4' gain='2' blacklevel='-0.1'/></v:shape></w:pict>");
        QVERIFY(std::abs(shapes[0].contrast - 0.5) < 1e-9 && std::abs(shapes[0].bright + 0.2) < 1e-9);
        shapes = readShapes("<w:pict " + ns + "><v:shape id='r' type='#_x0000_t75' style='width:54pt;height:36pt'><v:imagedata r:id='rId4' gain='lots' blacklevel='1e999'/></v:shape></w:pict>");
        QVERIFY(shapes[0].contrast == 0 && shapes[0].bright == 0);
        // One of the two alone is not a washout, and is as the picture is.
        shapes = readShapes("<w:pict " + ns + "><v:shape id='s' type='#_x0000_t75' style='width:54pt;height:36pt'><v:imagedata r:id='rId4' gain='61604f'/></v:shape></w:pict>");
        QVERIFY(shapes[0].contrast == 0 && shapes[0].bright == 0);
    }

    // The way a text box's words run is in the style of its text box: a vertical layout flow reads down, with the bottom-to-top alternate it reads up, and either alone is none.
    void readsATextBoxsLayoutFlow()
    {
        const QByteArray ns = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:v=\"urn:schemas-microsoft-com:vml\" xmlns:o=\"urn:schemas-microsoft-com:office:office\"";
        auto flowOf = [&](const char *style) {
            const QVector<Shape> shapes = readShapes("<w:pict " + ns + "><v:shape id='t' type='#_x0000_t202' style='position:absolute;width:18pt;height:160pt'><v:textbox style='" + QByteArray(style) +
                                                     "'><w:txbxContent><w:p><w:r><w:t>Tab</w:t></w:r></w:p></w:txbxContent></v:textbox></v:shape></w:pict>");
            return shapes.size() == 1 && shapes[0].kind == Shape::TextBox ? shapes[0].textFlow : -1;
        };
        QCOMPARE(flowOf("layout-flow:vertical"), 1);
        QCOMPARE(flowOf("layout-flow:vertical;mso-layout-flow-alt:bottom-to-top;mso-next-textbox:#_x0000_s2115"), 2);
        QCOMPARE(flowOf("mso-next-textbox:#a;LAYOUT-FLOW: Vertical"), 1);
        QCOMPARE(flowOf("mso-layout-flow-alt:bottom-to-top"), 0);
        QCOMPARE(flowOf("layout-flow:horizontal"), 0);
        QCOMPARE(flowOf(""), 0);
    }

    // The sides a picture's border is set on (each with its weight; the others have none), the color it is drawn in ("this" is the picture's own line color), and a shape's own
    // numbers (a list in which an empty place or a word is not a number).
    void readsAPicturesBorderSidesAndColorAndAShapesNumbers()
    {
        const QByteArray ns = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:v=\"urn:schemas-microsoft-com:vml\" xmlns:o=\"urn:schemas-microsoft-com:office:office\" "
                              "xmlns:w10=\"urn:schemas-microsoft-com:office:word\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"";
        QVector<Shape> shapes = readShapes("<w:pict " + ns + "><v:shape id='b' type='#_x0000_t75' style='width:54pt;height:36pt' o:bordertopcolor='#FF0000' o:borderleftcolor='this'><v:imagedata r:id='rId4'/>"
                                           "<w10:bordertop type='single' width='12'/><w10:borderbottom type='double' width='24'/><w10:borderleft type='none' width='40'/></v:shape></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QVERIFY(std::abs(shapes[0].borderSides[0] - 1.5) < 1e-9);   // top
        QCOMPARE(shapes[0].borderSides[1], 0.0);                    // left: none
        QVERIFY(std::abs(shapes[0].borderSides[2] - 3.0) < 1e-9);   // bottom
        QCOMPARE(shapes[0].borderSides[3], 0.0);                    // right: not said
        QVERIFY(std::abs(shapes[0].borderWeight - 3.0) < 1e-9);
        QCOMPARE(shapes[0].borderColor, QStringLiteral("FF0000"));
        // "this" is the shape's line color; none said is black.
        shapes = readShapes("<w:pict " + ns + "><v:shape id='b' type='#_x0000_t75' style='width:54pt;height:36pt' strokecolor='#0000FF' o:bordertopcolor='this'><v:imagedata r:id='rId4'/><w10:bordertop type='single' width='8'/></v:shape></w:pict>");
        QCOMPARE(shapes[0].borderColor, QStringLiteral("0000FF"));
        shapes = readShapes("<w:pict " + ns + "><v:shape id='b' type='#_x0000_t75' style='width:54pt;height:36pt'><v:imagedata r:id='rId4'/><w10:bordertop type='single' width='8'/></v:shape></w:pict>");
        QCOMPARE(shapes[0].borderColor, QStringLiteral("000000"));
        // The numbers of a shape.
        shapes = readShapes("<w:pict " + ns + "><v:shape id='a' type='#_x0000_t19' style='width:27pt;height:54pt' adj='-5898241,,3,word,1e999'/></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QCOMPARE(int(shapes[0].adjust.size()), 5);
        QCOMPARE(shapes[0].adjust[0], -5898241.0);
        QVERIFY(std::isnan(shapes[0].adjust[1]) && std::isnan(shapes[0].adjust[3]) && std::isnan(shapes[0].adjust[4]));
        QCOMPARE(shapes[0].adjust[2], 3.0);
    }

    // Numbers a file may give that are not numbers, or are beyond any page, are no cut, no border, no share past all the width, and no number of a shape's: everything read is
    // finite and in the range a page could hold.
    void readsNumbersThatAreNotNumbersOrAreTooLarge()
    {
        const QByteArray ns = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:v=\"urn:schemas-microsoft-com:vml\" xmlns:o=\"urn:schemas-microsoft-com:office:office\" "
                              "xmlns:w10=\"urn:schemas-microsoft-com:office:word\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
                              "xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
                              "xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"";
        auto finite = [](const Shape &s) {
            for (const double v : {s.cropL, s.cropT, s.cropR, s.cropB, s.borderWeight, s.borderSides[0], s.borderSides[1], s.borderSides[2], s.borderSides[3], s.rulePercent, s.shadowX, s.shadowY, s.width, s.height, s.left, s.top})
                if (!std::isfinite(v)) return false;
            return true;
        };
        QVector<Shape> shapes = readShapes("<w:pict " + ns + "><v:shape id='s' type='#_x0000_t75' style='width:54pt;height:36pt'><v:imagedata r:id='rId4' croptop='nan' cropbottom='1e999f' cropleft='-1e999' cropright='inf%'/>"
                                           "<w10:bordertop type='single' width='nan'/><w10:borderleft type='single' width='1e308'/><w10:borderbottom type='single' width='-5'/></v:shape></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QVERIFY(finite(shapes[0]));
        for (const double cut : {shapes[0].cropL, shapes[0].cropT, shapes[0].cropR, shapes[0].cropB}) QVERIFY(cut >= -1 && cut <= 1);
        QVERIFY(shapes[0].cropT == 0.0 && shapes[0].cropR == 0.0);   // (words that are not numbers are no cut)
        QVERIFY(shapes[0].cropL + shapes[0].cropR < 0.98 && shapes[0].cropT + shapes[0].cropB < 0.98);
        QVERIFY(shapes[0].borderSides[0] == 0.0 && shapes[0].borderSides[1] == 100.0 && shapes[0].borderSides[2] == 0.0);   // (nan: none; too much: 100 points; below none: none)
        shapes = readShapes("<w:pict " + ns + "><v:rect id='r' style='width:1e999pt;height:nan' o:hr='t' o:hrpct='1e999' o:hralign='center' fillcolor='black'/></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QVERIFY(finite(shapes[0]));
        QVERIFY(shapes[0].rulePercent >= 0 && shapes[0].rulePercent <= 100);
        shapes = readShapes("<w:pict " + ns + "><v:rect id='r' style='width:50pt;height:1pt' o:hr='t' o:hrpct='nan'/></w:pict>");
        QVERIFY(finite(shapes[0]) && shapes[0].rulePercent == 0.0);
        shapes = readShapes("<w:drawing " + ns + "><wp:inline><wp:extent cx='2540000' cy='1270000'/><wp:docPr id='1' name='p'/><a:graphic><a:graphicData><pic:pic><pic:blipFill><a:blip r:embed='rId7'/>"
                            "<a:srcRect l='nan' t='1e999' r='-99999999' b='abc'/></pic:blipFill></pic:pic></a:graphicData></a:graphic></wp:inline></w:drawing>");
        QCOMPARE(int(shapes.size()), 1);
        QVERIFY(finite(shapes[0]));
        QVERIFY(shapes[0].cropL + shapes[0].cropR < 0.98 && shapes[0].cropT + shapes[0].cropB < 0.98);
        shapes = readShapes("<w:pict " + ns + "><v:shape id='a' type='#_x0000_t19' style='width:27pt;height:54pt' adj='1e999,-1e999,nan'/></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        for (const double v : shapes[0].adjust) QVERIFY(std::isnan(v) || std::abs(v) <= 1e9);
    }

    // The side the text goes on beside a wrap (DrawingML's wrapText, VML's side), and the room the wrap itself says (its own distances come before the object's).
    void readsWhichSideTheTextGoesOnAndTheRoomRound()
    {
        const QByteArray ns = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:v=\"urn:schemas-microsoft-com:vml\" xmlns:o=\"urn:schemas-microsoft-com:office:office\" "
                              "xmlns:w10=\"urn:schemas-microsoft-com:office:word\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
                              "xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
                              "xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"";
        auto drawing = [&](const QByteArray &wrap, const QByteArray &anchorAttributes = "distT='127000' distB='127000' distL='127000' distR='127000'") {
            const QByteArray xml = "<w:drawing " + ns + "><wp:anchor " + anchorAttributes + "><wp:positionH relativeFrom='column'><wp:posOffset>0</wp:posOffset></wp:positionH><wp:positionV relativeFrom='paragraph'><wp:posOffset>0</wp:posOffset></wp:positionV>"
                                   "<wp:extent cx='2540000' cy='1270000'/>" + wrap + "<wp:docPr id='1' name='p'/><a:graphic><a:graphicData><pic:pic><pic:blipFill><a:blip r:embed='rId7'/></pic:blipFill></pic:pic></a:graphicData></a:graphic></wp:anchor></w:drawing>";
            return readShapes(xml);
        };
        // Both sides is the default; left, right, and largest are read.
        QCOMPARE(drawing("<wp:wrapSquare wrapText='bothSides'/>")[0].side, Shape::SideBoth);
        QCOMPARE(drawing("<wp:wrapSquare/>")[0].side, Shape::SideBoth);
        QCOMPARE(drawing("<wp:wrapSquare wrapText='left'/>")[0].side, Shape::SideLeft);
        QCOMPARE(drawing("<wp:wrapSquare wrapText='right'/>")[0].side, Shape::SideRight);
        QCOMPARE(drawing("<wp:wrapTight wrapText='largest'><wp:wrapPolygon edited='0'><wp:start x='0' y='0'/></wp:wrapPolygon></wp:wrapTight>")[0].side, Shape::SideLargest);
        QCOMPARE(drawing("<wp:wrapThrough wrapText='right'><wp:wrapPolygon edited='0'><wp:start x='0' y='0'/></wp:wrapPolygon></wp:wrapThrough>")[0].side, Shape::SideRight);
        // The room: the object's distances are 10 points each; the wrap's own, where it has them, come first (3, 1, 4, 2 points: left, top, right, bottom).
        QVector<Shape> shapes = drawing("<wp:wrapSquare wrapText='bothSides' distT='12700' distB='25400' distL='38100' distR='50800'/>");
        QCOMPARE(shapes[0].gapLeft, 3.0);
        QCOMPARE(shapes[0].gapTop, 1.0);
        QCOMPARE(shapes[0].gapRight, 4.0);
        QCOMPARE(shapes[0].gapBottom, 2.0);
        // Tight has only the sides of its own; top and bottom stay the object's.
        shapes = drawing("<wp:wrapTight wrapText='bothSides' distL='38100' distR='50800'><wp:wrapPolygon edited='0'><wp:start x='0' y='0'/></wp:wrapPolygon></wp:wrapTight>");
        QCOMPARE(shapes[0].wrap, Shape::Tight);
        QCOMPARE(shapes[0].gapLeft, 3.0);
        QCOMPARE(shapes[0].gapRight, 4.0);
        QCOMPARE(shapes[0].gapTop, 10.0);
        QCOMPARE(shapes[0].gapBottom, 10.0);
        // Top and bottom: its own top and bottom.
        shapes = drawing("<wp:wrapTopAndBottom distT='12700' distB='25400'/>");
        QCOMPARE(shapes[0].wrap, Shape::TopBottom);
        QCOMPARE(shapes[0].gapTop, 1.0);
        QCOMPARE(shapes[0].gapBottom, 2.0);
        QCOMPARE(shapes[0].gapLeft, 10.0);
        // VML: the side of w10:wrap.
        auto vml = [&](const QByteArray &wrap) {
            return readShapes("<w:pict " + ns + "><v:shape id='s' style='position:absolute;margin-left:0;margin-top:0;width:54pt;height:36pt'><v:imagedata r:id='rId4'/>" + wrap + "</v:shape></w:pict>");
        };
        QCOMPARE(vml("<w10:wrap type='square'/>")[0].side, Shape::SideBoth);
        QCOMPARE(vml("<w10:wrap type='square' side='left'/>")[0].side, Shape::SideLeft);
        QCOMPARE(vml("<w10:wrap type='square' side='right'/>")[0].side, Shape::SideRight);
        QCOMPARE(vml("<w10:wrap type='tight' side='largest'/>")[0].side, Shape::SideLargest);
        QCOMPARE(vml("<w10:wrap type='tight' side='largest'/>")[0].wrap, Shape::Tight);
    }

    // What an object's position is measured from, including the strips of the page beside the margins.
    void readsTheStripsOfThePageThatPositionsAreMeasuredFrom()
    {
        const QByteArray ns = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:v=\"urn:schemas-microsoft-com:vml\" xmlns:o=\"urn:schemas-microsoft-com:office:office\" "
                              "xmlns:w10=\"urn:schemas-microsoft-com:office:word\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
                              "xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
                              "xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"";
        auto drawing = [&](const char *h, const char *v) {
            const QByteArray xml = "<w:drawing " + ns + "><wp:anchor distT='0' distB='0' distL='0' distR='0'><wp:positionH relativeFrom='" + QByteArray(h) + "'><wp:posOffset>12700</wp:posOffset></wp:positionH>"
                                   "<wp:positionV relativeFrom='" + QByteArray(v) + "'><wp:posOffset>25400</wp:posOffset></wp:positionV><wp:extent cx='254000' cy='127000'/><wp:wrapNone/>"
                                   "<wp:docPr id='1' name='p'/><a:graphic><a:graphicData><pic:pic><pic:blipFill><a:blip r:embed='rId7'/></pic:blipFill></pic:pic></a:graphicData></a:graphic></wp:anchor></w:drawing>";
            return readShapes(xml);
        };
        using R = Shape::Rel;
        struct Case { const char *h, *v; R hRel, vRel; };
        for (const Case &c : {Case{"margin", "margin", R::Margin, R::Margin}, Case{"page", "page", R::Page, R::Page}, Case{"column", "paragraph", R::Column, R::Paragraph},
                              Case{"character", "line", R::Character, R::LineOf}, Case{"leftMargin", "topMargin", R::LeftMargin, R::TopMargin},
                              Case{"rightMargin", "bottomMargin", R::RightMargin, R::BottomMargin}, Case{"insideMargin", "insideMargin", R::InsideMargin, R::InsideMargin},
                              Case{"outsideMargin", "outsideMargin", R::OutsideMargin, R::OutsideMargin}}) {
            const QVector<Shape> shapes = drawing(c.h, c.v);
            QCOMPARE(int(shapes.size()), 1);
            QVERIFY2(shapes[0].hRel == c.hRel, c.h);
            QVERIFY2(shapes[0].vRel == c.vRel, c.v);
        }
        // VML names them as it does.
        auto vml = [&](const char *h, const char *v) {
            return readShapes("<w:pict " + ns + "><v:rect id='s' style='position:absolute;margin-left:0;margin-top:0;width:54pt;height:36pt;mso-position-horizontal-relative:" + QByteArray(h) + ";mso-position-vertical-relative:" + QByteArray(v) + "'/></w:pict>");
        };
        struct VCase { const char *h, *v; R hRel, vRel; };
        for (const VCase &c : {VCase{"margin", "margin", R::Margin, R::Margin}, VCase{"page", "page", R::Page, R::Page}, VCase{"text", "text", R::Column, R::Column},
                               VCase{"char", "line", R::Character, R::LineOf}, VCase{"left-margin-area", "top-margin-area", R::LeftMargin, R::TopMargin},
                               VCase{"right-margin-area", "bottom-margin-area", R::RightMargin, R::BottomMargin}, VCase{"inner-margin-area", "inner-margin-area", R::InsideMargin, R::InsideMargin},
                               VCase{"outer-margin-area", "outer-margin-area", R::OutsideMargin, R::OutsideMargin}}) {
            const QVector<Shape> shapes = vml(c.h, c.v);
            QCOMPARE(int(shapes.size()), 1);
            QVERIFY2(shapes[0].hRel == c.hRel, c.h);
            QVERIFY2(shapes[0].vRel == c.vRel, c.v);
        }
    }

    // The numbers of a shape that are past what a page holds (or are not numbers) are brought into a range a page could be in.
    void shapeCoordinatesStayInRange()
    {
        const QByteArray ns = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:v=\"urn:schemas-microsoft-com:vml\" xmlns:o=\"urn:schemas-microsoft-com:office:office\" "
                              "xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" xmlns:w10=\"urn:schemas-microsoft-com:office:word\"";
        auto sane = [](const Shape &s) {
            for (double v : {s.left, s.top, s.width, s.height, s.x1, s.y1, s.x2, s.y2, s.rotation})
                if (!std::isfinite(v) || std::abs(v) > 1e6) return false;
            return true;
        };
        QVector<Shape> shapes = readShapes("<w:pict " + ns + "><v:rect id='a' style='position:absolute;margin-left:1e999pt;margin-top:-1e999pt;width:1e999pt;height:1e300pt;rotation:1e999' fillcolor='red'/></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QVERIFY2(sane(shapes[0]), qPrintable(QStringLiteral("left %1 top %2 width %3 height %4 rotation %5").arg(shapes[0].left).arg(shapes[0].top).arg(shapes[0].width).arg(shapes[0].height).arg(shapes[0].rotation)));
        shapes = readShapes("<w:pict " + ns + "><v:line id='b' style='position:absolute;left:0' from='1e999pt,-1e999pt' to='1e999pt,1e300pt'/></w:pict>");
        QCOMPARE(int(shapes.size()), 1);
        QVERIFY(sane(shapes[0]));
        shapes = readShapes("<w:pict " + ns + "><v:group id='g' style='position:absolute;margin-left:10pt;margin-top:20pt;width:100pt;height:50pt' coordsize='1e999,0' coordorigin='1e999,1e999'><v:rect id='m' style='position:absolute;left:100;top:50;width:200;height:100' fillcolor='red'/></v:group></w:pict>");
        for (const Shape &s : shapes) QVERIFY(sane(s));
    }

    // The notes of a footnotes part come with their Ids, types, and paragraphs.
    void readsTheNotesOfAPart()
    {
        const QByteArray part = xmlDoc(QByteArray("<w:footnotes ") + kW + R"(><w:footnote w:type="separator" w:id="-1"><w:p><w:r><w:separator/></w:r></w:p></w:footnote><w:footnote w:id="2"><w:p><w:pPr><w:pStyle w:val="FootnoteText"/></w:pPr><w:r><w:footnoteRef/></w:r><w:r><w:t xml:space="preserve"> note two</w:t></w:r></w:p><w:p><w:r><w:t>second paragraph</w:t></w:r></w:p></w:footnote></w:footnotes>)");
        QVector<NotePart> notes;
        QVERIFY(readNotes(part, &notes));
        QCOMPARE(int(notes.size()), 2);
        QCOMPARE(notes[0].id, -1);
        QCOMPARE(notes[0].type, QStringLiteral("separator"));
        QCOMPARE(notes[1].id, 2);
        QVERIFY(notes[1].type.isEmpty());
        QCOMPARE(int(notes[1].blocks.size()), 2);
        QCOMPARE(notes[1].blocks[0].para.content.first().tag, QStringLiteral("footnoteRef"));
        QCOMPARE(notes[1].blocks[1].para.content.first().text, QStringLiteral("second paragraph"));
        QVERIFY(!readNotes("<w:footnotes", &notes));
        // A part with more notes than the limit has the rest left out.
        QByteArray many = QByteArray("<w:footnotes ") + kW + ">";
        for (int i = 0; i < kMaxNotes + 50; ++i) many += "<w:footnote w:id=\"" + QByteArray::number(i + 1) + "\"><w:p/></w:footnote>";
        many += "</w:footnotes>";
        QVector<NotePart> capped;
        QVERIFY(readNotes(many, &capped));
        QCOMPARE(int(capped.size()), kMaxNotes);
    }

    // A notes part is written with the notes that changed rewritten and every other child as it was: the separators, the notes not named, and the declarations.
    void aNotesPartIsWrittenWithOnlyTheNotesThatChanged()
    {
        auto show = [](const QByteArray &x) { return QString::fromUtf8(x).replace(QLatin1Char('\r'), QLatin1Char(' ')).replace(QLatin1Char('\n'), QLatin1Char(' ')); };
        const QByteArray one = R"(<w:footnote w:type="separator" w:id="-1"><w:p><w:r><w:separator/></w:r></w:p></w:footnote>)";
        const QByteArray two = R"(<w:footnote w:type="continuationSeparator" w:id="0"><w:p><w:r><w:continuationSeparator/></w:r></w:p></w:footnote>)";
        const QByteArray note2 = R"(<w:footnote w:id="2" x:keep="yes"><w:p><w:r><w:footnoteRef/></w:r><w:r><w:t xml:space="preserve"> two  </w:t></w:r></w:p></w:footnote>)";
        const QByteArray note3 = R"(<w:footnote w:id="3"><w:p w:rsidR="00A1"><w:r><w:footnoteRef/></w:r><w:r><w:t>three</w:t></w:r></w:p></w:footnote>)";
        const QByteArray note4 = "<w:footnote w:id=\"4\"  >\n  <w:p><w:r><w:t>four</w:t></w:r></w:p>\n</w:footnote>";
        const QByteArray original = xmlDoc(QByteArray("<w:footnotes ") + kW + " xmlns:x=\"urn:x\"><!-- kept -->" + one + two + note2 + note3 + note4 + "</w:footnotes>");
        auto paragraph = [](const char *text) {
            QVector<Block> blocks;
            readBlocks(QByteArray("<w:ftr ") + kW + "><w:p><w:r><w:t>" + text + "</w:t></w:r></w:p></w:ftr>", &blocks);
            return blocks;
        };
        // Nothing changed: the part as it was.
        QCOMPARE(notesPartXml(original, false, NotesChange()), original);
        NotesChange change;
        change.replaced.insert(2, paragraph("TWO"));
        change.removed.insert(3);
        change.added.push_back({5, paragraph("five")});
        const QByteArray out = notesPartXml(original, false, change);
        QVERIFY(!out.isEmpty());
        // What is not named is the bytes it was, in its place.
        QVERIFY2(out.contains(one + two), qPrintable(show(out)));
        QVERIFY(out.contains(note4));
        QVERIFY2(out.contains(" xmlns:x=\"urn:x\""), qPrintable(show(out)));
        // The rewritten note keeps its own tag and attributes, and has the new paragraphs; the removed one is gone; the new one is last.
        QVERIFY2(out.contains("<w:footnote w:id=\"2\" x:keep=\"yes\"><w:p><w:r><w:t xml:space=\"preserve\">TWO</w:t></w:r></w:p></w:footnote>"), qPrintable(show(out)));
        QVERIFY(!out.contains("three"));
        QVERIFY(out.indexOf("four") < out.indexOf("five"));
        QVector<NotePart> read;
        QVERIFY(readNotes(out, &read));
        QCOMPARE(int(read.size()), 5);
        QCOMPARE(read[0].type, QStringLiteral("separator"));
        QCOMPARE(read[1].type, QStringLiteral("continuationSeparator"));
        QCOMPARE(read[2].id, 2);
        QCOMPARE(read[3].id, 4);
        QCOMPARE(read[4].id, 5);
        QCOMPARE(read[4].blocks[0].para.content[0].text, QStringLiteral("five"));
        // A note's element written as empty (<w:footnote w:id="6"/>) is rewritten with content.
        const QByteArray bare = xmlDoc(QByteArray("<w:footnotes ") + kW + "><w:footnote w:id=\"6\"/></w:footnotes>");
        NotesChange fill;
        fill.replaced.insert(6, paragraph("six"));
        const QByteArray filled = notesPartXml(bare, false, fill);
        QVERIFY2(filled.contains("<w:footnote w:id=\"6\"><w:p><w:r><w:t xml:space=\"preserve\">six</w:t></w:r></w:p></w:footnote>"), qPrintable(show(filled)));
        // Endnotes are the same with their own tags.
        const QByteArray ends = xmlDoc(QByteArray("<w:endnotes ") + kW + "><w:endnote w:id=\"1\"><w:p><w:r><w:t>one</w:t></w:r></w:p></w:endnote></w:endnotes>");
        NotesChange endChange;
        endChange.added.push_back({2, paragraph("two")});
        const QByteArray endOut = notesPartXml(ends, true, endChange);
        QVERIFY2(endOut.contains("<w:endnote w:id=\"2\"><w:p><w:r><w:t xml:space=\"preserve\">two</w:t></w:r></w:p></w:endnote></w:endnotes>"), qPrintable(show(endOut)));
        // Of two notes with one Id the first is the one that changes: the other is kept as it was.
        const QByteArray twice = xmlDoc(QByteArray("<w:footnotes ") + kW + "><w:footnote w:id=\"4\"><w:p><w:r><w:t>a</w:t></w:r></w:p></w:footnote><w:footnote w:id=\"4\"><w:p><w:r><w:t>b</w:t></w:r></w:p></w:footnote></w:footnotes>");
        NotesChange first;
        first.replaced.insert(4, paragraph("A"));
        const QByteArray edited = notesPartXml(twice, false, first);
        QVERIFY2(edited.contains("preserve\">A</w:t>") && !edited.contains("<w:t>a</w:t>") && edited.contains("<w:t>b</w:t>"), qPrintable(show(edited)));
        NotesChange gone;
        gone.removed.insert(4);
        const QByteArray left = notesPartXml(twice, false, gone);
        QVERIFY2(!left.contains("<w:t>a</w:t>") && left.contains("<w:t>b</w:t>"), qPrintable(show(left)));
        // A part that is not XML is not made over: nothing comes back.
        QVERIFY(notesPartXml("<w:footnotes", false, change).isEmpty());
    }

    // The notes of a part are matched by their Id and their type both: where a separator is numbered as a note is (a continuation separator and a note with one Id), the note is the
    // one that is rewritten or left out, and the separator is the bytes it was.
    void aNotesPartIsWrittenOnTheIdAndTheTypeBoth()
    {
        auto show = [](const QByteArray &x) { return QString::fromUtf8(x).replace(QLatin1Char('\r'), QLatin1Char(' ')).replace(QLatin1Char('\n'), QLatin1Char(' ')); };
        const QByteArray one = R"(<w:footnote w:type="separator" w:id="0"><w:p><w:r><w:separator/></w:r></w:p></w:footnote>)";
        const QByteArray two = R"(<w:footnote w:type="continuationSeparator" w:id="1"><w:p><w:r><w:continuationSeparator/></w:r></w:p></w:footnote>)";
        const QByteArray note1 = R"(<w:footnote w:id="1"><w:p><w:r><w:footnoteRef/></w:r><w:r><w:t>one</w:t></w:r></w:p></w:footnote>)";
        const QByteArray note0 = R"(<w:footnote w:id="0"><w:p><w:r><w:t>zero</w:t></w:r></w:p></w:footnote>)";
        const QByteArray original = xmlDoc(QByteArray("<w:footnotes ") + kW + ">" + one + two + note1 + note0 + "</w:footnotes>");
        auto paragraph = [](const char *text) {
            QVector<Block> blocks;
            readBlocks(QByteArray("<w:ftr ") + kW + "><w:p><w:r><w:t>" + text + "</w:t></w:r></w:p></w:ftr>", &blocks);
            return blocks;
        };
        NotesChange replace;
        replace.replaced.insert(1, paragraph("ONE"));
        const QByteArray out = notesPartXml(original, false, replace);
        QVERIFY2(out.contains(one + two), qPrintable(show(out)));
        QVERIFY2(out.contains("<w:footnote w:id=\"1\"><w:p><w:r><w:t xml:space=\"preserve\">ONE</w:t></w:r></w:p></w:footnote>"), qPrintable(show(out)));
        QVERIFY2(out.contains(note0), qPrintable(show(out)));
        NotesChange gone;
        gone.removed.insert(0);
        const QByteArray left = notesPartXml(original, false, gone);
        QVERIFY2(left.contains(one + two) && left.contains(note1) && !left.contains("zero"), qPrintable(show(left)));
    }

    // A notes part that is new has its separator and its continuation separator, as the program that reads it expects, and the notes made.
    void aNewNotesPartHasItsSeparators()
    {
        NotesChange change;
        QVector<Block> blocks;
        readBlocks(QByteArray("<w:ftr ") + kW + "><w:p><w:r><w:footnoteRef/></w:r><w:r><w:t xml:space=\"preserve\"> text</w:t></w:r></w:p></w:ftr>", &blocks);
        change.added.push_back({1, blocks});
        for (const bool endnotes : {false, true}) {
            const QByteArray part = notesPartXml(QByteArray(), endnotes, change);
            QVERIFY2(part.contains(endnotes ? "<w:endnotes " : "<w:footnotes "), part.constData());
            QVector<NotePart> read;
            QVERIFY(readNotes(part, &read));
            QCOMPARE(int(read.size()), 3);
            QCOMPARE(read[0].id, -1);
            QCOMPARE(read[0].type, QStringLiteral("separator"));
            QCOMPARE(read[1].id, 0);
            QCOMPARE(read[1].type, QStringLiteral("continuationSeparator"));
            QCOMPARE(read[2].id, 1);
            QVERIFY(read[2].type.isEmpty());
            QCOMPARE(read[2].blocks[0].para.content[0].tag, QStringLiteral("footnoteRef"));
            QVERIFY(part.contains(" xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\""));
        }
    }

    // The settings name the separator notes in the group the schema has for them, before what follows it, and are left as they were when they name them already.
    void theSettingsNameTheSeparatorNotes()
    {
        const QByteArray settings = xmlDoc(QByteArray("<w:settings ") + kW + "><w:zoom w:percent=\"100\"/><w:hdrShapeDefaults/><w:compat/><w:rsids/></w:settings>");
        const QByteArray foot = settingsWithNoteSeparators(settings, false);
        QVERIFY2(foot.contains("<w:footnotePr><w:footnote w:id=\"-1\"/><w:footnote w:id=\"0\"/></w:footnotePr>"), foot.constData());
        QVERIFY(foot.indexOf("<w:hdrShapeDefaults/>") < foot.indexOf("<w:footnotePr>"));
        QVERIFY(foot.indexOf("<w:footnotePr>") < foot.indexOf("<w:compat/>"));
        QCOMPARE(settingsWithNoteSeparators(foot, false), foot);
        const QByteArray both = settingsWithNoteSeparators(foot, true);
        QVERIFY2(both.contains("<w:endnotePr><w:endnote w:id=\"-1\"/><w:endnote w:id=\"0\"/></w:endnotePr>"), both.constData());
        QVERIFY(both.indexOf("</w:footnotePr>") < both.indexOf("<w:endnotePr>"));
        QVERIFY(both.indexOf("</w:endnotePr>") < both.indexOf("<w:compat/>"));
        // A group the settings state (the numbers' format) keeps what it says and gets the notes after it.
        const QByteArray styled = xmlDoc(QByteArray("<w:settings ") + kW + "><w:footnotePr><w:numFmt w:val=\"lowerRoman\"/></w:footnotePr><w:compat/></w:settings>");
        const QByteArray named = settingsWithNoteSeparators(styled, false);
        QVERIFY2(named.contains("<w:footnotePr><w:numFmt w:val=\"lowerRoman\"/><w:footnote w:id=\"-1\"/><w:footnote w:id=\"0\"/></w:footnotePr>"), named.constData());
        // One written empty is made to hold them.
        const QByteArray empty = xmlDoc(QByteArray("<w:settings ") + kW + "><w:footnotePr/></w:settings>");
        QVERIFY2(settingsWithNoteSeparators(empty, false).contains("<w:footnotePr><w:footnote w:id=\"-1\"/>"), settingsWithNoteSeparators(empty, false).constData());
        // No settings: a minimal part that reads back.
        const QByteArray fresh = settingsWithNoteSeparators(QByteArray(), false);
        QVERIFY2(fresh.contains("<w:settings") && fresh.contains("<w:footnotePr>"), fresh.constData());
        XmlTree tree;
        QVERIFY(tree.parse(fresh));
    }

    // A separator the part lacked is added with the Id the settings name it by (-1 and 0), and the notice with the Id above the others; none is added where another note has the Id, and none past
    // the highest Id there is.
    void aSeparatorAPartLackedIsAddedWithTheIdTheSettingsNameItBy()
    {
        auto words = [](const char *text) {
            QVector<Block> blocks;
            readBlocks(QByteArray("<w:ftr ") + kW + "><w:p><w:r><w:t>" + text + "</w:t></w:r></w:p></w:ftr>", &blocks);
            return blocks;
        };
        auto idsOf = [](const QByteArray &part) {
            QVector<int> ids;
            for (qsizetype at = part.indexOf("<w:footnote "); at >= 0; at = part.indexOf("<w:footnote ", at + 1)) {
                const qsizetype idAt = part.indexOf("w:id=\"", at);
                ids << part.mid(idAt + 6, part.indexOf('"', idAt + 6) - idAt - 6).toInt();
            }
            return ids;
        };
        const QByteArray sep = R"(<w:footnote w:type="separator" w:id="-1"><w:p><w:r><w:separator/></w:r></w:p></w:footnote>)";
        const QByteArray original = xmlDoc(QByteArray("<w:footnotes ") + kW + ">" + sep + R"(<w:footnote w:id="2"><w:p><w:r><w:t>two</w:t></w:r></w:p></w:footnote>)" + "</w:footnotes>");
        NotesChange change;
        change.separators.insert(QStringLiteral("continuationSeparator"), words("* * *"));
        change.separators.insert(QStringLiteral("continuationNotice"), words("More"));
        const QByteArray out = notesPartXml(original, false, change);
        QCOMPARE(idsOf(out), (QVector<int>{-1, 2, 0, 3}));
        QVERIFY(out.contains("w:type=\"continuationSeparator\" w:id=\"0\""));
        // An Id of the separators taken by another note: no separator is made to share it.
        const QByteArray taken = xmlDoc(QByteArray("<w:footnotes ") + kW + R"(><w:footnote w:id="0"><w:p><w:r><w:t>zero</w:t></w:r></w:p></w:footnote></w:footnotes>)");
        NotesChange only;
        only.separators.insert(QStringLiteral("continuationSeparator"), words("* * *"));
        QCOMPARE(idsOf(notesPartXml(taken, false, only)), (QVector<int>{0}));
        // The highest Id there can be: the notice is not given one past it.
        const QByteArray top = xmlDoc(QByteArray("<w:footnotes ") + kW + R"(><w:footnote w:id="2147483647"><w:p><w:r><w:t>last</w:t></w:r></w:p></w:footnote></w:footnotes>)");
        NotesChange notice;
        notice.separators.insert(QStringLiteral("continuationNotice"), words("More"));
        const QByteArray capped = notesPartXml(top, false, notice);
        QVERIFY(!capped.isEmpty());
        QVERIFY2(!capped.contains("-2147483648"), capped.constData());
        const QVector<int> ids = idsOf(capped);
        QCOMPARE(QSet<int>(ids.begin(), ids.end()).size(), int(ids.size()));
        // A new part whose added note has the highest Id: the notice is left out, not given that Id again.
        NotesChange fresh;
        fresh.added.push_back({2147483647, words("last")});
        fresh.separators.insert(QStringLiteral("continuationNotice"), words("More"));
        const QByteArray made = notesPartXml(QByteArray(), false, fresh);
        const QVector<int> madeIds = idsOf(made);
        QVERIFY2(!made.contains("continuationNotice"), made.constData());
        QCOMPARE(QSet<int>(madeIds.begin(), madeIds.end()).size(), int(madeIds.size()));
    }

    // What the commands that make captions, indexes, authorities, and bibliographies add is not a built-in style a document may name without defining; the settings that cannot take the
    // numbering are known.
    void theReferenceStylesAreNotBuiltIn()
    {
        for (const char *id : {"Caption", "TableofFigures", "TableofAuthorities", "Index1", "Index9", "IndexHeading", "TOAHeading", "Bibliography"}) {
            QVERIFY2(builtinStyle(QString::fromLatin1(id)).id.isEmpty(), id);
            QCOMPARE(referenceStyle(QString::fromLatin1(id)).id, QString::fromLatin1(id));
        }
        QVERIFY(referenceStyle(QStringLiteral("Normal")).id.isEmpty());
        QVERIFY(settingsAcceptNoteProperties(QByteArray()));
        QVERIFY(settingsAcceptNoteProperties(xmlDoc(QByteArray("<w:settings ") + kW + "><w:zoom w:percent=\"100\"/></w:settings>")));
        QVERIFY(!settingsAcceptNoteProperties(xmlDoc(QByteArray("<w:settings ") + kW + "/>")));
    }

    // The footnotes' columns are the settings' w15:footnoteColumns: written outside the group, read back, replaced, and removed when it is one column again.
    void theSettingsSayHowManyColumnsTheFootnotesAreSetIn()
    {
        const QByteArray settings = xmlDoc(QByteArray("<w:settings ") + kW + "><w:zoom w:percent=\"100\"/><w:footnotePr><w:numFmt w:val=\"lowerRoman\"/></w:footnotePr><w:compat/></w:settings>");
        NoteProperties p;
        p.format = QStringLiteral("lowerRoman");
        p.position = QStringLiteral("beneathText");
        p.columns = 2;
        const QByteArray out = settingsWithNoteProperties(settings, false, p);
        QVERIFY2(out.contains("footnoteColumns") && out.contains("w:val=\"2\"/></w:settings>"), out.constData());
        QCOMPARE(readNoteNumbering(out, "footnotePr").columns, 2);
        QCOMPARE(readNoteNumbering(out, "footnotePr").position, QStringLiteral("beneathText"));
        QCOMPARE(settingsWithNoteProperties(out, false, p), out);   // (written again as it was: one element)
        p.columns = 3;
        const QByteArray three = settingsWithNoteProperties(out, false, p);
        QCOMPARE(readNoteNumbering(three, "footnotePr").columns, 3);
        QCOMPARE(three.count("footnoteColumns"), 1);
        p.columns = 1;
        const QByteArray one = settingsWithNoteProperties(three, false, p);
        QVERIFY(!one.contains("footnoteColumns"));
        QCOMPARE(readNoteNumbering(one, "footnotePr").columns, 0);
        // (The endnotes have none.)
        NoteProperties e;
        e.columns = 2;
        QVERIFY(!settingsWithNoteProperties(settings, true, e).contains("footnoteColumns"));
    }

    // The mark a note's reference says follows it is the child of the run right after it, as a boolean attribute says so, and at most sixteen characters; a run of thousands of references is read
    // in time in proportion to their number.
    void aNoteMarkThatFollowsItsReferenceIsReadFromThatRunAlone()
    {
        auto shown = [&](const QByteArray &run) {
            Made m;
            m.body = "<w:p>" + run + "</w:p>";
            Document d;
            QStringList out;
            if (readDocx(m.build(), &d))
                for (const Inline &in : d.body[0].para.content)
                    if (in.kind == Inline::RunAtom && in.tag == QLatin1String("footnoteReference")) out << in.display;
            return out;
        };
        const QByteArray ref = "<w:r><w:footnoteReference w:id=\"2\" w:customMarkFollows=\"";
        QCOMPARE(shown(ref + "1\"/><w:t>*</w:t></w:r>"), QStringList{QStringLiteral("*")});
        QCOMPARE(shown(ref + "true\"/><w:t>*</w:t></w:r>"), QStringList{QStringLiteral("*")});
        QCOMPARE(shown(ref + "on\"/><w:t>*</w:t></w:r>"), QStringList{QStringLiteral("*")});
        QCOMPARE(shown(ref + "0\"/><w:t>*</w:t></w:r>"), QStringList{QStringLiteral("1")});
        QCOMPARE(shown(ref + "false\"/><w:t>*</w:t></w:r>"), QStringList{QStringLiteral("1")});
        QCOMPARE(shown(ref + "1\"/><w:br/><w:t>*</w:t></w:r>"), QStringList{QStringLiteral("1")});   // (only the child right after it)
        QCOMPARE(shown(ref + "1\"/><w:t>0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ</w:t></w:r>"), QStringList{QStringLiteral("0123456789ABCDEF")});
        auto steps = [&](int count) {
            Made m;
            QByteArray refs;
            for (int i = 0; i < count; ++i) refs += "<w:footnoteReference w:id=\"2\" w:customMarkFollows=\"1\"/>";
            m.body = "<w:p><w:r>" + refs + "</w:r></w:p>";
            Document d;
            const qint64 before = treeStepsForTest();
            return readDocx(m.build(), &d) ? treeStepsForTest() - before : qint64(-1);
        };
        const qint64 few = steps(2000), lots = steps(20000);
        QVERIFY2(few > 0 && lots < 12 * few, qPrintable(QStringLiteral("2,000 references %1 steps, 20,000 references %2 steps").arg(few).arg(lots)));
    }

    // A hostile count of footnote columns is kept to what the program writes and offers, and what is not a number is none.
    void hostileFootnoteColumnsAreKeptInsideTheLimit()
    {
        auto columnsOf = [&](const QByteArray &value) {
            return readNoteNumbering(xmlDoc(QByteArray("<w:settings ") + kW + " xmlns:w15=\"http://schemas.microsoft.com/office/word/2012/wordml\"><w15:footnoteColumns w:val=\"" + value + "\"/></w:settings>"), "footnotePr").columns;
        };
        QCOMPARE(columnsOf("-1"), 0);
        QCOMPARE(columnsOf("0"), 0);
        QCOMPARE(columnsOf("1"), 1);
        QCOMPARE(columnsOf("64"), 64);
        QCOMPARE(columnsOf("65"), 64);
        QCOMPARE(columnsOf("99999"), 64);
        QCOMPARE(columnsOf("junk"), 0);
        QCOMPARE(columnsOf("99999999999999999999"), 0);
        // The writer stops at the same number.
        NoteProperties p;
        p.columns = 1000;
        QCOMPARE(readNoteNumbering(settingsWithNoteProperties(xmlDoc(QByteArray("<w:settings ") + kW + "><w:zoom w:percent=\"100\"/></w:settings>"), false, p), "footnotePr").columns, columnsOf("99999"));
    }

    // The element is an extension: its namespace is declared on the root and listed as ignorable, whatever the part had.
    void theFootnoteColumnsElementIsAnIgnorableExtension()
    {
        NoteProperties p;
        p.columns = 2;
        auto written = [&](const QByteArray &root) { return settingsWithNoteProperties(xmlDoc(root + "><w:zoom w:percent=\"100\"/></w:settings>"), false, p); };
        const QByteArray plain = written(QByteArray("<w:settings ") + kW);
        const int rootEnd = plain.indexOf('>', plain.indexOf("<w:settings"));
        const QByteArray root = plain.mid(plain.indexOf("<w:settings"), rootEnd - plain.indexOf("<w:settings"));
        QVERIFY2(root.contains("xmlns:w15=\"http://schemas.microsoft.com/office/word/2012/wordml\"") && root.contains("xmlns:mc=") && root.contains("mc:Ignorable=\"w15\""), root.constData());
        QVERIFY(!plain.mid(rootEnd).contains("xmlns:w15"));
        QCOMPARE(readNoteNumbering(plain, "footnotePr").columns, 2);
        // A list that is there has it added, once; a namespace that is declared is not declared again.
        const QByteArray listed = written(QByteArray("<w:settings ") + kW + " xmlns:mc=\"http://schemas.openxmlformats.org/markup-compatibility/2006\" xmlns:w14=\"http://schemas.microsoft.com/office/word/2010/wordml\" mc:Ignorable=\"w14\"");
        QVERIFY2(listed.contains("mc:Ignorable=\"w14 w15\""), listed.constData());
        QCOMPARE(listed.count("xmlns:mc="), 1);
        const QByteArray again = settingsWithNoteProperties(listed, false, p);
        QCOMPARE(again.count("xmlns:w15="), 1);
        QCOMPARE(again.count("w14 w15\""), 1);   // (listed once)
        QCOMPARE(again.count("footnoteColumns"), 1);
    }

    // The numbering of the notes is written in the group the schema has for it, in the order its elements have, with the separator notes kept, and read back.
    void theSettingsSayHowTheNotesAreNumbered()
    {
        const QByteArray settings = xmlDoc(QByteArray("<w:settings ") + kW + "><w:zoom w:percent=\"100\"/><w:footnotePr><w:numFmt w:val=\"lowerRoman\"/><w:footnote w:id=\"-1\"/><w:footnote w:id=\"0\"/></w:footnotePr><w:compat/></w:settings>");
        NoteProperties p;
        p.format = QStringLiteral("upperLetter");
        p.start = 3;
        p.restart = QStringLiteral("eachSect");
        p.position = QStringLiteral("beneathText");
        const QByteArray out = settingsWithNoteProperties(settings, false, p);
        QVERIFY2(out.contains("<w:footnotePr><w:pos w:val=\"beneathText\"/><w:numFmt w:val=\"upperLetter\"/><w:numStart w:val=\"3\"/><w:numRestart w:val=\"eachSect\"/><w:footnote w:id=\"-1\"/><w:footnote w:id=\"0\"/></w:footnotePr><w:compat/>"),
                 out.constData());
        const NoteNumbering read = readNoteNumbering(out, "footnotePr");
        QCOMPARE(read.format, QStringLiteral("upperLetter"));
        QCOMPARE(read.start, 3);
        QCOMPARE(read.position, QStringLiteral("beneathText"));
        QCOMPARE(noteNumberRestart(out, "footnotePr"), QStringLiteral("eachSect"));
        QCOMPARE(settingsWithNoteProperties(out, false, p), out);
        // A group that is not there is made before what the schema puts after it, the footnotes' before the endnotes'.
        const QByteArray bare = xmlDoc(QByteArray("<w:settings ") + kW + "><w:zoom w:percent=\"100\"/><w:endnotePr><w:numFmt w:val=\"decimal\"/></w:endnotePr><w:compat/></w:settings>");
        const QByteArray made = settingsWithNoteProperties(bare, false, p);
        QVERIFY(made.indexOf("<w:footnotePr>") > made.indexOf("<w:zoom") && made.indexOf("<w:footnotePr>") < made.indexOf("<w:endnotePr>"));
        NoteProperties e;
        e.format = QStringLiteral("lowerRoman");
        e.position = QStringLiteral("docEnd");
        const QByteArray ends = settingsWithNoteProperties(bare, true, e);
        QVERIFY2(ends.contains("<w:endnotePr><w:pos w:val=\"docEnd\"/><w:numFmt w:val=\"lowerRoman\"/></w:endnotePr><w:compat/>"), ends.constData());
        QCOMPARE(ends.count("<w:endnotePr>"), 1);
        // No settings: a part that reads back.
        const QByteArray fresh = settingsWithNoteProperties(QByteArray(), true, e);
        XmlTree tree;
        QVERIFY(tree.parse(fresh));
        QCOMPARE(readNoteNumbering(fresh, "endnotePr").position, QStringLiteral("docEnd"));
    }

    // The fonts of a font table come with their alternates and kinds; a part of thousands of fonts is read in step with its size, and one that is
    // not XML (unclosed elements) is refused.
    void readsTheFontsOfAFontTable()
    {
        const QByteArray part = xmlDoc(QByteArray("<w:fonts ") + kW + R"(><w:font w:name="Palatino"><w:altName w:val="Book Antiqua"/><w:panose1 w:val="02040502050505030304"/><w:charset w:val="00"/><w:family w:val="roman"/><w:pitch w:val="variable"/></w:font><w:font w:name="Optima"><w:family w:val="auto"/></w:font><w:font w:name="Plain"/><w:font w:name="Dingbats"><w:charset w:val="02"/><w:family w:val="decorative"/><w:notTrueType/><w:pitch w:val="fixed"/></w:font></w:fonts>)");
        QVector<FontEntry> fonts;
        QVERIFY(readFonts(part, &fonts));
        QCOMPARE(int(fonts.size()), 4);
        QCOMPARE(fonts[0].name, QStringLiteral("Palatino"));
        QCOMPARE(fonts[0].alternate, QStringLiteral("Book Antiqua"));
        QCOMPARE(fonts[0].family, QStringLiteral("roman"));
        // (Its pitch, its PANOSE digits, and its character set, as written.)
        QCOMPARE(fonts[0].pitch, QStringLiteral("variable"));
        QCOMPARE(fonts[0].panose, QStringLiteral("02040502050505030304"));
        QCOMPARE(fonts[0].charset, QStringLiteral("00"));
        QCOMPARE(fonts[1].family, QStringLiteral("auto"));
        QVERIFY(fonts[1].alternate.isEmpty());
        QVERIFY(fonts[1].pitch.isEmpty() && fonts[1].panose.isEmpty() && fonts[1].charset.isEmpty());
        QVERIFY(fonts[2].family.isEmpty());
        QCOMPARE(fonts[3].charset, QStringLiteral("02"));
        QCOMPARE(fonts[3].pitch, QStringLiteral("fixed"));
        auto refusedAt = [&](int count) {
            QByteArray many = QByteArray("<w:fonts ") + kW + ">";
            for (int i = 0; i < count; ++i) many += "<w:font ";
            QVector<FontEntry> none;
            if (readFonts(many, &none)) return -1;
            XmlTree tree;
            QString why;
            tree.parse(many, &why);
            const QRegularExpressionMatch at = QRegularExpression(QStringLiteral("at byte (\\d+)")).match(why);
            return at.hasMatch() ? at.captured(1).toInt() : -1;
        };
        // (The part is refused at its first unfinished tag, however many follow: the bytes read before that are counted, not the time.)
        const int small = refusedAt(5000), large = refusedAt(20000);
        QVERIFY2(small > 0 && small == large && small < 200, qPrintable(QStringLiteral("5000 openers refused at byte %1, 20000 at byte %2").arg(small).arg(large)));
        // More fonts than the limit have the rest left out.
        QByteArray huge = QByteArray("<w:fonts ") + kW + ">";
        for (int i = 0; i < kMaxFonts + 50; ++i) huge += "<w:font w:name=\"F" + QByteArray::number(i) + "\"/>";
        huge += "</w:fonts>";
        QVector<FontEntry> capped;
        QVERIFY(readFonts(huge, &capped));
        QCOMPARE(int(capped.size()), kMaxFonts);
    }

    // What the settings say of the numbering of the footnotes is read from the footnotes' own element: an endnote setting of the same name is not it.
    void readsHowFootnoteNumbersRestart()
    {
        auto settings = [](const QByteArray &inner) { return xmlDoc(QByteArray("<w:settings ") + kW + ">" + inner + "</w:settings>"); };
        QCOMPARE(noteNumberRestart(settings("<w:footnotePr><w:numRestart w:val=\"eachSect\"/></w:footnotePr>"), "footnotePr"), QStringLiteral("eachSect"));
        QCOMPARE(noteNumberRestart(settings("<w:footnotePr><w:numFmt w:val=\"decimal\"/></w:footnotePr><w:endnotePr><w:numRestart w:val=\"eachSect\"/></w:endnotePr>"), "footnotePr"), QString());
        QCOMPARE(noteNumberRestart(settings("<w:footnotePr><w:numFmt w:val=\"decimal\"/></w:footnotePr><w:endnotePr><w:numRestart w:val=\"eachSect\"/></w:endnotePr>"), "endnotePr"), QStringLiteral("eachSect"));
        QCOMPARE(noteNumberRestart(settings("<w:footnotePr><w:numRestart w:val=\"continuous\"/></w:footnotePr>"), "footnotePr"), QStringLiteral("continuous"));
        QCOMPARE(noteNumberRestart(settings(""), "footnotePr"), QString());
        QCOMPARE(noteNumberRestart("not xml", "footnotePr"), QString());
    }

    // How the endnotes are numbered is read from the endnotes' own element of the settings (the format and the first number), or of a section's properties as it keeps them.
    void readsHowNotesAreNumbered()
    {
        auto settings = [](const QByteArray &inner) { return xmlDoc(QByteArray("<w:settings ") + kW + ">" + inner + "</w:settings>"); };
        const NoteNumbering both = readNoteNumbering(settings("<w:footnotePr><w:numFmt w:val=\"chicago\"/></w:footnotePr><w:endnotePr><w:numFmt w:val=\"upperLetter\"/><w:numStart w:val=\"4\"/></w:endnotePr>"), "endnotePr");
        QCOMPARE(both.format, QStringLiteral("upperLetter"));
        QCOMPARE(both.start, 4);
        QVERIFY(readNoteNumbering(settings(""), "endnotePr").format.isEmpty());
        QCOMPARE(readNoteNumbering(settings("<w:endnotePr><w:numStart w:val=\"-3\"/></w:endnotePr>"), "endnotePr").start, 0);
        QCOMPARE(readNoteNumbering("not xml", "endnotePr").start, 0);
        SectionProps section;
        section.extra.push_back({1, "<w:footnotePr><w:numFmt w:val=\"decimal\"/></w:footnotePr>"});
        QVERIFY(noteNumberingOf(section, "endnotePr").format.isEmpty());   // (the footnotes' is not the endnotes')
        section.extra.push_back({2, "<w:endnotePr><w:numFmt w:val=\"lowerLetter\"/><w:numStart w:val=\"9\"/></w:endnotePr>"});
        const NoteNumbering own = noteNumberingOf(section, "endnotePr");
        QCOMPARE(own.format, QStringLiteral("lowerLetter"));
        QCOMPARE(own.start, 9);
    }

    // The compatibility options that the layout reads come from one reading of the settings part (a part may be very large, and was read once for each option): each is
    // on when it is stated in w:compat and not turned off, an option outside w:compat is none, and a part that is not XML has none.
    void readsTheCompatibilityOptionsInOneReading()
    {
        auto settings = [](const QByteArray &inner) { return xmlDoc(QByteArray("<w:settings ") + kW + "><w:compat>" + inner + "</w:compat></w:settings>"); };
        const CompatOptions all = readCompatOptions(settings("<w:useFELayout/><w:doNotWrapTextWithPunct w:val=\"1\"/><w:doNotUseHTMLParagraphAutoSpacing/><w:noTabHangInd/>"
                                                             "<w:doNotUseIndentAsNumberingTabStop/><w:splitPgBreakAndParaMark w:val=\"true\"/><w:suppressTopSpacingWP/><w:noLeading/><w:wrapTrailSpaces/>"));
        QVERIFY(all.useFELayout && all.doNotWrapTextWithPunct && all.doNotUseHTMLParagraphAutoSpacing && all.noTabHangInd);
        QVERIFY(all.doNotUseIndentAsNumberingTabStop && all.splitPgBreakAndParaMark && all.suppressTopSpacingWP && all.noLeading && all.wrapTrailSpaces);
        const CompatOptions off = readCompatOptions(settings("<w:suppressTopSpacingWP w:val=\"0\"/><w:noLeading w:val=\"false\"/><w:noTabHangInd w:val=\"off\"/><w:useFELayout/>"));
        QVERIFY(!off.suppressTopSpacingWP && !off.noLeading && !off.noTabHangInd && off.useFELayout && !off.wrapTrailSpaces);
        const CompatOptions outside = readCompatOptions(xmlDoc(QByteArray("<w:settings ") + kW + "><w:noLeading/><w:suppressTopSpacingWP/></w:settings>"));
        QVERIFY(!outside.noLeading && !outside.suppressTopSpacingWP);
        const CompatOptions bad = readCompatOptions("not xml");
        QVERIFY(!bad.noLeading && !bad.useFELayout && !bad.splitPgBreakAndParaMark);
    }

    // A compatibility option of the settings counts when it is stated and not turned off.
    void readsACompatibilityOptionByItsValue()
    {
        auto settings = [](const QByteArray &inner) { return xmlDoc(QByteArray("<w:settings ") + kW + "><w:compat>" + inner + "</w:compat></w:settings>"); };
        QVERIFY(compatOption(settings("<w:doNotWrapTextWithPunct/>"), "doNotWrapTextWithPunct"));
        QVERIFY(compatOption(settings("<w:doNotWrapTextWithPunct w:val=\"1\"/>"), "doNotWrapTextWithPunct"));
        QVERIFY(compatOption(settings("<w:doNotWrapTextWithPunct w:val=\"true\"/>"), "doNotWrapTextWithPunct"));
        QVERIFY(!compatOption(settings("<w:doNotWrapTextWithPunct w:val=\"0\"/>"), "doNotWrapTextWithPunct"));
        QVERIFY(!compatOption(settings("<w:doNotWrapTextWithPunct w:val=\"false\"/>"), "doNotWrapTextWithPunct"));
        QVERIFY(!compatOption(settings("<w:doNotWrapTextWithPunct w:val=\"off\"/>"), "doNotWrapTextWithPunct"));
        QVERIFY(!compatOption(settings("<w:somethingElse/>"), "doNotWrapTextWithPunct"));
        QVERIFY(!compatOption("not xml", "doNotWrapTextWithPunct"));
        // (Only in w:compat: an element of that name elsewhere, or in a comment, is not the option.)
        QVERIFY(!compatOption(xmlDoc(QByteArray("<w:settings ") + kW + "><w:doNotWrapTextWithPunct/></w:settings>"), "doNotWrapTextWithPunct"));
    }

    // A paragraph's borders and shading are read into their sides and colors, and a side a style states that the paragraph doesn't is the style's;
    // the elements are kept as written beside that, and written back.
    void paragraphBordersAndShadingAreReadAndInherited()
    {
        Made m;
        m.styles = R"(<w:style w:type="paragraph" w:default="1" w:styleId="Normal"><w:name w:val="Normal"/></w:style>)"
                   R"(<w:style w:type="paragraph" w:styleId="Rule"><w:name w:val="Rule"/><w:basedOn w:val="Normal"/><w:pPr><w:pBdr><w:bottom w:val="single" w:sz="12" w:space="2" w:color="FF0000"/><w:between w:val="dotted" w:sz="4" w:space="1"/></w:pBdr><w:shd w:val="clear" w:color="auto" w:fill="DDDDDD"/></w:pPr></w:style>)";
        m.body = R"(<w:p><w:pPr><w:pStyle w:val="Rule"/><w:pBdr><w:top w:val="double" w:sz="6" w:space="3" w:color="auto"/><w:bottom w:val="nil"/></w:pBdr></w:pPr><w:r><w:t>one</w:t></w:r></w:p><w:p><w:pPr><w:pStyle w:val="Rule"/></w:pPr><w:r><w:t>two</w:t></w:r></w:p>)";
        Document d;
        QVERIFY(readDocx(m.build(), &d));
        const ParaProps &own = d.body[0].para.props;
        QVERIFY(own.borders && own.borders->top && own.borders->bottom);
        QCOMPARE(own.borders->top->val, QStringLiteral("double"));
        QCOMPARE(own.borders->top->size, 6);
        QCOMPARE(own.borders->top->space, 3);
        QVERIFY(own.borders->top->visible());
        QVERIFY(!own.borders->bottom->visible());   // (nil says there is none)
        QVERIFY(!own.shading);
        // What the paragraph has in all: its own top, its own "no bottom" over the style's, the style's between and shading.
        ParaProps all = d.styles.paragraph(QStringLiteral("Rule"));
        QVERIFY(all.borders && all.borders->bottom && all.borders->bottom->visible() && all.shading);
        QCOMPARE(all.borders->bottom->color, QStringLiteral("FF0000"));
        all.overlay(own);
        QVERIFY(all.borders->top->visible() && !all.borders->bottom->visible());
        QVERIFY(all.borders->between && all.borders->between->visible());
        QCOMPARE(all.shading->fill, QStringLiteral("DDDDDD"));
        // Written back as they were.
        const QByteArray out = documentXmlOf(writeDocx(d));
        QCOMPARE(count(out, "<w:pBdr>"), 1);
        QVERIFY(out.contains("w:val=\"double\" w:sz=\"6\" w:space=\"3\""));
    }

    // Automatic space before and after (a paragraph from a web page) is read apart from the points beside it, and a paragraph that gives its own space
    // overrides its style's automatic one; written back as it was.
    void automaticSpacingIsReadAndOverridden()
    {
        Made m;
        m.styles = R"(<w:style w:type="paragraph" w:default="1" w:styleId="Normal"><w:name w:val="Normal"/></w:style>)"
                   R"(<w:style w:type="paragraph" w:styleId="Web"><w:name w:val="Web"/><w:basedOn w:val="Normal"/><w:pPr><w:spacing w:before="100" w:beforeAutospacing="1" w:after="100" w:afterAutospacing="1"/></w:pPr></w:style>)";
        m.body = R"(<w:p><w:pPr><w:pStyle w:val="Web"/><w:spacing w:before="0"/></w:pPr><w:r><w:t>own</w:t></w:r></w:p><w:p><w:pPr><w:pStyle w:val="Web"/></w:pPr><w:r><w:t>style's</w:t></w:r></w:p>)";
        Document d;
        QVERIFY(readDocx(m.build(), &d));
        const ParaProps web = d.styles.paragraph(QStringLiteral("Web"));
        QVERIFY(web.beforeAuto.value_or(false) && web.afterAuto.value_or(false));
        QCOMPARE(web.before.value_or(-1), 100);
        ParaProps own = d.styles.paragraph(QStringLiteral("Web"));
        own.overlay(d.body[0].para.props);
        QVERIFY(!own.beforeAuto.value_or(true));   // (its own before, with no automatic, ends the style's)
        QVERIFY(own.afterAuto.value_or(false));
        QVERIFY(!d.body[1].para.props.beforeAuto);
        const QByteArray out = documentXmlOf(writeDocx(d));
        QVERIFY(out.contains("w:before=\"0\""));
    }

    void stylesInheritFromTheStylesTheyAreBasedOnAndTheDefaults()
    {
        Made m;
        m.body = R"(<w:p/>)";
        m.styles = R"(<w:docDefaults><w:rPrDefault><w:rPr><w:rFonts w:ascii="Calibri"/><w:sz w:val="22"/><w:lang w:val="en-US"/></w:rPr></w:rPrDefault><w:pPrDefault><w:pPr><w:spacing w:after="160"/></w:pPr></w:pPrDefault></w:docDefaults>)"
                   R"(<w:style w:type="paragraph" w:default="1" w:styleId="Normal"><w:name w:val="Normal"/></w:style>)"
                   R"(<w:style w:type="paragraph" w:styleId="Heading1"><w:name w:val="heading 1"/><w:basedOn w:val="Normal"/><w:next w:val="Normal"/><w:pPr><w:keepNext/><w:spacing w:before="240"/></w:pPr><w:rPr><w:b/><w:sz w:val="32"/></w:rPr></w:style>)"
                   R"(<w:style w:type="paragraph" w:styleId="Heading2"><w:name w:val="heading 2"/><w:basedOn w:val="Heading1"/><w:rPr><w:sz w:val="26"/></w:rPr></w:style>)"
                   R"(<w:style w:type="paragraph" w:styleId="Loop1"><w:basedOn w:val="Loop2"/><w:rPr><w:i/></w:rPr></w:style><w:style w:type="paragraph" w:styleId="Loop2"><w:basedOn w:val="Loop1"/></w:style>)"
                   R"(<w:style w:type="character" w:styleId="Strong"><w:name w:val="Strong"/><w:rPr><w:b/></w:rPr></w:style>)";
        Document d;
        QVERIFY(readDocx(m.build(), &d));
        const StyleSheet &s = d.styles;
        QCOMPARE(s.defaultId(QStringLiteral("paragraph")), QStringLiteral("Normal"));
        const ParaProps p = s.paragraph(QStringLiteral("Heading2"));
        QCOMPARE(p.keepNext, std::optional<bool>(true));
        QCOMPARE(p.before, std::optional<int>(240));
        QCOMPARE(p.after, std::optional<int>(160));   // (from the defaults)
        const RunProps r = s.run(QStringLiteral("Heading2"), QString());
        QCOMPARE(r.size, std::optional<int>(26));      // (the style's own, over Heading1's)
        QCOMPARE(r.bold, std::optional<bool>(true));   // (Heading1's)
        QCOMPARE(r.fonts->ascii, QStringLiteral("Calibri"));
        // A character style comes after the paragraph's.
        QCOMPARE(s.run(QStringLiteral("Normal"), QStringLiteral("Strong")).bold, std::optional<bool>(true));
        // A style that no file defines gives the defaults; styles that name each other don't loop.
        QCOMPARE(s.run(QStringLiteral("Missing"), QString()).size, std::optional<int>(22));
        QCOMPARE(s.run(QStringLiteral("Loop1"), QString()).italic, std::optional<bool>(true));
        // What a style says besides the properties that have a field (here, the language of the defaults) is the style's: it is not carried to
        // the paragraphs and runs that have the style, where it would be written again as theirs.
        QVERIFY(s.run(QStringLiteral("Heading2"), QString()).extra.isEmpty());
        QVERIFY(s.paragraph(QStringLiteral("Heading2")).extra.isEmpty());
    }

    // A style keeps what the program has no field for (aliases, hidden, locked, personal, rsid) and autoRedefine; a style written from its fields says them in the schema's order.
    void aStyleKeepsItsAutoRedefineAliasesAndLateElementsWhenItIsWrittenFromItsFields()
    {
        Made m;
        m.body = R"(<w:p/>)";
        m.styles = R"(<w:style w:type="paragraph" w:default="1" w:styleId="Normal"><w:name w:val="Normal"/></w:style>)"
                   R"(<w:style w:type="paragraph" w:customStyle="1" w:styleId="Note"><w:name w:val="Note"/><w:aliases w:val="Aside,Remark"/><w:basedOn w:val="Normal"/><w:autoRedefine/><w:hidden/><w:uiPriority w:val="5"/><w:qFormat/><w:locked/><w:rsid w:val="00AB12CD"/><w:pPr><w:keepNext/></w:pPr></w:style>)";
        Document d;
        QVERIFY(readDocx(m.build(), &d));
        const Style *note = d.styles.find(QStringLiteral("Note"));
        QVERIFY(note);
        QVERIFY(note->autoRedefine);
        QVERIFY(note->hidden);
        QVERIFY(note->aliases.contains("Aside,Remark"));
        QVERIFY(note->late.contains("w:locked"));
        // Written from its fields (its bytes are not kept), the style still says all of it, in the order of the schema.
        Document e;
        QVERIFY(readDocx(m.build(), &e));
        Style changed = *e.styles.find(QStringLiteral("Note"));
        changed.raw.clear();
        changed.pPr.keepNext = false;
        QVERIFY(e.styles.add(changed));
        Document again;
        QVERIFY(readDocx(writeDocx(e), &again));
        const Style *back = again.styles.find(QStringLiteral("Note"));
        QVERIFY(back);
        QVERIFY(back->autoRedefine);
        QVERIFY(back->hidden);
        QVERIFY(back->aliases.contains("Aside,Remark"));
        QVERIFY(back->late.contains("w:locked"));
        QVERIFY(back->late.contains("00AB12CD"));
        const QByteArray out = stylesXmlOf(writeDocx(e));
        const int name = out.indexOf("<w:name "), aliases = out.indexOf("<w:aliases"), based = out.indexOf("<w:basedOn"), redefine = out.indexOf("<w:autoRedefine"), hidden = out.indexOf("<w:hidden"),
                  priority = out.indexOf("<w:uiPriority"), qformat = out.indexOf("<w:qFormat"), locked = out.indexOf("<w:locked"), rsid = out.indexOf("<w:rsid");
        QVERIFY(name >= 0 && name < aliases && aliases < based && based < redefine && redefine < hidden && hidden < priority && priority < qformat && qformat < locked && locked < rsid);
    }

    // The toggles (bold, italic, capitals, small capitals, strike-through, hidden) of a character style flip those of the paragraph style: Strong over a heading that is bold
    // is not bold, and Emphasis over text that is not italic is. The styles a style is based on do not flip: each says over the one under it. A character style that says
    // "off" flips nothing, and a double strike and "no proofing" are not toggles.
    void aCharacterStyleFlipsTheTogglesOfTheParagraphStyle()
    {
        Made m;
        m.body = R"(<w:p/>)";
        m.styles = R"(<w:style w:type="paragraph" w:default="1" w:styleId="Normal"><w:name w:val="Normal"/></w:style>)"
                   R"(<w:style w:type="paragraph" w:styleId="Head"><w:basedOn w:val="Normal"/><w:rPr><w:b/><w:smallCaps/><w:dstrike/></w:rPr></w:style>)"
                   R"(<w:style w:type="paragraph" w:styleId="SubHead"><w:basedOn w:val="Head"/><w:rPr><w:b/><w:i/></w:rPr></w:style>)"
                   R"(<w:style w:type="character" w:styleId="Strong"><w:rPr><w:b/><w:dstrike/></w:rPr></w:style>)"
                   R"(<w:style w:type="character" w:styleId="StrongToo"><w:basedOn w:val="Strong"/><w:rPr><w:b/><w:smallCaps/><w:i/></w:rPr></w:style>)"
                   R"(<w:style w:type="character" w:styleId="Plain"><w:rPr><w:b w:val="0"/><w:smallCaps w:val="false"/></w:rPr></w:style>)";
        Document d;
        QVERIFY(readDocx(m.build(), &d));
        const StyleSheet &s = d.styles;
        auto on = [&](const char *para, const char *chr, std::optional<bool> RunProps::*f) { return (s.run(QString::fromLatin1(para), QString::fromLatin1(chr)).*f).value_or(false); };
        QVERIFY(on("Head", "", &RunProps::bold));
        QVERIFY(!on("Head", "Strong", &RunProps::bold));        // (flipped)
        QVERIFY(on("Normal", "Strong", &RunProps::bold));       // (flipped from not bold)
        QVERIFY(on("SubHead", "", &RunProps::bold));            // (a style based on a bold one that says bold again is bold)
        QVERIFY(!on("SubHead", "Strong", &RunProps::bold));
        QVERIFY(!on("Head", "StrongToo", &RunProps::bold));     // (its own and Strong's are one value, flipping once)
        QVERIFY(!on("Head", "StrongToo", &RunProps::smallCaps));
        QVERIFY(on("Head", "StrongToo", &RunProps::italic));
        QVERIFY(!on("SubHead", "StrongToo", &RunProps::italic));
        QVERIFY(on("Head", "Plain", &RunProps::bold));          // (an "off" flips nothing)
        QVERIFY(on("Head", "Plain", &RunProps::smallCaps));
        QVERIFY(on("Head", "Strong", &RunProps::dstrike));      // (not a toggle: the character style says it over the paragraph's)
        QVERIFY(on("Normal", "Strong", &RunProps::dstrike));
    }

    void readsListDefinitions()
    {
        Made m;
        m.body = R"(<w:p><w:pPr><w:numPr><w:ilvl w:val="1"/><w:numId w:val="3"/></w:numPr></w:pPr></w:p>)";
        m.numbering = R"(<w:abstractNum w:abstractNumId="7"><w:multiLevelType w:val="multilevel"/><w:lvl w:ilvl="0"><w:start w:val="4"/><w:numFmt w:val="upperRoman"/><w:lvlText w:val="%1."/><w:lvlJc w:val="left"/><w:pPr><w:ind w:left="720" w:hanging="360"/></w:pPr></w:lvl>)"
                      R"(<w:lvl w:ilvl="1"><w:start w:val="1"/><w:numFmt w:val="bullet"/><w:lvlText w:val="o"/><w:rPr><w:rFonts w:ascii="Courier New"/></w:rPr></w:lvl></w:abstractNum>)"
                      R"(<w:num w:numId="3"><w:abstractNumId w:val="7"/><w:lvlOverride w:ilvl="0"><w:startOverride w:val="9"/></w:lvlOverride></w:num>)";
        Document d;
        QVERIFY(readDocx(m.build(), &d));
        QCOMPARE(d.body[0].para.props.numId, std::optional<int>(3));
        QCOMPARE(d.body[0].para.props.ilvl, std::optional<int>(1));
        const AbstractNum *a = d.numbering.abstractOf(3);
        QVERIFY(a);
        QCOMPARE(a->levels[0].numFmt, QStringLiteral("upperRoman"));
        QCOMPARE(a->levels[0].start, 4);
        QCOMPARE(a->levels[0].pPr.indLeft, std::optional<int>(720));
        QCOMPARE(a->levels[0].pPr.indFirst, std::optional<int>(-360));
        QCOMPARE(a->levels[1].numFmt, QStringLiteral("bullet"));
        QVERIFY(!a->levels[2].present);
        QCOMPARE(d.numbering.num(3)->startOverrides.value(0), 9);
    }

    // A package whose body is `body`, with the styles and numbering given, a picture part, and an outside link (rIdLink) to `address`.
    static QByteArray htmlPackage(const QByteArray &body, const QByteArray &styles, const QByteArray &numbering, const QByteArray &address = "https://example.org/")
    {
        PackageWriter w;
        w.addPart(QStringLiteral("/word/document.xml"), xmlDoc(QByteArray("<w:document ") + kW + " xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\"><w:body>" + body + "</w:body></w:document>"),
                  QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
        w.addRelationship(QStringLiteral("/"), QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument"), QStringLiteral("/word/document.xml"));
        w.addPart(QStringLiteral("/word/styles.xml"), xmlDoc(QByteArray("<w:styles ") + kW + ">" + styles + "</w:styles>"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"));
        w.addRelationship(QStringLiteral("/word/document.xml"), QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/styles"), QStringLiteral("/word/styles.xml"));
        w.addPart(QStringLiteral("/word/numbering.xml"), xmlDoc(QByteArray("<w:numbering ") + kW + ">" + numbering + "</w:numbering>"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.numbering+xml"));
        w.addRelationship(QStringLiteral("/word/document.xml"), QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/numbering"), QStringLiteral("/word/numbering.xml"));
        w.addPart(QStringLiteral("/word/media/image1.png"), QByteArray("\x89PNG\r\n\x1a\n pretend", 16), QStringLiteral("image/png"));
        w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdPic"), QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/image"), QStringLiteral("media/image1.png"));
        w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rIdLink"), QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/hyperlink"), QString::fromUtf8(address), true);
        return w.finish();
    }

    static QByteArray htmlStyles()
    {
        return R"(<w:docDefaults><w:rPrDefault><w:rPr><w:rFonts w:ascii="Georgia"/><w:sz w:val="24"/></w:rPr></w:rPrDefault></w:docDefaults>)"
               R"(<w:style w:type="paragraph" w:default="1" w:styleId="Normal"><w:name w:val="Normal"/></w:style>)"
               R"(<w:style w:type="paragraph" w:styleId="Heading1"><w:name w:val="heading 1"/><w:basedOn w:val="Normal"/><w:pPr><w:outlineLvl w:val="0"/></w:pPr><w:rPr><w:b/><w:sz w:val="32"/></w:rPr></w:style>)";
    }

    static QByteArray htmlNumbering()
    {
        return R"(<w:abstractNum w:abstractNumId="1"><w:lvl w:ilvl="0"><w:start w:val="1"/><w:numFmt w:val="bullet"/><w:lvlText w:val="o"/></w:lvl><w:lvl w:ilvl="1"><w:start w:val="1"/><w:numFmt w:val="decimal"/><w:lvlText w:val="%2."/></w:lvl></w:abstractNum><w:num w:numId="1"><w:abstractNumId w:val="1"/></w:num>)";
    }

    // The web page keeps what a reader needs: headings, the marks of emphasis, a link, a list with a list inside it, a table with joined cells, and a picture; what a tracked deletion
    // or hidden text holds stays out, and so does a link that would run a program.
    void htmlKeepsTheStructureOfADocument()
    {
        const QByteArray body =
            R"(<w:p><w:pPr><w:pStyle w:val="Heading1"/></w:pPr><w:r><w:t>Title &amp; more</w:t></w:r></w:p>)"
            R"(<w:p><w:r><w:t xml:space="preserve">Plain </w:t></w:r><w:r><w:rPr><w:b/><w:i/></w:rPr><w:t>strong</w:t></w:r><w:r><w:rPr><w:vanish/></w:rPr><w:t>secret</w:t></w:r>)"
            R"(<w:del w:id="1" w:author="A" w:date="2020-01-01T00:00:00Z"><w:r><w:delText>gone</w:delText></w:r></w:del>)"
            R"(<w:hyperlink r:id="rIdLink"><w:r><w:t>site</w:t></w:r></w:hyperlink><w:r><w:t xml:space="preserve"> x</w:t></w:r><w:r><w:rPr><w:vertAlign w:val="superscript"/></w:rPr><w:t>2</w:t></w:r></w:p>)"
            R"(<w:p><w:pPr><w:numPr><w:ilvl w:val="0"/><w:numId w:val="1"/></w:numPr></w:pPr><w:r><w:t>first</w:t></w:r></w:p>)"
            R"(<w:p><w:pPr><w:numPr><w:ilvl w:val="1"/><w:numId w:val="1"/></w:numPr></w:pPr><w:r><w:t>inner</w:t></w:r></w:p>)"
            R"(<w:p><w:pPr><w:numPr><w:ilvl w:val="0"/><w:numId w:val="1"/></w:numPr></w:pPr><w:r><w:t>second</w:t></w:r></w:p>)"
            R"(<w:tbl><w:tblPr><w:tblBorders><w:top w:val="single" w:sz="4"/></w:tblBorders></w:tblPr><w:tblGrid><w:gridCol w:w="2000"/><w:gridCol w:w="2000"/></w:tblGrid>)"
            R"(<w:tr><w:trPr><w:tblHeader/></w:trPr><w:tc><w:tcPr><w:gridSpan w:val="2"/></w:tcPr><w:p><w:r><w:t>head</w:t></w:r></w:p></w:tc></w:tr>)"
            R"(<w:tr><w:tc><w:tcPr><w:vMerge w:val="restart"/></w:tcPr><w:p><w:r><w:t>tall</w:t></w:r></w:p></w:tc><w:tc><w:p><w:r><w:t>b1</w:t></w:r></w:p></w:tc></w:tr>)"
            R"(<w:tr><w:tc><w:tcPr><w:vMerge/></w:tcPr><w:p/></w:tc><w:tc><w:p><w:r><w:t>b2</w:t></w:r></w:p></w:tc></w:tr></w:tbl>)"
            R"(<w:p><w:r><w:drawing><wp:inline><wp:extent cx="952500" cy="476250"/><wp:docPr id="1" name="p" descr="A &quot;logo&quot;"/><a:graphic><a:graphicData><a:blip r:embed="rIdPic"/></a:graphicData></a:graphic></wp:inline></w:drawing></w:r></w:p>)";
        Document d;
        QString err;
        QVERIFY2(readDocx(htmlPackage(body, htmlStyles(), htmlNumbering()), &d, &err), qPrintable(err));
        HtmlOptions opt;
        opt.title = QStringLiteral("T <1>");
        opt.language = QStringLiteral("en-US");
        const QString html = QString::fromUtf8(documentToHtml(d, opt));
        QVERIFY(html.startsWith(QLatin1String("<!DOCTYPE html>")));
        QVERIFY(html.contains(QLatin1String("<html lang=\"en-US\">")));
        QVERIFY(html.contains(QLatin1String("<title>T &lt;1&gt;</title>")));
        QVERIFY2(html.contains(QLatin1String("<h1>Title &amp; more</h1>")), qPrintable(html));
        QVERIFY(!html.contains(QLatin1String("<h1><b>")));   // (the heading's own bold is not marked again)
        QVERIFY2(html.contains(QLatin1String("<p>Plain <b><i>strong</i></b><a href=\"https://example.org/\">site</a> x<sup>2</sup></p>")), qPrintable(html));
        QVERIFY(!html.contains(QLatin1String("secret")));
        QVERIFY(!html.contains(QLatin1String("gone")));
        QVERIFY2(html.contains(QLatin1String("<ul>\n<li>first<ol>\n<li>inner</li></ol>\n</li>\n<li>second</li></ul>")), qPrintable(html));
        QVERIFY2(html.contains(QLatin1String("<th colspan=\"2\"><p>head</p>\n</th></tr>")), qPrintable(html));
        QVERIFY2(html.contains(QLatin1String("<td rowspan=\"2\"><p>tall</p>\n</td><td><p>b1</p>\n</td>")), qPrintable(html));
        QVERIFY2(html.contains(QLatin1String("<tr><td><p>b2</p>\n</td></tr>")), qPrintable(html));
        QVERIFY2(html.contains(QLatin1String("<img src=\"data:image/png;base64,")), qPrintable(html));
        QVERIFY(html.contains(QLatin1String("alt=\"A &quot;logo&quot;\"")));
        QVERIFY(!html.contains(QLatin1String("<style>")));   // (filtered: no looks)
        QVERIFY(!html.contains(QLatin1String("width=\"100\"")));
        QVERIFY(html.trimmed().endsWith(QLatin1String("</html>")));
        // The page made without the e-book options is what it was before them: the whole output, by its hash (made from main's writer).
        QCOMPARE(QString::fromLatin1(QCryptographicHash::hash(html.toUtf8(), QCryptographicHash::Sha256).toHex()), QStringLiteral("67530e813fa12a15e8f84398384b0b36d34bdb5263c0d3b836ab51bccadf5602"));
    }

    // For an e-book, the page is XML a reader parses: its empty tags closed, no entity XML lacks, only the body, the pictures as files the caller names (and left out when it gives no name),
    // each heading with an id and listed, and a note reference a link to its note.
    void htmlForAnEbookIsXmlWithFilesLinksAndIds()
    {
        const QByteArray body =
            R"(<w:p><w:pPr><w:pStyle w:val="Heading1"/></w:pPr><w:r><w:t>Head &amp; one</w:t></w:r></w:p>)"
            R"(<w:p><w:r><w:t xml:space="preserve">A  line</w:t></w:r><w:r><w:br/></w:r><w:r><w:t>next</w:t></w:r><w:r><w:footnoteReference w:id="7"/></w:r></w:p>)"
            R"(<w:p><w:r><w:drawing><wp:inline><wp:extent cx="952500" cy="476250"/><wp:docPr id="1" name="p" descr="logo"/><a:graphic><a:graphicData><a:blip r:embed="rIdPic"/></a:graphicData></a:graphic></wp:inline></w:drawing></w:r></w:p>)";
        Document d;
        QString err;
        QVERIFY2(readDocx(htmlPackage(body, htmlStyles(), htmlNumbering()), &d, &err), qPrintable(err));
        HtmlOptions opt;
        opt.xhtml = true;
        opt.bodyOnly = true;
        QVector<HtmlHeading> headings;
        QVector<HtmlNote> notes;
        opt.headingIdPrefix = QStringLiteral("h");
        opt.headings = &headings;
        opt.notes = &notes;
        QStringList asked;
        opt.pictureHref = [&asked](const QString &name, const QByteArray &data, const QString &mime) {
            asked << name + QLatin1Char(' ') + mime + QLatin1Char(' ') + QString::number(data.size() > 0);
            return QStringLiteral("images/pic1.png");
        };
        // (text with the characters XML forbids, which a file can't hold but a program's document can: a reader would refuse the page)
        d.body[1].para.content[0].text += QString(QChar(0xFFFE)) + QStringLiteral("x") + QString(QChar(0xD800)) + QStringLiteral("y") + QString(QChar(0x0001));
        const QString html = QString::fromUtf8(documentToHtml(d, opt));
        QVERIFY2(html.contains(QLatin1String("linexy")), qPrintable(html));
        QVERIFY(!html.contains(QChar(0xFFFE)) && !html.contains(QChar(0x0001)));
        for (const QChar c : html) QVERIFY(!c.isSurrogate());
        QVERIFY2(!html.contains(QLatin1String("<html")) && !html.contains(QLatin1String("<body")), qPrintable(html));
        QVERIFY2(html.contains(QLatin1String("<h1 id=\"h1\">Head &amp; one</h1>")), qPrintable(html));
        QVERIFY(html.contains(QLatin1String("<br/>")) && !html.contains(QLatin1String("<br>")) && !html.contains(QLatin1String("&nbsp;")) && html.contains(QLatin1String("&#160;")));
        QVERIFY2(html.contains(QLatin1String("<img src=\"images/pic1.png\" alt=\"logo\"/>")), qPrintable(html));
        QCOMPARE(asked.size(), 1);
        QVERIFY(asked[0].endsWith(QLatin1String(" image/png 1")));
        QCOMPARE(headings.size(), 1);
        QCOMPARE(headings[0].text, QStringLiteral("Head & one"));
        QCOMPARE(headings[0].id, QStringLiteral("h1"));
        QCOMPARE(notes.size(), 1);
        QCOMPARE(notes[0].id, 7);
        QVERIFY2(html.contains(QLatin1String("<a class=\"noteref\" epub:type=\"noteref\" id=\"fnr-1\" href=\"#fn-1\"><sup>1</sup></a>")), qPrintable(html));
        QCOMPARE(htmlHeadingLevel(d, d.body[0].para), 1);
        QCOMPARE(htmlHeadingLevel(d, d.body[1].para), 0);
        // no name for the picture: it is left out; no limit on notes (0): the number alone
        opt.pictureHref = [](const QString &, const QByteArray &, const QString &) { return QString(); };
        opt.mostNotes = 0;
        notes.clear();
        const QString bare = QString::fromUtf8(documentToHtml(d, opt));
        QVERIFY(!bare.contains(QLatin1String("<img")) && !bare.contains(QLatin1String("noteref")) && notes.isEmpty());
        QVERIFY2(bare.contains(QLatin1String("logo")), qPrintable(bare));   // (left out of the book, what it says it shows stays as words)
        // without the options, the page is as it was: HTML with the picture inside it
        const QString plain = QString::fromUtf8(documentToHtml(d, HtmlOptions()));
        QVERIFY(plain.contains(QLatin1String("<br>")) && plain.contains(QLatin1String("data:image/png;base64,")) && plain.contains(QLatin1String("<h1>")));
    }

    void htmlOfASingleFileCarriesTheLooksAndSizes()
    {
        const QByteArray body =
            R"(<w:p><w:pPr><w:jc w:val="center"/><w:spacing w:before="240" w:after="120"/></w:pPr><w:r><w:rPr><w:rFonts w:ascii="Arial"/><w:color w:val="FF0000"/><w:sz w:val="40"/><w:highlight w:val="yellow"/></w:rPr><w:t>look</w:t></w:r></w:p>)"
            R"(<w:p><w:r><w:drawing><wp:inline><wp:extent cx="952500" cy="476250"/><a:graphic><a:graphicData><a:blip r:embed="rIdPic"/></a:graphicData></a:graphic></wp:inline></w:drawing></w:r></w:p>)"
            R"(<w:tbl><w:tblPr><w:tblBorders><w:top w:val="single" w:sz="4"/></w:tblBorders></w:tblPr><w:tblGrid><w:gridCol w:w="2000"/></w:tblGrid><w:tr><w:tc><w:tcPr><w:tcW w:w="2000" w:type="dxa"/><w:shd w:val="clear" w:fill="00FF00"/></w:tcPr><w:p><w:r><w:t>c</w:t></w:r></w:p></w:tc></w:tr></w:tbl>)";
        Document d;
        QString err;
        QVERIFY2(readDocx(htmlPackage(body, htmlStyles(), htmlNumbering()), &d, &err), qPrintable(err));
        HtmlOptions opt;
        opt.singleFile = true;
        opt.title = QStringLiteral("T");
        const QString html = QString::fromUtf8(documentToHtml(d, opt));
        QVERIFY2(html.contains(QLatin1String("font-family:\"Georgia\"")), qPrintable(html));
        QVERIFY2(html.contains(QLatin1String("<p style=\"text-align:center;margin-top:12pt;margin-bottom:6pt;\">")), qPrintable(html));
        QVERIFY2(html.contains(QLatin1String("font-family:\"Arial\";font-size:20pt;color:#ff0000;background-color:#ffff00;")), qPrintable(html));
        QVERIFY2(html.contains(QLatin1String("width=\"100\" height=\"50\"")), qPrintable(html));
        QVERIFY2(html.contains(QLatin1String("border:1px solid #000;background-color:#00ff00;width:100pt;")), qPrintable(html));
    }

    // A link that would start a program or run a script is shown as its words alone, and a table nested past the depth limit is left out.
    void htmlLeavesOutLinksThatRunThingsAndTablesNestedTooDeep()
    {
        const QByteArray body = R"(<w:p><w:hyperlink r:id="rIdLink"><w:r><w:t>click</w:t></w:r></w:hyperlink></w:p>)";
        Document d;
        QString err;
        QVERIFY2(readDocx(htmlPackage(body, htmlStyles(), htmlNumbering(), "javascript:alert(1)"), &d, &err), qPrintable(err));
        const QString html = QString::fromUtf8(documentToHtml(d, HtmlOptions()));
        QVERIFY2(html.contains(QLatin1String("<p>click</p>")), qPrintable(html));
        QVERIFY(!html.contains(QLatin1String("javascript")));
        QByteArray nest = "<w:p><w:r><w:t>deep</w:t></w:r></w:p>";
        for (int i = 0; i < 60; ++i) nest = "<w:tbl><w:tblGrid><w:gridCol w:w=\"1000\"/></w:tblGrid><w:tr><w:tc>" + nest + "<w:p/></w:tc></w:tr></w:tbl>";
        Document e;
        QVERIFY2(readDocx(htmlPackage(nest + "<w:p/>", htmlStyles(), htmlNumbering()), &e, &err), qPrintable(err));
        const QString deep = QString::fromUtf8(documentToHtml(e, HtmlOptions()));
        QVERIFY(deep.count(QLatin1String("<table")) <= kMostHtmlDepth);
        QVERIFY(!deep.contains(QLatin1String("deep")));
    }

    // A web page is read into the paragraphs of a document: headings, emphasis, list markers, tables with joined columns; a script, a style sheet, and a picture from an address are not
    // read or fetched, and a page past the limit is refused.
    void aWebPageIsReadIntoParagraphsAndNothingIsFetched()
    {
        const QByteArray page =
            "<!DOCTYPE html><html><head><title>T</title><style>p{color:red}</style><script>alert(1)</script></head><body>"
            "<h1>Big &amp; bold</h1><p>Some <b>strong</b> and <i>slanted</i> words<sup>2</sup><img src=\"http://example.invalid/x.png\"></p>"
            "<ul><li>one</li><li>two</li></ul><ol><li>first</li></ol>"
            "<table border=\"1\"><tr><td colspan=\"2\">joined</td></tr><tr><td>a</td><td>b</td></tr></table></body></html>";
        QVERIFY(looksLikeHtml(page));
        QVERIFY(!looksLikeHtml("{\\rtf1 hello"));
        Document d;
        QString err;
        QVERIFY2(readHtml(page, &d, &err), qPrintable(err));
        QStringList texts;
        QStringList styles;
        for (const Block &b : d.body)
            if (!b.isRaw) {
                QString t;
                for (const Inline &in : b.para.content) t += in.text;
                texts << t;
                styles << b.para.props.style;
            }
        QVERIFY2(texts.contains(QStringLiteral("Big & bold")), qPrintable(texts.join('|')));
        QCOMPARE(styles[texts.indexOf(QStringLiteral("Big & bold"))], QStringLiteral("Heading1"));
        QVERIFY(texts.contains(QStringLiteral("Some strong and slanted words2")));
        QVERIFY(texts.contains(QStringLiteral("one")));   // (a list is a real list: the marker is the list's, not text)
        QVERIFY(texts.contains(QStringLiteral("first")));
        QVERIFY(!texts.join(QLatin1Char('|')).contains(QLatin1String("alert")));
        QVERIFY(!texts.join(QLatin1Char('|')).contains(QLatin1String("color:red")));
        bool bold = false, italic = false, sup = false;
        for (const Block &b : d.body)
            if (!b.isRaw)
                for (const Inline &in : b.para.content) {
                    bold |= in.text == QLatin1String("strong") && in.props.bold.value_or(false);
                    italic |= in.text == QLatin1String("slanted") && in.props.italic.value_or(false);
                    sup |= in.props.vertAlign == QLatin1String("superscript");
                }
        QVERIFY(bold && italic && sup);
        int cells = 0, spans = 0;
        for (const Block &b : d.body)
            if (b.isRaw && b.tag == QLatin1String("tc") && b.role == Inline::Open) {
                ++cells;
                spans += b.table && b.table->span == 2;
            }
        QCOMPARE(cells, 3);
        QCOMPARE(spans, 1);
        // What was read saves as a .docx that reads back.
        const QByteArray docx = writeDocx(d);
        Document again;
        QVERIFY(!docx.isEmpty() && readDocx(docx, &again, &err));
        QCOMPARE(again.body.size(), d.body.size());
        // Too large.
        Document big;
        QVERIFY(!readHtml(QByteArray(int(kMostHtmlBytes) + 1, 'a'), &big, &err));
        QVERIFY(!err.isEmpty());
    }

    void aWebPageKeepsItsLinksItsListsAndItsPicturesFromTheFolderOrTheAddressItself()
    {
        QTemporaryDir dir;
        QImage pic(40, 20, QImage::Format_RGB32);
        pic.fill(Qt::red);
        QByteArray png;
        {
            QBuffer b(&png);
            b.open(QIODevice::WriteOnly);
            pic.save(&b, "PNG");
        }
        {
            QFile f(dir.filePath(QStringLiteral("beside.png")));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(png);
        }
        QTemporaryDir outside;
        {
            QFile f(outside.filePath(QStringLiteral("secret.png")));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(png);
        }
        const QByteArray page =
            "<html><body><p>Go <a href=\"https://example.com/x?a=1&amp;b=2\">to the site</a>, <a href=\"mailto:a@example.com\">mail</a>, <a href=\"javascript:alert(1)\">no</a>.</p>"
            "<p>A <img src=\"data:image/png;base64," + png.toBase64() + "\" width=\"80\" height=\"40\"> and <img src=\"beside.png\"> and <img src=\"http://example.invalid/x.png\">"
            " and <img src=\"" + QUrl::fromLocalFile(outside.filePath(QStringLiteral("secret.png"))).toEncoded() + "\"> and <img src=\"../secret.png\"> end.</p>"
            "<ul><li>one<ul><li>nested</li></ul></li><li>two</li></ul><ol><li>first</li><li>second</li></ol><ol><li>again</li></ol></body></html>";
        Document d;
        QString err;
        QVERIFY2(readHtml(page, &d, &err, dir.path()), qPrintable(err));
        // Links: an external relationship each for https and mailto, none for a script address.
        int links = 0;
        QStringList targets;
        for (const Relationship &r : d.mainRelationships)
            if (r.external && r.type.endsWith(QLatin1String("/hyperlink"))) targets << r.target;
        QCOMPARE(targets, (QStringList{"https://example.com/x?a=1&b=2", "mailto:a@example.com"}));
        for (const Block &b : d.body)
            if (!b.isRaw)
                for (const Inline &in : b.para.content) links += in.kind == Inline::ParaAtom && in.tag == QLatin1String("hyperlink") && in.role == Inline::Open;
        QCOMPARE(links, 2);
        // Pictures: the one in the page and the one beside it; not the one from the network, a file elsewhere, or a path that climbs out.
        int drawings = 0;
        for (const Block &b : d.body)
            if (!b.isRaw)
                for (const Inline &in : b.para.content) drawings += in.kind == Inline::RunAtom && in.tag == QLatin1String("drawing");
        QCOMPARE(drawings, 2);
        int media = 0;
        for (const KeptPart &p : d.parts) media += p.name.startsWith(QLatin1String("/word/media/")) && p.contentType == QLatin1String("image/png") && p.data == png;
        QCOMPARE(media, 2);
        // Lists are lists: each item has a list and a level, and the second ordered list is numbered from one again.
        QVector<std::pair<int, int>> numbered;   // (numId, ilvl) of each list item
        QStringList itemTexts;
        for (const Block &b : d.body)
            if (!b.isRaw && b.para.props.numId) {
                numbered.push_back({*b.para.props.numId, b.para.props.ilvl.value_or(0)});
                QString t;
                for (const Inline &in : b.para.content) t += in.text;
                itemTexts << t;
            }
        QCOMPARE(itemTexts, (QStringList{"one", "nested", "two", "first", "second", "again"}));
        QCOMPARE(numbered[0].first, numbered[2].first);   // (one and two are the one list)
        QCOMPARE(numbered[1].second, 1);                   // (nested is a level down)
        QCOMPARE(numbered[3].first, numbered[4].first);
        QVERIFY(numbered[3].first != numbered[0].first);   // (numbers, not bullets)
        QVERIFY(numbered[5].first != numbered[3].first);   // (a new list begins again at 1)
        const Num *again = d.numbering.num(numbered[5].first);
        QVERIFY(again && again->startOverrides.value(0, 0) == 1);
        // It saves as a package that reads back with the same pictures, links, and lists.
        const QByteArray docx = writeDocx(d);
        Document back;
        QVERIFY2(!docx.isEmpty() && readDocx(docx, &back, &err), qPrintable(err));
        int backMedia = 0, backLinks = 0;
        for (const KeptPart &p : back.parts) backMedia += p.name.startsWith(QLatin1String("/word/media/"));
        for (const Relationship &r : back.mainRelationships) backLinks += r.external && r.type.endsWith(QLatin1String("/hyperlink"));
        QCOMPARE(backMedia, 2);
        QCOMPARE(backLinks, 2);
        // Without a folder no file is read; a page of many pictures is cut off at the limit.
        Document noFolder;
        QVERIFY(readHtml(page, &noFolder, &err));
        int drawn = 0;
        for (const Block &b : noFolder.body)
            if (!b.isRaw)
                for (const Inline &in : b.para.content) drawn += in.kind == Inline::RunAtom;
        QCOMPARE(drawn, 1);   // (the picture in the page itself)
        QByteArray many = "<html><body><p>";
        for (int i = 0; i < kMostHtmlImages + 50; ++i) many += "<img src=\"data:image/png;base64," + png.toBase64() + "\">";
        many += "</p></body></html>";
        Document crowded;
        QVERIFY(readHtml(many, &crowded, &err));
        int crowd = 0;
        for (const Block &b : crowded.body)
            if (!b.isRaw)
                for (const Inline &in : b.para.content) crowd += in.kind == Inline::RunAtom;
        QCOMPARE(crowd, kMostHtmlImages);
    }

    void roundTripKeepsPartsAndTheirRelationshipsAsTheyWere()
    {
        Made m;
        m.body = R"(<w:p><w:r><w:t>x</w:t></w:r></w:p>)";
        const QByteArray picture("\x89PNG\r\n\x1a\n\0\0\0\rIHDR\xff\xfe binary \x80\x81", 28);
        const QByteArray header = xmlDoc(QByteArray("<w:hdr ") + kW + "><w:p><w:r><w:t>Header &amp; text</w:t></w:r></w:p></w:hdr>");
        m.extra.insert(QStringLiteral("/word/media/image1.png"), picture);
        m.extra.insert(QStringLiteral("/word/header1.xml"), header);
        m.extra.insert(QStringLiteral("/customXml/item1.xml"), xmlDoc("<root xmlns=\"urn:x\"><item/></root>"));
        Document d;
        QVERIFY(readDocx(m.build(), &d));
        QByteArray out = writeDocx(d);
        QVERIFY(!out.isEmpty());
        Package a, b;
        QVERIFY(a.read(m.build()));
        QVERIFY(b.read(out));
        for (const QString &name : {QStringLiteral("/word/media/image1.png"), QStringLiteral("/word/header1.xml"), QStringLiteral("/customXml/item1.xml")}) {
            QVERIFY2(b.hasPart(name), qPrintable(name));
            QCOMPARE(b.part(name), a.part(name));
            QCOMPARE(b.contentType(name), a.contentType(name));
        }
        // The links, with the Ids that the document's XML refers to them by.
        const QVector<Relationship> was = a.relationships(QStringLiteral("/word/document.xml")), now = b.relationships(QStringLiteral("/word/document.xml"));
        QCOMPARE(now.size(), was.size());
        for (const Relationship &r : was) {
            const Relationship n = b.relationship(QStringLiteral("/word/document.xml"), r.id);
            QCOMPARE(n.target, r.target);
            QCOMPARE(n.type, r.type);
        }
        QCOMPARE(b.mainPart(), QStringLiteral("/word/document.xml"));
        // Written again from what was read, it comes out the same.
        Document d2;
        QVERIFY(readDocx(out, &d2));
        QCOMPARE(writeDocx(d2), out);
    }

    // A table is the blocks of its parts: an Open block of the table with its properties and grid as written, one for each row and each cell with the cell's paragraphs
    // after it, and a Close block of each; what the table says is read into the Open blocks' marks, and what is written is the bytes.
    void aTableIsReadAsItsPartsAndWrittenBackAsItWas()
    {
        const QByteArray nested = R"(<w:tbl><w:tblPr><w:tblW w:w="1000" w:type="dxa"/></w:tblPr><w:tblGrid><w:gridCol w:w="1000"/></w:tblGrid><w:tr><w:tc><w:p><w:r><w:t>deep</w:t></w:r></w:p></w:tc></w:tr></w:tbl>)";
        const QByteArray table =
            R"(<w:tbl><w:tblPr><w:tblStyle w:val="Grid"/><w:tblW w:w="5000" w:type="pct"/><w:jc w:val="center"/><w:tblInd w:w="115" w:type="dxa"/>)"
            R"(<w:tblBorders><w:top w:val="single" w:sz="8" w:space="0" w:color="FF0000"/><w:left w:val="double" w:sz="4" w:space="0" w:color="auto"/><w:insideH w:val="dotted" w:sz="2" w:space="0" w:color="0000FF"/></w:tblBorders>)"
            R"(<w:tblLayout w:type="fixed"/><w:tblCellMar><w:top w:w="10" w:type="dxa"/><w:left w:w="100" w:type="dxa"/></w:tblCellMar><w:tblLook w:val="04A0" w:firstRow="1" w:lastRow="0" w:firstColumn="1" w:lastColumn="0" w:noHBand="0" w:noVBand="1"/></w:tblPr>)"
            R"(<w:tblGrid><w:gridCol w:w="2000"/><w:gridCol w:w="3000"/><w:gridCol w:w="4000"/></w:tblGrid>)"
            R"(<w:tr w:rsidR="00AA"><w:trPr><w:cantSplit/><w:trHeight w:val="500" w:hRule="exact"/><w:tblHeader/></w:trPr>)"
            R"(<w:tc><w:tcPr><w:tcW w:w="5000" w:type="dxa"/><w:gridSpan w:val="2"/><w:vMerge w:val="restart"/><w:tcBorders><w:bottom w:val="single" w:sz="12" w:space="0" w:color="00FF00"/></w:tcBorders><w:shd w:val="clear" w:color="auto" w:fill="FFFF00"/><w:vAlign w:val="center"/></w:tcPr><w:p><w:r><w:t>A</w:t></w:r></w:p>)" + nested + R"(<w:p/></w:tc>)"
            R"(<w:tc><w:tcPr><w:tcW w:w="4000" w:type="dxa"/><w:tcMar><w:left w:w="50" w:type="dxa"/></w:tcMar><w:noWrap/></w:tcPr><w:p><w:r><w:t>B</w:t></w:r></w:p><w:p><w:r><w:t>B2</w:t></w:r></w:p></w:tc></w:tr>)"
            R"(<w:bookmarkStart w:id="3" w:name="between"/><w:bookmarkEnd w:id="3"/>)"
            R"(<w:tr><w:trPr><w:gridBefore w:val="1"/><w:wBefore w:w="2000" w:type="dxa"/><w:hidden/></w:trPr><w:tc><w:tcPr><w:tcW w:w="3000" w:type="dxa"/><w:vMerge/></w:tcPr><w:p/></w:tc><w:tc><w:p><w:r><w:t>C</w:t></w:r></w:p></w:tc></w:tr></w:tbl>)";
        Made m;
        m.body = "<w:p><w:r><w:t>before</w:t></w:r></w:p>" + table + R"(<w:p><w:r><w:t>after</w:t></w:r></w:p>)";
        Document d;
        QVERIFY(readDocx(m.build(), &d));
        // before, the table, after.
        QCOMPARE(d.body.size(), 31);   // before; the table's start; row 1 (start, cell A: start, a paragraph, the nested table's 7, a paragraph, end; cell B: start, two paragraphs, end; end);
                                       // the two kept bookmark pieces; row 2 (start, two cells of three, end); the table's end; after
        int tables = 0, rows = 0, cells = 0, raws = 0;
        const TableMark *first = nullptr, *firstRow = nullptr, *firstCell = nullptr, *secondCell = nullptr, *vContinue = nullptr, *secondRow = nullptr;
        int rowNumber = 0, cellNumber = 0;
        for (const Block &b : d.body) {
            if (!b.isRaw) continue;
            if (b.role == Inline::Open && b.table) {
                tables += b.tag == QLatin1String("tbl");
                rows += b.tag == QLatin1String("tr");
                cells += b.tag == QLatin1String("tc");
                if (b.tag == QLatin1String("tbl") && !first) first = b.table.get();
                if (b.tag == QLatin1String("tr")) {
                    ++rowNumber;   // (the file's second row comes after the nested table's)
                    if (rowNumber == 1) firstRow = b.table.get();
                    else if (rowNumber == 3) secondRow = b.table.get();
                }
                if (b.tag == QLatin1String("tc")) {
                    ++cellNumber;   // (A, the nested table's, B, then the second row's two)
                    if (cellNumber == 1) firstCell = b.table.get();
                    else if (cellNumber == 3) secondCell = b.table.get();
                    else if (cellNumber == 4) vContinue = b.table.get();
                }
            } else if (b.role == Inline::Single) {
                ++raws;
            }
        }
        QCOMPARE(tables, 2);   // (one of them in a cell)
        QCOMPARE(rows, 3);
        QCOMPARE(cells, 5);
        QCOMPARE(raws, 2);     // (the bookmark between the rows, and its end)
        QVERIFY(first && firstRow && firstCell && secondCell && vContinue && secondRow);
        QCOMPARE(vContinue->vMerge, QStringLiteral("continue"));
        QCOMPARE(first->grid, (QVector<int>{2000, 3000, 4000}));
        QCOMPARE(first->style, QStringLiteral("Grid"));
        QCOMPARE(first->width.type, QStringLiteral("pct"));
        QCOMPARE(first->width.w, 5000);
        QCOMPARE(first->jc, QStringLiteral("center"));
        QCOMPARE(first->indent.w, 115);
        QCOMPARE(first->layout, QStringLiteral("fixed"));
        QCOMPARE(first->top.val, QStringLiteral("single"));
        QCOMPARE(first->top.size, 8);
        QCOMPARE(first->top.color, QStringLiteral("FF0000"));
        QCOMPARE(first->left.val, QStringLiteral("double"));
        QCOMPARE(first->insideH.val, QStringLiteral("dotted"));
        QVERIFY(!first->bottom.stated());
        QVERIFY(first->marTop && first->marTop->w == 10 && first->marLeft && first->marLeft->w == 100 && !first->marRight);
        QCOMPARE(first->look, 0x04A0);   // (the first row and column, no column bands)
        QVERIFY(firstRow->cantSplit && firstRow->header);
        QCOMPARE(firstRow->height, 500);
        QCOMPARE(firstRow->heightRule, QStringLiteral("exact"));
        QCOMPARE(secondRow->gridBefore, 1);
        QVERIFY(secondRow->hidden && !firstRow->hidden);   // (a row that says it is hidden is)
        QCOMPARE(secondRow->widthBefore.w, 2000);
        QCOMPARE(firstCell->span, 2);
        QCOMPARE(firstCell->vMerge, QStringLiteral("restart"));
        QCOMPARE(firstCell->cellWidth.w, 5000);
        QCOMPARE(firstCell->bottom.color, QStringLiteral("00FF00"));
        QCOMPARE(firstCell->shdFill, QStringLiteral("FFFF00"));
        QCOMPARE(firstCell->vAlign, QStringLiteral("center"));
        QVERIFY(secondCell->noWrap && secondCell->cMarLeft && secondCell->cMarLeft->w == 50);
        // Written, the table is what it was.
        QVERIFY(documentXmlOf(writeDocx(d)).contains(table));
        Document again;
        QVERIFY(readDocx(writeDocx(d), &again));
        QCOMPARE(writeDocx(again), writeDocx(d));
    }

    // A table is written as it was read while its blocks are as they were; one whose text, formatting, or structure changed is written from its blocks (with the
    // nested table in it, which did not change, still as it was).
    void aTableThatChangedIsWrittenFromItsBlocksAndOneThatDidNotAsItWas()
    {
        const QByteArray inner = R"(<w:tbl><w:tblGrid><w:gridCol w:w="1000"/></w:tblGrid><w:tr><w:tc><w:p><w:r><w:t>inner</w:t></w:r></w:p></w:tc></w:tr></w:tbl>)";
        // (Spaces and new lines between the elements, runs that a writer would join, and a text without xml:space: all kept while nothing changes.)
        const QByteArray table = "<w:tbl>\n  <w:tblGrid><w:gridCol w:w=\"3000\"/></w:tblGrid>\n  <w:tr>\n    <w:tc><w:p><w:r><w:t>one</w:t></w:r><w:r><w:t>two</w:t></w:r></w:p>" + inner +
                                 "<w:p/></w:tc>\n  </w:tr>\n</w:tbl>";
        Made m;
        m.body = "<w:p><w:r><w:t>x</w:t></w:r></w:p>" + table;
        Document d;
        QVERIFY(readDocx(m.build(), &d));
        QVERIFY(documentXmlOf(writeDocx(d)).contains(table));
        // The paragraph in the outer cell is changed: that table is written from its blocks, and the inner one as it was.
        int changed = -1;
        for (int i = 0; i < d.body.size(); ++i)
            if (!d.body[i].isRaw && !d.body[i].para.content.isEmpty() && d.body[i].para.content[0].text == QLatin1String("one")) changed = i;
        QVERIFY(changed > 0);
        d.body[changed].para.content[0].text = QStringLiteral("uno");
        const QByteArray out = documentXmlOf(writeDocx(d));
        QVERIFY(!out.contains(table));
        QVERIFY(out.contains("uno"));
        QVERIFY(out.contains(inner));
        QVERIFY(out.contains("<w:tc>"));
        // And a damaged block structure (a row that is not closed) leaves nothing half written: the pieces without partners are not written.
        Document d2;
        QVERIFY(readDocx(m.build(), &d2));
        for (int i = d2.body.size() - 1; i >= 0; --i)
            if (d2.body[i].isRaw && d2.body[i].role == Inline::Close && d2.body[i].tag == QLatin1String("tr")) {
                d2.body.removeAt(i);
                break;
            }
        XmlTree t;
        QVERIFY2(t.parse(documentXmlOf(writeDocx(d2))), "the document is well formed");
    }

    // Rows that a content control holds (nested controls too), and a cell that one holds, are the table's rows and cells: read as such, with the controls kept open and closed
    // between them; and written as they were while nothing changes, and as nested as they were when something does.
    void rowsAndCellsInContentControlsAreTheTablesOwn()
    {
        const QByteArray rowControls = R"(<w:sdt><w:sdtPr><w:id w:val="1"/></w:sdtPr><w:sdtContent><w:sdt><w:sdtPr><w:id w:val="2"/></w:sdtPr><w:sdtContent>)"
                                       R"(<w:tr><w:sdt><w:sdtPr><w:id w:val="3"/></w:sdtPr><w:sdtContent><w:tc><w:p><w:r><w:t>Choose an item.</w:t></w:r></w:p></w:tc></w:sdtContent></w:sdt>)"
                                       R"(<w:tc><w:p><w:r><w:t>Here is a sample</w:t></w:r></w:p></w:tc></w:tr></w:sdtContent></w:sdt></w:sdtContent></w:sdt>)";
        const QByteArray table = R"(<w:tbl><w:tblGrid><w:gridCol w:w="3000"/><w:gridCol w:w="3000"/></w:tblGrid>)"
                                 R"(<w:tr><w:tc><w:p><w:r><w:t>Note</w:t></w:r></w:p></w:tc><w:tc><w:p><w:r><w:t>Details</w:t></w:r></w:p></w:tc></w:tr>)" + rowControls + "</w:tbl>";
        Made m;
        m.body = "<w:p><w:r><w:t>before</w:t></w:r></w:p>" + table;
        Document d;
        QVERIFY(readDocx(m.build(), &d));
        QStringList texts, tags;
        for (const Block &b : d.body) {
            if (!b.isRaw) {
                QString text;
                for (const Inline &in : b.para.content) text += in.text;
                texts << text;
            } else {
                tags << QString(b.role == Inline::Open ? "+" : b.role == Inline::Close ? "-" : "=") + b.tag;
            }
        }
        QCOMPARE(texts, (QStringList{QStringLiteral("before"), QStringLiteral("Note"), QStringLiteral("Details"), QStringLiteral("Choose an item."), QStringLiteral("Here is a sample")}));
        QCOMPARE(tags, (QStringList{"+tbl", "+tr", "+tc", "-tc", "+tc", "-tc", "-tr", "+sdt", "+sdt", "+tr", "+sdt", "+tc", "-tc", "-sdt", "+tc", "-tc", "-tr", "-sdt", "-sdt", "-tbl"}));
        QVERIFY(documentXmlOf(writeDocx(d)).contains(table));
        // One of the cells' text is changed: the table is written from its blocks, with the controls where they were.
        for (Block &b : d.body)
            if (!b.isRaw && !b.para.content.isEmpty() && b.para.content[0].text == QLatin1String("Here is a sample")) b.para.content[0].text = QStringLiteral("Changed");
        const QByteArray out = documentXmlOf(writeDocx(d));
        QVERIFY(!out.contains(table));
        QVERIFY(out.contains(">Changed<"));
        XmlTree t;
        QVERIFY2(t.parse(out), "the document is well formed");
        QVERIFY(out.contains("<w:sdtContent><w:sdt><w:sdtPr><w:id w:val=\"2\"/></w:sdtPr><w:sdtContent><w:tr>"));
        QVERIFY(out.contains("<w:tr><w:sdt><w:sdtPr><w:id w:val=\"3\"/></w:sdtPr><w:sdtContent><w:tc>"));
        QVERIFY(out.contains("</w:tc></w:sdtContent></w:sdt><w:tc>"));
    }

    // Content controls nested without end do not make a table that is read as one (a limit stands in for the table, which is kept whole).
    void contentControlsRoundRowsAreBounded()
    {
        QByteArray open, close;
        for (int i = 0; i < 60; ++i) {   // (more than the controls are followed to, fewer than the XML is allowed to be nested)
            open += R"(<w:sdt><w:sdtPr><w:id w:val="9"/></w:sdtPr><w:sdtContent>)";
            close += "</w:sdtContent></w:sdt>";
        }
        Made m;
        m.body = R"(<w:tbl><w:tblGrid><w:gridCol w:w="3000"/></w:tblGrid>)" + open + R"(<w:tr><w:tc><w:p><w:r><w:t>deep</w:t></w:r></w:p></w:tc></w:tr>)" + close + "</w:tbl>";
        Document d;
        QVERIFY(readDocx(m.build(), &d));
        QVERIFY(documentXmlOf(writeDocx(d)).contains(m.body));
        XmlTree t;
        QVERIFY2(t.parse(documentXmlOf(writeDocx(d))), "the document is well formed");
    }

    // A table style is what it says over the styles it is based on: borders and margins side by side, paragraph and run properties over one another, and the parts
    // of it for the first row and the like each with its own.
    void aTableStyleIsReadWithTheStylesItIsBasedOn()
    {
        Made m;
        m.body = "<w:p/>";
        m.styles =
            R"(<w:style w:type="table" w:default="1" w:styleId="TableNormal"><w:name w:val="Normal Table"/><w:tblPr><w:tblInd w:w="0" w:type="dxa"/><w:tblCellMar><w:top w:w="0" w:type="dxa"/><w:left w:w="108" w:type="dxa"/><w:bottom w:w="0" w:type="dxa"/><w:right w:w="108" w:type="dxa"/></w:tblCellMar></w:tblPr></w:style>)"
            R"(<w:style w:type="table" w:styleId="Grid"><w:name w:val="Grid"/><w:basedOn w:val="TableNormal"/><w:pPr><w:spacing w:after="0" w:line="240" w:lineRule="auto"/></w:pPr>)"
            R"(<w:tblPr><w:tblBorders><w:top w:val="single" w:sz="4" w:space="0" w:color="auto"/><w:left w:val="single" w:sz="4" w:space="0" w:color="auto"/><w:insideH w:val="single" w:sz="4" w:space="0" w:color="auto"/></w:tblBorders></w:tblPr></w:style>)"
            R"(<w:style w:type="table" w:styleId="Fancy"><w:name w:val="Fancy"/><w:basedOn w:val="Grid"/><w:rPr><w:b/></w:rPr><w:pPr><w:jc w:val="center"/></w:pPr>)"
            R"(<w:tblPr><w:tblStyleRowBandSize w:val="2"/><w:tblBorders><w:top w:val="double" w:sz="8" w:space="0" w:color="FF0000"/></w:tblBorders></w:tblPr><w:tcPr><w:vAlign w:val="center"/></w:tcPr>)"
            R"(<w:tblStylePr w:type="firstRow"><w:rPr><w:color w:val="FF0000"/></w:rPr><w:tcPr><w:tcBorders><w:bottom w:val="double" w:sz="4" w:space="0" w:color="auto"/></w:tcBorders><w:shd w:val="clear" w:color="auto" w:fill="000000"/></w:tcPr></w:tblStylePr>)"
            R"(<w:tblStylePr w:type="band1Horz"><w:tcPr><w:shd w:val="clear" w:color="auto" w:fill="EEEEEE"/></w:tcPr></w:tblStylePr></w:style>)";
        Document d;
        QVERIFY(readDocx(m.build(), &d));
        const TableStyleDef &fancy = d.styles.tableStyle(QStringLiteral("Fancy"));
        QCOMPARE(fancy.base.tbl.top.val, QStringLiteral("double"));       // (its own over Grid's)
        QCOMPARE(fancy.base.tbl.top.color, QStringLiteral("FF0000"));
        QCOMPARE(fancy.base.tbl.left.val, QStringLiteral("single"));      // (Grid's)
        QCOMPARE(fancy.base.tbl.insideH.val, QStringLiteral("single"));
        QVERIFY(fancy.base.tbl.marLeft && fancy.base.tbl.marLeft->w == 108 && fancy.base.tbl.marRight && fancy.base.tbl.marTop && fancy.base.tbl.marTop->w == 0);   // (TableNormal's)
        QVERIFY(fancy.base.pPr && fancy.base.pPr->after && *fancy.base.pPr->after == 0 && fancy.base.pPr->jc == QLatin1String("center"));
        QVERIFY(fancy.base.rPr && fancy.base.rPr->bold && *fancy.base.rPr->bold);
        QCOMPARE(fancy.base.cell.vAlign, QStringLiteral("center"));
        QVERIFY(fancy.rowBand && *fancy.rowBand == 2 && !fancy.colBand);
        QVERIFY(fancy.parts.contains(QStringLiteral("firstRow")) && fancy.parts.contains(QStringLiteral("band1Horz")));
        QCOMPARE(fancy.parts[QStringLiteral("firstRow")].cell.shdFill, QStringLiteral("000000"));
        QCOMPARE(fancy.parts[QStringLiteral("firstRow")].cell.bottom.val, QStringLiteral("double"));
        QCOMPARE(fancy.parts[QStringLiteral("firstRow")].rPr->color->val, QStringLiteral("FF0000"));
        QCOMPARE(fancy.parts[QStringLiteral("band1Horz")].cell.shdFill, QStringLiteral("EEEEEE"));
        // The table style the file calls the default, and one it has none of.
        QCOMPARE(d.styles.defaultId(QStringLiteral("table")), QStringLiteral("TableNormal"));
        QVERIFY(d.styles.tableStyle(QStringLiteral("None")).parts.isEmpty() && !d.styles.tableStyle(QStringLiteral("None")).base.tbl.top.stated());
        // A paragraph in a cell has the style's properties under its own style's.
        TableLayer layer;
        layer.p = *fancy.base.pPr;
        layer.r = *fancy.base.rPr;
        layer.key = QStringLiteral("fancy");
        QVERIFY(!d.styles.paragraph(QStringLiteral("Normal")).after);
        const ParaProps in = d.styles.paragraph(QStringLiteral("Normal"), &layer);
        QVERIFY(in.after && *in.after == 0 && in.jc == QLatin1String("center"));
        QVERIFY(d.styles.run(QStringLiteral("Normal"), QString(), &layer).bold.value_or(false));
        QVERIFY(!d.styles.run(QStringLiteral("Normal"), QString()).bold.value_or(false));
    }

    // A cell with no paragraph in a damaged file is given one, and a table past a limit (columns, depth) is kept whole as XML and shown as a stand-in, as before.
    void tablesPastTheLimitsAreKeptWholeAndCellsWithNothingGetAParagraph()
    {
        Document d;
        QVERIFY(readDocx(Made{R"(<w:tbl><w:tblGrid><w:gridCol w:w="2000"/></w:tblGrid><w:tr><w:tc/></w:tr></w:tbl>)", {}, {}, {}}.build(), &d));
        int paragraphs = 0;
        for (const Block &b : d.body) paragraphs += !b.isRaw;
        QCOMPARE(paragraphs, 1);
        // Too many columns in a row: the table is one stand-in block, written as it was.
        QByteArray wide = "<w:tbl><w:tr>";
        for (int i = 0; i < kMaxTableColumns + 1; ++i) wide += "<w:tc><w:p/></w:tc>";
        wide += "</w:tr></w:tbl>";
        QVERIFY(readDocx(Made{wide, {}, {}, {}}.build(), &d));
        QCOMPARE(d.body.size(), 1);
        QVERIFY(d.body[0].isRaw && d.body[0].role == Inline::Single && !d.body[0].display.isEmpty());
        QCOMPARE(d.body[0].raw, wide);
        // A table with no row is kept whole too.
        QVERIFY(readDocx(Made{"<w:tbl><w:tblPr/></w:tbl>", {}, {}, {}}.build(), &d));
        QCOMPARE(d.body.size(), 1);
        QVERIFY(d.body[0].isRaw && !d.body[0].display.isEmpty());
        // Nested more deeply than the limit: the tables down to it are read, the one below is a stand-in in a cell.
        QByteArray deep;
        for (int i = 0; i < kMaxTableDepth + 3; ++i) deep += "<w:tbl><w:tr><w:tc><w:p><w:r><w:t>level " + QByteArray::number(i) + "</w:t></w:r></w:p>";
        for (int i = 0; i < kMaxTableDepth + 3; ++i) deep += "</w:tc></w:tr></w:tbl><w:p/>";
        QVERIFY(readDocx(Made{deep, {}, {}, {}}.build(), &d));
        int open = 0, standIns = 0;
        for (const Block &b : d.body) {
            open += b.isRaw && b.role == Inline::Open && b.tag == QLatin1String("tbl");
            standIns += b.isRaw && b.role == Inline::Single && !b.display.isEmpty();
        }
        QCOMPARE(open, kMaxTableDepth);
        QCOMPARE(standIns, 1);
        QVERIFY(documentXmlOf(writeDocx(d)).contains("level " + QByteArray::number(kMaxTableDepth + 2) + "<"));
    }

    // A document lays out at most kMaxTableCells cells in its tables: the table that would be past that is a stand-in, kept as it was, and the file's reader says that
    // a table was kept so (with how many), and says nothing when all are shown as tables.
    void tablesPastTheDocumentsCellsAreKeptWholeAndSaidSo()
    {
        auto grid = [](int rows, int cols) {
            QByteArray t = "<w:tbl><w:tblGrid>";
            for (int c = 0; c < cols; ++c) t += "<w:gridCol w:w=\"1000\"/>";
            t += "</w:tblGrid>";
            for (int r = 0; r < rows; ++r) {
                t += "<w:tr>";
                for (int c = 0; c < cols; ++c) t += "<w:tc><w:p/></w:tc>";
                t += "</w:tr>";
            }
            return t + "</w:tbl><w:p/>";
        };
        const int rows = kMaxTableCells / 10 * 6 / 10;   // (each of two tables holds three fifths of the cells the document may: the second is past them)
        const QByteArray first = grid(rows, 10), second = grid(rows, 10);
        Document d;
        ReadNotes notes;
        QVERIFY(readDocx(Made{first + second, {}, {}, {}}.build(), &d, nullptr, &notes));
        int open = 0, standIns = 0;
        for (const Block &b : d.body) {
            open += b.isRaw && b.role == Inline::Open && b.tag == QLatin1String("tbl");
            standIns += b.isRaw && b.role == Inline::Single && !b.display.isEmpty();
        }
        QCOMPARE(open, 1);
        QCOMPARE(standIns, 1);
        QCOMPARE(notes.notes.size(), 1);
        QVERIFY2(notes.notes[0].contains(QLatin1String("table")), qPrintable(notes.notes.join(QLatin1Char('|'))));
        QVERIFY(documentXmlOf(writeDocx(d)).contains(second.left(second.size() - 6)));   // (kept as it was: the table, not the paragraph after it)
        ReadNotes none;
        QVERIFY(readDocx(Made{first, {}, {}, {}}.build(), &d, nullptr, &none));
        QVERIFY2(none.notes.isEmpty(), qPrintable(none.notes.join(QLatin1Char('|'))));
    }

    void theCompatibilityModeIsReadFromTheSettings()
    {
        PackageWriter w;
        w.addPart(QStringLiteral("/word/document.xml"), xmlDoc(QByteArray("<w:document ") + kW + "><w:body><w:p/></w:body></w:document>"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
        w.addPart(QStringLiteral("/word/settings.xml"), xmlDoc(QByteArray("<w:settings ") + kW + "><w:compat><w:compatSetting w:name=\"compatibilityMode\" w:uri=\"http://schemas.microsoft.com/office/word\" w:val=\"15\"/></w:compat></w:settings>"),
                  QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.settings+xml"));
        w.addRelationship(QStringLiteral("/"), QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument"), QStringLiteral("/word/document.xml"));
        w.addRelationship(QStringLiteral("/word/document.xml"), QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/settings"), QStringLiteral("/word/settings.xml"));
        Document d;
        QVERIFY(readDocx(w.finish(), &d));
        QCOMPARE(d.compatMode, 15);
        QVERIFY(readDocx(Made{"<w:p/>", {}, {}, {}}.build(), &d));
        QCOMPARE(d.compatMode, 12);
    }

    void roundTripKeepsWhatItDoesNotUnderstandWhereItWas()
    {
        const QByteArray table = R"(<w:tbl><w:tblPr><w:tblW w:w="0" w:type="auto"/></w:tblPr><w:tblGrid><w:gridCol w:w="4680"/><w:gridCol w:w="4680"/></w:tblGrid><w:tr><w:tc><w:p><w:r><w:t>A</w:t></w:r></w:p></w:tc><w:tc><w:p><w:r><w:t>B</w:t></w:r></w:p></w:tc></w:tr></w:tbl>)";
        const QByteArray drawing = R"(<w:drawing><wp:inline xmlns:wp="urn:wp" distT="0"><wp:extent cx="914400" cy="914400"/></wp:inline></w:drawing>)";
        Made m;
        m.body = R"(<w:p w:rsidR="00A1"><w:pPr><w:pStyle w:val="X"/><w:suppressAutoHyphens/><w:contextualSpacing/><w:framePr w:w="10"/></w:pPr>)"
                 R"(<w:bookmarkStart w:id="0" w:name="_Toc1"/><w:r><w:rPr><w:rtl/><w:lang w:val="fr-FR"/><w:b/><w:rStyle w:val="Strong"/></w:rPr><w:t>Bonjour</w:t></w:r><w:bookmarkEnd w:id="0"/>)"
                 R"(<w:hyperlink r:id="rId9" w:history="1"><w:r><w:t>link</w:t></w:r></w:hyperlink>)"
                 R"(<w:r>)" + drawing + R"(</w:r><w:r><w:fldChar w:fldCharType="begin"/></w:r><w:r><w:instrText xml:space="preserve"> PAGE </w:instrText></w:r><w:r><w:fldChar w:fldCharType="separate"/></w:r><w:r><w:t>1</w:t></w:r><w:r><w:fldChar w:fldCharType="end"/></w:r></w:p>)" +
                 table + R"(<w:sdt><w:sdtPr><w:id w:val="5"/></w:sdtPr><w:sdtContent><w:p><w:r><w:t>inside</w:t></w:r></w:p></w:sdtContent></w:sdt>)" +
                 R"(<w:sectPr w:rsidR="00B2"><w:headerReference w:type="default" r:id="rId8"/><w:pgSz w:w="12240" w:h="15840"/><w:pgMar w:top="1440" w:right="1440" w:bottom="1440" w:left="1440" w:header="720" w:footer="720" w:gutter="0"/><w:docGrid w:linePitch="360"/></w:sectPr>)";
        Document d;
        QVERIFY(readDocx(m.build(), &d));
        // The table is the blocks of its parts; the paragraph holds the atoms.
        QCOMPARE(d.body.size(), 14);   // paragraph, table (start, row start, two cells of start, paragraph, end, then row end and table end), sdt start, paragraph, sdt end
        QVERIFY(d.body[1].isRaw && d.body[1].tag == QLatin1String("tbl") && d.body[1].role == Inline::Open);
        QCOMPARE(d.body[11].role, Inline::Open);
        QCOMPARE(d.body[13].role, Inline::Close);
        const QByteArray out = documentXmlOf(writeDocx(d));
        QVERIFY(out.contains(table));
        QVERIFY(out.contains(drawing));
        QVERIFY(out.contains(R"(<w:bookmarkStart w:id="0" w:name="_Toc1"/>)"));
        QVERIFY(out.contains(R"(<w:bookmarkEnd w:id="0"/>)"));
        QVERIFY(out.contains(R"(<w:hyperlink r:id="rId9" w:history="1">)"));
        QVERIFY(out.contains("</w:hyperlink>"));
        QVERIFY(out.contains(R"(<w:fldChar w:fldCharType="begin"/>)"));
        QVERIFY(out.contains(R"(<w:instrText xml:space="preserve"> PAGE </w:instrText>)"));
        QVERIFY(out.contains(R"(<w:sdt><w:sdtPr><w:id w:val="5"/></w:sdtPr><w:sdtContent>)"));
        QVERIFY(out.contains("</w:sdtContent></w:sdt>"));
        QVERIFY(out.contains(R"(<w:p w:rsidR="00A1">)"));
        QVERIFY(out.contains(R"(<w:sectPr w:rsidR="00B2">)"));
        QVERIFY(out.contains(R"(<w:headerReference w:type="default" r:id="rId8"/>)"));
        QVERIFY(out.contains(R"(<w:docGrid w:linePitch="360"/>)"));
        // Properties it has no field for come back, in the places the schema gives them.
        const int pStyle = out.indexOf("<w:pStyle"), framePr = out.indexOf("<w:framePr"), suppress = out.indexOf("<w:suppressAutoHyphens/>"), ctx = out.indexOf("<w:contextualSpacing/>");
        QVERIFY(pStyle >= 0 && pStyle < framePr && framePr < suppress && suppress < ctx);
        const int rStyle = out.indexOf("<w:rStyle"), b = out.indexOf("<w:b/>"), rtl = out.indexOf("<w:rtl/>"), lang = out.indexOf("<w:lang");
        QVERIFY(rStyle >= 0 && rStyle < b && b < rtl && rtl < lang);
        // And it reads back the same.
        Document again;
        QVERIFY(readDocx(writeDocx(d), &again));
        QCOMPARE(again.body.size(), d.body.size());
        QVERIFY(again.body[1].isRaw && again.body[1].tag == QLatin1String("tbl"));
        QCOMPARE(documentXmlOf(writeDocx(again)), out);
    }

    void aSliceKeepsThePrefixesAnInnerElementDeclared()
    {
        // The paragraph declares a prefix that its picture uses; the picture is kept with it.
        Made m;
        m.body = R"(<w:p xmlns:wp="urn:wp"><w:r><w:drawing><wp:inline/></w:drawing></w:r></w:p>)";
        Document d;
        QVERIFY(readDocx(m.build(), &d));
        const QByteArray out = documentXmlOf(writeDocx(d));
        XmlTree t;
        QVERIFY2(t.parse(out), "the written document is well formed with its prefixes declared");
    }

    void piecesFromAnotherFileGetTheirPrefixesDeclared()
    {
        // A picture kept as XML came from a file whose root declared wp and a; put in a document whose root does not, the prefixes are declared.
        Document d = newDocument();
        Block b;
        Inline pic;
        pic.kind = Inline::RunAtom;
        pic.tag = QStringLiteral("drawing");
        pic.raw = "<w:drawing><wp:inline><wp:extent cx=\"1\" cy=\"1\"/><a:graphic><a:graphicData uri=\"x\"/></a:graphic></wp:inline></w:drawing>";
        b.para.content.push_back(pic);
        Inline mark;
        mark.kind = Inline::ParaAtom;
        mark.tag = QStringLiteral("x");
        mark.raw = "<w14:foo w14:val=\"1\"/>";
        b.para.content.push_back(mark);
        d.body = {b};
        const QByteArray out = documentXmlOf(writeDocx(d));
        XmlTree t;
        QString why;
        QVERIFY2(t.parse(out, &why), qPrintable(why));
        QVERIFY(out.contains("xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\""));
        QVERIFY(out.contains("xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\""));
        QVERIFY(out.contains("xmlns:w14="));
        QCOMPARE(count(out, "xmlns:wp="), 1);
        // A root that declares them already is left as it is.
        Document again;
        QVERIFY(readDocx(writeDocx(d), &again));
        QCOMPARE(count(documentXmlOf(writeDocx(again)), "xmlns:wp="), 1);
    }

    void unpairedPiecesAreLeftOut()
    {
        Document d;
        QVERIFY(readDocx(Made{R"(<w:p/>)", {}, {}, {}}.build(), &d));
        auto text = [](const QString &s) { Inline i; i.text = s; return i; };
        auto atom = [](Inline::Kind kind, const QByteArray &raw, const QString &tag, const QString &key, Inline::Role role = Inline::Single) {
            Inline i;
            i.kind = kind;
            i.raw = raw;
            i.tag = tag;
            i.key = key;
            i.role = role;
            return i;
        };
        Block b;
        b.para.content = {text(QStringLiteral("a")),
                          atom(Inline::ParaAtom, "<w:bookmarkStart w:id=\"1\" w:name=\"gone\"/>", QStringLiteral("bookmarkStart"), QStringLiteral("1")),   // no end
                          atom(Inline::ParaAtom, "<w:bookmarkEnd w:id=\"2\"/>", QStringLiteral("bookmarkEnd"), QStringLiteral("2")),                       // no start
                          atom(Inline::ParaAtom, "<w:bookmarkStart w:id=\"3\" w:name=\"kept\"/>", QStringLiteral("bookmarkStart"), QStringLiteral("3")),
                          atom(Inline::ParaAtom, "<w:bookmarkEnd w:id=\"3\"/>", QStringLiteral("bookmarkEnd"), QStringLiteral("3")),
                          atom(Inline::ParaAtom, "<w:hyperlink r:id=\"rId1\">", QStringLiteral("hyperlink"), QString(), Inline::Open),                 // never closed
                          text(QStringLiteral("b")),
                          atom(Inline::RunAtom, "<w:fldChar w:fldCharType=\"begin\"/>", QStringLiteral("fldChar"), QStringLiteral("begin")),             // the field never ends
                          atom(Inline::RunAtom, "<w:instrText>X</w:instrText>", QStringLiteral("instrText"), QString()),
                          atom(Inline::RunAtom, "<w:fldChar w:fldCharType=\"end\"/>", QStringLiteral("fldChar"), QStringLiteral("end")),                  // (ends the one above)
                          atom(Inline::RunAtom, "<w:fldChar w:fldCharType=\"end\"/>", QStringLiteral("fldChar"), QStringLiteral("end")),                  // an end with no field
                          atom(Inline::RunAtom, "<w:fldChar w:fldCharType=\"begin\"/>", QStringLiteral("fldChar"), QStringLiteral("begin")),             // never ended
                          atom(Inline::ParaAtom, "</w:hyperlink>", QStringLiteral("hyperlink"), QString(), Inline::Close)};                              // (a close of a different tag stack)
        d.body.push_back(b);
        const QByteArray out = documentXmlOf(writeDocx(d));
        QCOMPARE(count(out, "w:bookmarkStart"), 1);
        QVERIFY(out.contains("w:name=\"kept\""));
        QVERIFY(!out.contains("gone"));
        QCOMPARE(count(out, "<w:bookmarkEnd"), 1);
        QCOMPARE(count(out, "<w:fldChar"), 2);   // one field, begin and end
        QCOMPARE(count(out, "<w:instrText"), 1);
        // The hyperlink was opened and then closed after other pieces: its tags pair up, so both stay.
        QCOMPARE(count(out, "hyperlink"), 2);
    }

    void aNewDocumentIsWholeAndOpensAgain()
    {
        Document d = newDocument();
        QVERIFY(!d.styles.styles.isEmpty());
        QVERIFY(d.styles.find(QStringLiteral("Heading1")));
        const QByteArray zip = writeDocx(d);
        QVERIFY(!zip.isEmpty());
        Package p;
        QVERIFY(p.read(zip));
        QCOMPARE(p.mainPart(), QStringLiteral("/word/document.xml"));
        QVERIFY(p.hasPart(QStringLiteral("/word/styles.xml")));
        XmlTree t;
        for (const QString &name : p.partNames()) {
            if (name.endsWith(QLatin1String(".xml"))) QVERIFY2(t.parse(p.part(name)), qPrintable(name));
        }
        Document back;
        QString err;
        QVERIFY2(readDocx(zip, &back, &err), qPrintable(err));
        QCOMPARE(back.styles.styles.size(), d.styles.styles.size());
        QVERIFY(back.numbering.abstractOf(2));
        QCOMPARE(back.numbering.abstractOf(2)->levels[0].numFmt, QStringLiteral("decimal"));   // (list 2 is the numbered one, list 1 the bulleted one)
        QCOMPARE(back.numbering.abstractOf(1)->levels[1].text, QString::fromUtf8("◦"));
        QCOMPARE(back.styles.paragraph(QStringLiteral("Heading1")).outlineLvl, std::optional<int>(0));
        QVERIFY(back.hasTheme);
        QCOMPARE(back.defaultTabStop, 720);
    }

    void propertiesAreWrittenInTheSchemasOrder()
    {
        ParaProps p;
        p.jc = QStringLiteral("center");
        p.indLeft = 720;
        p.before = 120;
        p.numId = 2;
        p.ilvl = 1;
        p.keepNext = true;
        p.style = QStringLiteral("S");
        p.outlineLvl = 1;
        p.tabs = QVector<TabStop>{{1440, QStringLiteral("right"), QStringLiteral("dot")}};
        p.extra.push_back({paraChildRank("suppressLineNumbers"), "<w:suppressLineNumbers/>"});
        const QByteArray x = paraPropsXml(p);
        int last = -1;
        for (const char *name : {"<w:pStyle", "<w:keepNext", "<w:numPr", "<w:suppressLineNumbers", "<w:tabs", "<w:spacing", "<w:ind", "<w:jc", "<w:outlineLvl"}) {
            const int at = x.indexOf(name);
            QVERIFY2(at > last, name);
            last = at;
        }
        QVERIFY(x.indexOf("<w:ilvl") < x.indexOf("<w:numId"));
        RunProps r;
        r.size = 24;
        r.underline = Underline{QStringLiteral("single"), QString()};
        r.bold = true;
        r.fonts = Fonts{QStringLiteral("A"), QStringLiteral("A"), {}, {}, {}, {}, {}, {}};
        r.style = QStringLiteral("C");
        r.vertAlign = QStringLiteral("superscript");
        r.color = Color{QStringLiteral("00FF00"), {}, {}, {}};
        r.highlight = QStringLiteral("yellow");
        const QByteArray y = runPropsXml(r);
        last = -1;
        for (const char *name : {"<w:rStyle", "<w:rFonts", "<w:b/>", "<w:color", "<w:sz ", "<w:highlight", "<w:u ", "<w:vertAlign"}) {
            const int at = y.indexOf(name);
            QVERIFY2(at > last, name);
            last = at;
        }
        SectionProps s;
        s.type = QStringLiteral("continuous");
        s.titlePg = true;
        s.cols = 2;
        s.pageStart = 3;
        s.extra.push_back({sectionChildRank("headerReference"), "<w:headerReference w:type=\"first\" r:id=\"rId5\"/>"});
        s.extra.push_back({sectionChildRank("docGrid"), "<w:docGrid w:linePitch=\"360\"/>"});
        const QByteArray z = sectionPropsXml(s);
        last = -1;
        for (const char *name : {"<w:headerReference", "<w:type", "<w:pgSz", "<w:pgMar", "<w:pgNumType", "<w:cols", "<w:titlePg", "<w:docGrid"}) {
            const int at = z.indexOf(name);
            QVERIFY2(at > last, name);
            last = at;
        }
    }

    // Fed 70 bar stops in memory, the writer says 64 of them (and keeps the other stops).
    void aParagraphIsWrittenWithAtMost64BarStops()
    {
        ParaProps p;
        QVector<TabStop> tabs{{900, QStringLiteral("right"), QString()}};
        for (int i = 0; i < 70; ++i) tabs.push_back({100 + i * 10, QStringLiteral("bar"), QString()});
        p.tabs = tabs;
        const QByteArray x = paraPropsXml(p);
        QCOMPARE(int(x.count("w:val=\"bar\"")), 64);
        QCOMPARE(int(x.count("w:val=\"right\"")), 1);
    }

    void differencesFromTheStyleAreWhatIsWrittenDirectly()
    {
        RunProps base;
        base.size = 22;
        base.bold = true;
        RunProps full = base;
        full.italic = false;       // (the default: not a difference)
        full.size = 22;
        RunProps d = full.differences(base);
        QVERIFY(!d.bold && !d.italic && !d.size);
        full.bold = false;         // turned off against a bold style: written, as off
        full.color = Color{QStringLiteral("FF0000"), {}, {}, {}};
        d = full.differences(base);
        QCOMPARE(d.bold, std::optional<bool>(false));
        QCOMPARE(d.color->val, QStringLiteral("FF0000"));
        ParaProps pb;
        pb.after = 160;
        ParaProps pf = pb;
        pf.jc = QStringLiteral("left");   // the default
        QVERIFY(pf.differences(pb).jc.isEmpty());
        pf.jc = QStringLiteral("center");
        pf.after = 0;
        const ParaProps pd = pf.differences(pb);
        QCOMPARE(pd.jc, QStringLiteral("center"));
        QCOMPARE(pd.after, std::optional<int>(0));
        QVERIFY(!pd.before);
    }

    void tabsAddAndClearAgainstTheStyles()
    {
        ParaProps base;
        base.tabs = QVector<TabStop>{{720, QStringLiteral("left"), QString()}, {1440, QStringLiteral("left"), QString()}};
        ParaProps top;
        top.tabs = QVector<TabStop>{{720, QStringLiteral("clear"), QString()}, {2880, QStringLiteral("right"), QStringLiteral("dot")}};
        ParaProps merged = base;
        merged.overlay(top);
        QCOMPARE(merged.tabs->size(), 2);
        QCOMPARE(merged.tabs->at(0).pos, 1440);
        QCOMPARE(merged.tabs->at(1).pos, 2880);
        const ParaProps d = merged.differences(base);
        QCOMPARE(d.tabs->size(), 2);
        QCOMPARE(d.tabs->at(0).pos, 2880);
        QCOMPARE(d.tabs->at(1).val, QStringLiteral("clear"));
    }

    void hostileDocumentsAreHeldToLimits()
    {
        QString err;
        Document d;
        // A document nested past the depth limit is not refused: what is below the limit is made plain paragraphs, and a note says so (the limit
        // itself stays: the XML reader never goes that deep). One with a DOCTYPE and a body that is not XML are refused with a message.
        QByteArray deep;
        for (int i = 0; i < kMaxXmlDepth + 10; ++i) deep += "<w:p>";
        for (int i = 0; i < kMaxXmlDepth + 10; ++i) deep += "</w:p>";
        ReadNotes deepNotes;
        QVERIFY(readDocx(Made{deep, {}, {}, {}}.build(), &d, &err, &deepNotes));
        QVERIFY(deepNotes.leftOut && deepNotes.notes.size() == 1);
        QByteArray tables;
        for (int i = 0; i < 400; ++i) tables += "<w:tbl><w:tr><w:tc><w:p><w:r><w:t>level " + QByteArray::number(i) + "</w:t></w:r></w:p>";
        for (int i = 0; i < 400; ++i) tables += "</w:tc></w:tr></w:tbl><w:p/>";
        ReadNotes tableNotes;
        QVERIFY(readDocx(Made{tables, {}, {}, {}}.build(), &d, &err, &tableNotes));
        QVERIFY(tableNotes.leftOut);
        QVERIFY(documentXmlOf(writeDocx(d)).contains("level 399"));
        {
            PackageWriter w;
            w.addPart(QStringLiteral("/word/document.xml"), "<!DOCTYPE d [<!ENTITY a \"aaaa\">]><w:document " + QByteArray(kW) + "><w:body><w:p><w:r><w:t>&a;</w:t></w:r></w:p></w:body></w:document>",
                      QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
            w.addRelationship(QStringLiteral("/"), QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument"), QStringLiteral("/word/document.xml"));
            QVERIFY(!readDocx(w.finish(), &d, &err));
        }
        QVERIFY(!readDocx(QByteArray("not a zip"), &d, &err));
        // A file that is not a document in a package is refused too.
        {
            PackageWriter w;
            w.addPart(QStringLiteral("/word/document.xml"), xmlDoc("<a/>"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.document.main+xml"));
            w.addRelationship(QStringLiteral("/"), QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument"), QStringLiteral("/word/document.xml"));
            QVERIFY(!readDocx(w.finish(), &d, &err));
        }
        // Two hundred thousand paragraphs, each with runs, read in time in proportion to their number (ten times the paragraphs of twenty
        // thousand, about ten times as long: compared with each other, not with a clock), and written again.
        auto readSteps = [&](int count, Document *into) {
            QByteArray many;
            many.reserve(count * 80);
            for (int i = 0; i < count; ++i) many += "<w:p><w:r><w:rPr><w:b/></w:rPr><w:t>word</w:t></w:r></w:p>";
            const QByteArray zip = Made{many, {}, {}, {}}.build();
            const qint64 before = treeStepsForTest();
            const bool ok = readDocx(zip, into, &err);
            return ok ? treeStepsForTest() - before : qint64(-1);
        };
        Document small;
        const qint64 few = readSteps(20000, &small), lots = readSteps(200000, &d);
        QCOMPARE(d.body.size(), 200000);
        // (Ten times the paragraphs: ten times the steps, where the square is a hundred times.)
        QVERIFY2(few > 0 && lots < 12 * few, qPrintable(QStringLiteral("20,000 paragraphs %1 steps, 200,000 paragraphs %2 steps").arg(few).arg(lots)));
        QVERIFY(!writeDocx(d).isEmpty());
        // More elements than the limit allows are refused before the memory goes: 8,000,001 empty ones.
        QByteArray tooMany;
        tooMany.reserve(8000100 * 6);
        tooMany += "<w:p>";
        for (int i = 0; i < 8000001; ++i) tooMany += "<w:r/>";
        tooMany += "</w:p>";
        QVERIFY(!readDocx(Made{tooMany, {}, {}, {}}.build(), &d, &err));
        QVERIFY(err.contains(QLatin1String("elements")));
        tooMany.clear();
        // A body longer than the limit of paragraphs is read as far as the limit, with a note, not refused.
        QByteArray longBody;
        longBody.reserve((kMaxParagraphs + 10) * 12);
        for (int i = 0; i < kMaxParagraphs + 10; ++i) longBody += "<w:p/>";
        ReadNotes notes;
        QVERIFY(readDocx(Made{longBody, {}, {}, {}}.build(), &d, &err, &notes));
        QCOMPARE(d.body.size(), kMaxParagraphs);
        QCOMPARE(notes.notes.size(), 1);
        QVERIFY(notes.leftOut);   // (a document with its end left out is not to be written over the file it came from)
        // Sizes a file states are held to what a page can have, and a style that is its own ancestor is no loop.
        Made sizes;
        sizes.body = R"(<w:p><w:pPr><w:ind w:left="99999999999"/></w:pPr><w:r><w:rPr><w:sz w:val="9999999"/></w:rPr><w:t>x</w:t></w:r></w:p><w:sectPr><w:pgSz w:w="2000000000" w:h="1"/><w:cols w:num="999999"/></w:sectPr>)";
        QVERIFY(readDocx(sizes.build(), &d, &err));
        QVERIFY(d.body[0].para.props.indLeft.value() <= 1000000);
        QVERIFY(d.body[0].para.content[0].props.size.value() <= 4000);
        QVERIFY(d.lastSection.pageW <= 63360 && d.lastSection.pageH >= 720);
        QVERIFY(d.lastSection.cols <= 45);
        // Containers nested a hundred deep are not read into past a small depth, and are still kept.
        QByteArray nest = "<w:p>";
        for (int i = 0; i < 100; ++i) nest += "<w:smartTag w:uri=\"u\" w:element=\"e\">";
        nest += "<w:r><w:t>deep</w:t></w:r>";
        for (int i = 0; i < 100; ++i) nest += "</w:smartTag>";
        nest += "</w:p>";
        QVERIFY(readDocx(Made{nest, {}, {}, {}}.build(), &d, &err));
        const QByteArray written = documentXmlOf(writeDocx(d));
        QCOMPARE(count(written, "<w:smartTag"), 100);
        QVERIFY(written.contains("deep"));
    }

    void theMailMergeIsFoundByTheNamespaceNotByThePrefix()
    {
        // The main namespace under the prefix x, the relationships under q, and w and r stand for other namespaces entirely.
        const QByteArray file = "<?xml version=\"1.0\"?><x:settings xmlns:x=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:q=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
                                "xmlns:w=\"urn:other\" xmlns:r=\"urn:other2\"><x:zoom x:percent=\"100\"/><x:mailMerge><x:mainDocumentType x:val=\"formLetters\"/><x:linkToQuery/>"
                                "<w:mainDocumentType w:val=\"email\"/><x:dataSource q:id=\"rId4\" r:id=\"rId8\"/><x:mailSubject x:val=\"Hi\"/><x:odso><x:fieldMapData/></x:odso></x:mailMerge></x:settings>";
        MailMergeSettings m;
        QVERIFY(readMailMerge(file, &m));
        QCOMPARE(m.type, QStringLiteral("formLetters"));   // (not the other namespace's element of the same name)
        QCOMPARE(m.dataSourceId, QStringLiteral("rId4"));
        QCOMPARE(m.mailSubject, QStringLiteral("Hi"));
        QVERIFY(m.linkToQuery);
        QVERIFY(m.odso.startsWith("<x:odso>"));
        // The same with the main namespace as the default one.
        const QByteArray plain = "<settings xmlns=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:q=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\">"
                                 "<mailMerge><mainDocumentType val=\"mailingLabels\"/></mailMerge></settings>";
        MailMergeSettings d;
        QVERIFY(!readMailMerge(plain, &d));   // (its attributes have no namespace: not the schema's w:val)
        // A part where w is not the main namespace holds none under w.
        const QByteArray only = "<x:settings xmlns:x=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:w=\"urn:other\"><w:mailMerge><w:mainDocumentType w:val=\"formLetters\"/></w:mailMerge></x:settings>";
        QVERIFY(!readMailMerge(only, &d));
    }

    void theMailMergeOfTheSettingsIsReadAndWrittenInTheSchemasPlace()
    {
        const QByteArray ns = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"";
        const QByteArray file = "<?xml version=\"1.0\"?><w:settings " + ns + "><w:zoom w:percent=\"100\"/><w:mailMerge><w:mainDocumentType w:val=\"formLetters\"/><w:linkToQuery/>"
                                "<w:dataType w:val=\"textFile\"/><w:connectString w:val=\"\"/><w:query w:val=\"SELECT * FROM C:\\a &amp; b.csv\"/><w:dataSource r:id=\"rId1\"/><w:viewMergedData/>"
                                "<w:activeRecord w:val=\"3\"/><w:odso><w:fieldMapData><w:column w:val=\"0\"/></w:fieldMapData></w:odso></w:mailMerge><w:trackRevisions/><w:defaultTabStop w:val=\"720\"/></w:settings>";
        MailMergeSettings m;
        QVERIFY(readMailMerge(file, &m));
        QCOMPARE(m.type, QStringLiteral("formLetters"));
        QVERIFY(m.linkToQuery && m.viewMergedData);
        QCOMPARE(m.dataType, QStringLiteral("textFile"));
        QCOMPARE(m.query, QStringLiteral("SELECT * FROM C:\\a & b.csv"));
        QCOMPARE(m.dataSourceId, QStringLiteral("rId1"));
        QCOMPARE(m.activeRecord, 3);
        QVERIFY(m.odso.startsWith("<w:odso>") && m.odso.endsWith("</w:odso>"));
        // Changing one thing keeps the rest, in the same place.
        m.activeRecord = 5;
        m.mailSubject = "Hello <you>";
        const QByteArray changed = settingsWithMailMerge(file, m);
        MailMergeSettings back;
        QVERIFY(readMailMerge(changed, &back));
        QCOMPARE(back.activeRecord, 5);
        QCOMPARE(back.mailSubject, QStringLiteral("Hello <you>"));
        QCOMPARE(back.odso, m.odso);
        QVERIFY(changed.indexOf("<w:mailMerge>") < changed.indexOf("<w:trackRevisions/>"));
        QVERIFY(changed.indexOf("<w:zoom") < changed.indexOf("<w:mailMerge>"));
        // Added to settings that have none: before the elements the schema puts after it.
        const QByteArray plain = "<?xml version=\"1.0\"?><w:settings " + ns + "><w:zoom w:percent=\"100\"/><w:trackRevisions/><w:compat/></w:settings>";
        MailMergeSettings fresh;
        fresh.type = QStringLiteral("mailingLabels");
        fresh.dataSourceId = QStringLiteral("rId9");
        const QByteArray added = settingsWithMailMerge(plain, fresh);
        QVERIFY(added.indexOf("<w:zoom") < added.indexOf("<w:mailMerge>") && added.indexOf("<w:mailMerge>") < added.indexOf("<w:trackRevisions/>"));
        QVERIFY(readMailMerge(added, &back));
        QCOMPARE(back.type, QStringLiteral("mailingLabels"));
        // An empty part gets a whole one, and an empty type takes the element out.
        QVERIFY(readMailMerge(settingsWithMailMerge(QByteArray(), fresh), &back));
        MailMergeSettings none;
        QVERIFY(!readMailMerge(settingsWithMailMerge(added, none), &back));
        QVERIFY(settingsWithMailMerge(added, none).contains("<w:trackRevisions/>"));
    }

    // Sections past the limit: the text goes on in the last section, the breaks after the limit are ignored, and a note says so. A file of exactly the limit is whole and silent, and the
    // properties that end the body (a different page size here) are the last section's.
    void aBodyOfThousandsOfSectionsKeepsTheLimitAndJoinsTheRest()
    {
        const QByteArray one = "<w:p><w:pPr><w:sectPr><w:pgSz w:w=\"12240\" w:h=\"15840\"/></w:sectPr></w:pPr><w:r><w:t>s</w:t></w:r></w:p>";
        const QByteArray end = "<w:sectPr><w:pgSz w:w=\"15840\" w:h=\"12240\"/></w:sectPr>";
        int breaks[4] = {0, 0, 0, 0}, paragraphs[4] = {0, 0, 0, 0};
        const int counts[4] = {kMaxSections - 1, kMaxSections, kMaxSections + 1, 2 * kMaxSections};
        for (int k = 0; k < 4; ++k) {
            QByteArray body;
            for (int i = 0; i < counts[k]; ++i) body += one;
            body += "<w:p><w:r><w:t>last</w:t></w:r></w:p>" + end;
            Document d;
            QString err;
            ReadNotes notes;
            QVERIFY(readDocx(Made{body, {}, {}, {}}.build(), &d, &err, &notes));
            for (const Block &b : d.body)
                if (b.para.props.section) ++breaks[k];
            paragraphs[k] = int(d.body.size());
            QCOMPARE(d.lastSection.pageW, 15840);   // (the end of the body is never lost to the limit)
            QCOMPARE(notes.notes.size(), k < 2 ? 0 : 1);
            QCOMPARE(notes.leftOut, k >= 2);
        }
        QCOMPARE(breaks[0], kMaxSections - 1);
        QCOMPARE(breaks[1], kMaxSections);
        QCOMPARE(breaks[2], kMaxSections);
        QCOMPARE(breaks[3], kMaxSections);
        QCOMPARE(paragraphs[2], kMaxSections + 2);   // (none of the text is left out)
        QCOMPARE(paragraphs[3], 2 * kMaxSections + 1);
    }

    // A paragraph of more characters than the limit keeps the limit's worth (not at the limit: whole and silent), with a note; twice the text keeps the same; a cut never splits a pair of
    // surrogates, and one across several runs keeps the first of them whole and the rest as far as the limit, with the pieces that are not text still there.
    void aParagraphOfMillionsOfCharactersKeepsTheLimit()
    {
        auto read = [](const QByteArray &paragraph, Document *d, ReadNotes *notes) {
            QString err;
            return readDocx(Made{paragraph + "<w:p><w:r><w:t>after</w:t></w:r></w:p>", {}, {}, {}}.build(), d, &err, notes);
        };
        auto length = [](const Document &d) {
            qint64 n = 0;
            for (const Inline &in : d.body[0].para.content) n += in.text.size();
            return n;
        };
        for (const int extra : {0, 1, 1000000, 3000000}) {
            const QByteArray text = QByteArray(kMaxParagraphChars + extra, 'x');
            Document d;
            ReadNotes notes;
            QVERIFY(read("<w:p><w:r><w:t>" + text + "</w:t></w:r></w:p>", &d, &notes));
            QCOMPARE(d.body.size(), 2);
            QCOMPARE(length(d), qint64(kMaxParagraphChars));
            QCOMPARE(d.body[1].para.content[0].text, QStringLiteral("after"));
            QCOMPARE(notes.notes.size(), extra == 0 ? 0 : 1);
            QCOMPARE(notes.leftOut, extra != 0);
        }
        // One character fewer than the limit is whole.
        {
            Document d;
            ReadNotes notes;
            QVERIFY(read("<w:p><w:r><w:t>" + QByteArray(kMaxParagraphChars - 1, 'x') + "</w:t></w:r></w:p>", &d, &notes));
            QCOMPARE(length(d), qint64(kMaxParagraphChars - 1));
            QCOMPARE(notes.notes.size(), 0);
        }
        // A pair of surrogates that straddles the cut is left out whole.
        {
            Document d;
            ReadNotes notes;
            const QByteArray emoji = QStringLiteral("\U0001F600").toUtf8();
            QVERIFY(read("<w:p><w:r><w:t>" + QByteArray(kMaxParagraphChars - 1, 'x') + emoji + "yy</w:t></w:r></w:p>", &d, &notes));
            QCOMPARE(length(d), qint64(kMaxParagraphChars - 1));
            QVERIFY(!d.body[0].para.content[0].text.endsWith(QChar(0xD83D)));
            QCOMPARE(notes.notes.size(), 1);
        }
        // Several runs and a tab and a break: cut across them, the first runs whole, the one that crosses cut, the later ones empty, the objects kept.
        {
            Document d;
            ReadNotes notes;
            const QByteArray half(kMaxParagraphChars / 2 + 10, 'a');
            QVERIFY(read("<w:p><w:r><w:t>" + half + "</w:t></w:r><w:r><w:tab/><w:t>" + half + "</w:t></w:r><w:r><w:br/><w:t>late</w:t></w:r><w:r><w:drawing/></w:r></w:p>", &d, &notes));
            QCOMPARE(length(d), qint64(kMaxParagraphChars));
            QCOMPARE(notes.notes.size(), 1);
            QVERIFY(d.body[0].para.content.size() >= 3);
            QCOMPARE(d.body[0].para.content[0].text.size(), half.size());
        }
    }


    // A body of exactly the limit of paragraphs is whole and silent, the properties that end it kept; one more is left out, with the note.
    void aBodyOfExactlyTheLimitOfParagraphsIsWholeAndSilent()
    {
        const QByteArray end = "<w:sectPr><w:pgSz w:w=\"15840\" w:h=\"12240\"/></w:sectPr>";
        for (const int extra : {0, 1}) {
            QByteArray body;
            body.reserve((kMaxParagraphs + 1) * 6 + 100);
            for (int i = 0; i < kMaxParagraphs + extra; ++i) body += "<w:p/>";
            Document d;
            QString err;
            ReadNotes notes;
            QVERIFY(readDocx(Made{body + end, {}, {}, {}}.build(), &d, &err, &notes));
            QCOMPARE(d.body.size(), kMaxParagraphs);
            QCOMPARE(d.lastSection.pageW, 15840);
            QCOMPARE(notes.notes.size(), extra);
            QCOMPARE(notes.leftOut, extra == 1);
        }
    }

    // The outline of a tight wrap is read as shares of the frame; a file's points are bounded: the first kMostWrapPoints are kept, none is outside the reach, and fewer than three make none.
    void aWrapOutlineIsReadAsSharesAndHeldToTheLimits()
    {
        const QByteArray ok = "<wp:wrapTight wrapText=\"bothSides\"><wp:wrapPolygon edited=\"1\"><wp:start x=\"0\" y=\"0\"/><wp:lineTo x=\"21600\" y=\"10800\"/><wp:lineTo x=\"0\" y=\"21600\"/></wp:wrapPolygon></wp:wrapTight>";
        const QPolygonF read = readWrapPolygonXml(ok);
        QCOMPARE(read.size(), 3);
        QCOMPARE(read[1], QPointF(1.0, 0.5));
        QCOMPARE(readWrapPolygonXml("<wp:wrapSquare wrapText=\"bothSides\"/>").size(), 0);
        QCOMPARE(readWrapPolygonXml("<wp:wrapTight><wp:wrapPolygon><wp:start x=\"0\" y=\"0\"/><wp:lineTo x=\"5\" y=\"5\"/></wp:wrapPolygon></wp:wrapTight>").size(), 0);
        // A thousand points: exactly the most are kept, and a point far outside is held to the reach.
        QByteArray many = "<wp:wrapTight><wp:wrapPolygon><wp:start x=\"99999999\" y=\"-99999999\"/>";
        for (int i = 0; i < 1000; ++i) many += "<wp:lineTo x=\"" + QByteArray::number(i * 20) + "\" y=\"100\"/>";
        many += "</wp:wrapPolygon></wp:wrapTight>";
        const QPolygonF held = readWrapPolygonXml(many);
        QCOMPARE(held.size(), jp::kMostWrapPoints);
        QCOMPARE(held[0], QPointF(1.0 + jp::kWrapOutlineReach, -jp::kWrapOutlineReach));
        // What is written is read back, and a long outline is written no longer than the most.
        const QByteArray written = wrapPolygonXml(read);
        QCOMPARE(readWrapPolygonXml("<wp:wrapTight>" + written + "</wp:wrapTight>"), read);
        QPolygonF big;
        for (int i = 0; i < 500; ++i) big << QPointF(i / 500.0, (i % 7) / 7.0);
        QCOMPARE(wrapPolygonXml(big).count("<wp:lineTo"), jp::kMostWrapPoints);
    }

    // Points that are not numbers (nan, inf) are dropped where an outline is read, and what is left is an outline only if three remain.
    void aWrapOutlineWithPointsThatAreNotNumbersKeepsTheOthers()
    {
        auto outlineOf = [](const QByteArray &points) { return readWrapPolygonXml("<wp:wrapTight><wp:wrapPolygon><wp:start x=\"0\" y=\"0\"/>" + points + "</wp:wrapPolygon></wp:wrapTight>"); };
        const QPolygonF mixed = outlineOf("<wp:lineTo x=\"21600\" y=\"0\"/><wp:lineTo x=\"nan\" y=\"5\"/><wp:lineTo x=\"inf\" y=\"-inf\"/><wp:lineTo x=\"21600\" y=\"21600\"/>");
        QCOMPARE(mixed.size(), 3);
        for (const QPointF &p : mixed) QVERIFY(std::isfinite(p.x()) && std::isfinite(p.y()));
        QCOMPARE(mixed[2], QPointF(1, 1));
        QCOMPARE(outlineOf("<wp:lineTo x=\"nan\" y=\"nan\"/><wp:lineTo x=\"inf\" y=\"1\"/><wp:lineTo x=\"3\" y=\"-inf\"/>").size(), 0);
    }

    // The room round a wrap is held to what a page can use wherever it is read (a file's distances are numbers of any size): not past kMostWrapDistance points, not below nothing, and nan is none.
    void aFilesWrapDistancesAreHeldToTheLimits()
    {
        const QByteArray ns = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" "
                              "xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" "
                              "xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"";
        auto read = [&](const QByteArray &anchorAttributes, const QByteArray &wrapAttributes) {
            const QByteArray xml = "<w:drawing " + ns + "><wp:anchor " + anchorAttributes + "><wp:positionH relativeFrom='column'><wp:posOffset>0</wp:posOffset></wp:positionH><wp:positionV relativeFrom='paragraph'><wp:posOffset>0</wp:posOffset></wp:positionV>"
                                   "<wp:extent cx='2540000' cy='1270000'/><wp:wrapSquare wrapText='bothSides' " + wrapAttributes + "/><wp:docPr id='1' name='p'/><a:graphic><a:graphicData><pic:pic><pic:blipFill><a:blip r:embed='rId7'/></pic:blipFill></pic:pic></a:graphicData></a:graphic></wp:anchor></w:drawing>";
            return readShapes(xml);
        };
        for (const QByteArray &bad : {QByteArray("9e15"), QByteArray("-5000000"), QByteArray("nan"), QByteArray("inf"), QByteArray("-inf")}) {
            for (const bool onWrap : {false, true}) {
                const QByteArray all = "distT='" + bad + "' distB='" + bad + "' distL='" + bad + "' distR='" + bad + "'";
                const QVector<Shape> shapes = onWrap ? read("", all) : read(all, "");
                QCOMPARE(int(shapes.size()), 1);
                for (const double g : {shapes[0].gapLeft, shapes[0].gapRight, shapes[0].gapTop, shapes[0].gapBottom})
                    QVERIFY2(g >= 0 && g <= jp::kMostWrapDistance, qPrintable(bad + " " + QString::number(g)));
            }
        }
        // A distance in range is as it was written (and the biggest is kept as the most).
        const QVector<Shape> ok = read("distL='127000' distR='" + QByteArray::number(qint64(jp::kMostWrapDistance * 12700)) + "'", "");
        QCOMPARE(ok[0].gapLeft, 10.0);
        QCOMPARE(ok[0].gapRight, jp::kMostWrapDistance);
    }

    // The room round an outline at distance 0 is the outline's whole inside, even one that crosses itself (a star's middle or a bow tie's waist is not a hole the text flows into): the
    // span of a band through the middle runs from the outline's left to its right.
    void theRoomRoundAnOutlineThatCrossesItselfIsSolid()
    {
        QPolygonF star;
        for (int i = 0; i < 5; ++i) {
            const double a = -M_PI / 2 + i * 4 * M_PI / 5;
            star << QPointF(100 + 80 * std::cos(a), 100 + 80 * std::sin(a));
        }
        const QPolygonF bow({QPointF(0, 0), QPointF(100, 100), QPointF(100, 0), QPointF(0, 100)});
        for (const double distance : {0.0, -3.0, 4.0}) {
            jp::WrapBudget budget = jp::WrapBudget::forCall();
            const auto room = jp::WrapRoom::around(QList<QPolygonF>{star}, distance, budget);
            QVERIFY(room);
            double l = 0, r = 0;
            QVERIFY2(room->spans(99, 101, &l, &r), qPrintable(QString::number(distance)));
            QVERIFY2(l < 100 - 40 && r > 100 + 40, qPrintable(QString::number(l) + " " + QString::number(r)));   // (the middle of the star is inside, between its points)
            QVERIFY(room->covers(QRectF(90, 90, 20, 20)));
            const auto tie = jp::WrapRoom::around(QList<QPolygonF>{bow}, distance, budget);
            QVERIFY(tie->spans(49, 51, &l, &r));
            QVERIFY2(l <= 0 - 0 + 1e-9 && r >= 100 - 1e-9, qPrintable(QString::number(distance)));   // (both halves of the bow tie, and the waist between)
            QVERIFY(tie->covers(QRectF(2, 40, 5, 20)));   // (inside one half)
        }
        // A distance that is huge is held to the most; one that is not a number is 0.
        jp::WrapBudget budget = jp::WrapBudget::forCall();
        const QRectF big = jp::WrapRoom::around(QList<QPolygonF>{star}, 1e300, budget)->bounds();
        QVERIFY2(big.width() < star.boundingRect().width() + 8 * jp::kMostWrapDistance && big.width() > star.boundingRect().width() + 1000, qPrintable(QString::number(big.width())));
        const QRectF none = jp::WrapRoom::around(QList<QPolygonF>{star}, std::nan(""), budget)->bounds();
        QCOMPARE(none.size().toSize(), star.boundingRect().size().toSize());
    }

    // The span a room blocks, as the text engine asks for it, is the extent of the outline within the line's band and a band of `distance` round it: here a diamond, whose
    // band at its middle is as wide as the diamond and the distance, and whose band near its point is as wide as the point is there, with the distance's bevel.
    void aRoomsSpanFollowsTheOutlineBandByBand()
    {
        const QPolygonF diamond({QPointF(100, 0), QPointF(200, 100), QPointF(100, 200), QPointF(0, 100)});
        jp::WrapBudget budget = jp::WrapBudget::forCall();
        const auto bare = jp::WrapRoom::around(QList<QPolygonF>{diamond}, 0, budget);
        double l = 0, r = 0;
        QVERIFY(bare->spans(99, 101, &l, &r));
        QVERIFY(std::abs(l - 0) < 1.1 && std::abs(r - 200) < 1.1);
        QVERIFY(bare->spans(10, 20, &l, &r));   // (the band's lower edge is the widest: 100 -+ 20)
        QVERIFY2(std::abs(l - 80) < 1e-6 && std::abs(r - 120) < 1e-6, qPrintable(QString::number(l) + " " + QString::number(r)));
        QVERIFY(!bare->spans(-30, -1, &l, &r));   // (above it: nothing)
        QVERIFY(!bare->spans(-30, 0, &l, &r));    // (touching it only: nothing)
        const auto wide = jp::WrapRoom::around(QList<QPolygonF>{diamond}, 10, budget);
        QVERIFY(wide->spans(99, 101, &l, &r));
        QVERIFY2(l <= -7 && l > -8 && r >= 207 && r < 208,   // (the stroke's bevel at the corner: 10 along the diagonal's normal, 7.07 across)
                  qPrintable(QString::number(l) + " " + QString::number(r)));
        QVERIFY(wide->spans(-8, -7, &l, &r));   // (the bevel above the point reaches 7.07)
        QVERIFY2(l < 100 && r > 100 && r - l < 25, qPrintable(QString::number(l) + " " + QString::number(r)));
    }

    // Hostile outlines are rooms made from counted work: whatever the shape (a zig-zag that crosses itself a hundred thousand times, a star of spikes, curves, a thousand tiny
    // pieces) and whatever the distance, the room is made once from what the budget allows, the work charged is no more than that, no more than kMostWrapOutlineSegments of
    // the outline's points are kept (a longer outline is its bands), and a line through it is blocked where the outline is (compared with a plain scan of the outline's own segments).
    // Take the cap away and the room has all the outline's points; take the budget away and the charge exceeds it; the old code sent each of these to the path clipper for seconds to minutes.
    static QPainterPath randomZigZag(int n, double w, double h, quint32 seed)
    {
        QRandomGenerator g(seed);
        QPainterPath p;
        p.moveTo(g.generateDouble() * w, g.generateDouble() * h);
        for (int i = 1; i < n; ++i) p.lineTo(g.generateDouble() * w, g.generateDouble() * h);
        p.closeSubpath();
        return p;
    }
    static QPainterPath spikedStar(int n, double w)
    {
        QPainterPath p;
        const double R = w / 2;
        for (int i = 0; i < n; ++i) {
            const double a = 2 * M_PI * i / n * (n / 2 - 1 + (n % 2)), r = (i % 2) ? R : R * 0.02;
            const QPointF q(R + r * std::cos(a), R + r * std::sin(a));
            if (i) p.lineTo(q); else p.moveTo(q);
        }
        p.closeSubpath();
        return p;
    }
    static QPainterPath randomCurves(int n, double w)
    {
        QRandomGenerator g(9);
        QPainterPath p;
        p.moveTo(0, 0);
        for (int i = 0; i < n / 3; ++i) p.cubicTo(g.generateDouble() * w, g.generateDouble() * w, g.generateDouble() * w, g.generateDouble() * w, g.generateDouble() * w, g.generateDouble() * w);
        p.closeSubpath();
        return p;
    }
    static QPainterPath manyTinyPieces(int pieces, double w)
    {
        QRandomGenerator g(5);
        QPainterPath p;
        for (int i = 0; i < pieces; ++i) {
            const double x = g.generateDouble() * w, y = g.generateDouble() * w;
            p.moveTo(x, y); p.lineTo(x + 1, y); p.lineTo(x + .5, y + 1); p.closeSubpath();
        }
        return p;
    }
    void hostileOutlinesAreRoomsMadeFromCountedWork_data()
    {
        QTest::addColumn<QPainterPath>("outline");
        QTest::addColumn<double>("distance");
        for (const double d : {0.0, 3.0, 36.0, 400.0}) {
            const QByteArray at = " at " + QByteArray::number(d);
            QTest::newRow(("random zig-zag of 255" + at).constData()) << randomZigZag(255, 300, 300, 1) << d;
            QTest::newRow(("tiny random zig-zag of 255" + at).constData()) << randomZigZag(255, 10, 10, 2) << d;
            QTest::newRow(("spiky star of 255" + at).constData()) << spikedStar(255, 300) << d;
            QTest::newRow(("curves of 255" + at).constData()) << randomCurves(255, 300) << d;
            QTest::newRow(("80 tiny pieces" + at).constData()) << manyTinyPieces(80, 300) << d;
            QTest::newRow(("random zig-zag of 300" + at).constData()) << randomZigZag(300, 300, 300, 4) << d;
            QTest::newRow(("random zig-zag of 5000" + at).constData()) << randomZigZag(5000, 300, 300, 3) << d;
            QTest::newRow(("5000 tiny pieces" + at).constData()) << manyTinyPieces(5000, 300) << d;
            QTest::newRow(("random zig-zag of 50000" + at).constData()) << randomZigZag(50000, 300, 300, 6) << d;
        }
    }
    void hostileOutlinesAreRoomsMadeFromCountedWork()
    {
        QFETCH(QPainterPath, outline);
        QFETCH(double, distance);
        jp::WrapBudget budget = jp::WrapBudget::forCall();
        const qint64 workBefore = jp::WrapRoom::workForTest(), madeBefore = jp::WrapRoom::madeForTest();
        const auto room = jp::WrapRoom::around(outline, distance, budget);
        QVERIFY(room);
        QCOMPARE(jp::WrapRoom::madeForTest() - madeBefore, qint64(1));
        // (Counted: the work charged is what the budget lost, which is no more than it had; the room's segments are bounded by the cap.)
        const qint64 charged = jp::kMostWrapWorkPerCall - budget.work;
        QVERIFY2(charged >= 0 && charged <= jp::kMostWrapWorkPerCall, qPrintable(QString::number(charged)));
        QVERIFY2(jp::WrapRoom::workForTest() - workBefore <= jp::kMostWrapWorkPerCall, qPrintable(QString::number(jp::WrapRoom::workForTest() - workBefore)));
        QVERIFY2(room->segments() <= 8 * jp::kMostWrapOutlineSegments, qPrintable(QString::number(room->segments())));
        QVERIFY(!room->isEmpty());
        // The outline's own segments, flattened as the room's builder does: the reference for a plain scan.
        const QList<QPolygonF> rings = outline.toSubpathPolygons();
        const double grow = jp::boundedWrapDistance(distance);
        const QRectF all = outline.controlPointRect();
        QVERIFY(room->bounds().adjusted(-1e-6, -1e-6, 1e-6, 1e-6).contains(outline.boundingRect().adjusted(-grow, -grow, grow, grow).intersected(room->bounds())) && room->bounds().adjusted(-1e-6, -1e-6, 1e-6, 1e-6).contains(outline.boundingRect()));
        qint64 ringPoints = 0;
        for (const QPolygonF &ring : rings) ringPoints += ring.size();
        const bool banded = ringPoints > jp::kMostWrapOutlineSegments;   // (read in bands: the room's reach is a band's, not the segment's)
        auto extentOf = [&](double y0, double y1, double *l, double *r) {
            *l = 1e300; *r = -1e300;
            for (const QPolygonF &ring : rings)
                for (int i = 0; i < ring.size(); ++i) {
                    const QPointF a = ring[i], b = ring[(i + 1) % ring.size()];
                    if (std::max(a.y(), b.y()) < y0 || std::min(a.y(), b.y()) > y1) continue;
                    for (const double t : {0.0, 1.0}) {
                        QPointF p = a + (b - a) * t;
                        if (p.y() >= y0 && p.y() <= y1) { *l = std::min(*l, p.x()); *r = std::max(*r, p.x()); }
                    }
                    if (a.y() != b.y())
                        for (const double y : {y0, y1})
                            if (y >= std::min(a.y(), b.y()) && y <= std::max(a.y(), b.y())) { const double x = a.x() + (y - a.y()) * (b.x() - a.x()) / (b.y() - a.y()); *l = std::min(*l, x); *r = std::max(*r, x); }
                }
        };
        // Probe lines across the outline: the room's span covers the outline's own extent in the band; and (for an outline kept as it is, not read in bands) reaches
        // no farther than the outline's extent in the band widened by the distance in y, and by the distance in x.
        for (const double y : {all.top() + all.height() * 0.25, all.top() + all.height() * 0.5, all.top() + all.height() * 0.8}) {
            double el, er, rl = 0, rr = 0;
            extentOf(y, y + 1, &el, &er);
            const bool blocked = room->spans(y, y + 1, &rl, &rr);
            if (el > er) continue;   // (nothing of the outline in this band)
            QVERIFY2(blocked, qPrintable(QString::number(y)));
            QVERIFY2(rl <= el + 1e-6 && rr >= er - 1e-6, qPrintable(QString("%1: room %2..%3 outline %4..%5").arg(y).arg(rl).arg(rr).arg(el).arg(er)));
            double gl, gr;
            extentOf(y - grow - 1 - (banded ? all.height() / jp::kWrapProfileBands : 0), y + 1 + grow + (banded ? all.height() / jp::kWrapProfileBands : 0), &gl, &gr);
            const double slack = banded ? all.height() / jp::kWrapProfileBands * 2.5 : room->segments() > jp::kWrapRoomRowPieces ? all.height() / 32 * 2.5 : 1e-6;   // (a busy room answers from rows)
            QVERIFY2(rl >= gl - grow * 1.5 - slack - 1e-6 && rr <= gr + grow * 1.5 + slack + 1e-6, qPrintable(QString("%1: room %2..%3 reach %4..%5").arg(y).arg(rl).arg(rr).arg(gl).arg(gr)));
        }
        // A band through the whole of it is answered by one pass over the pieces: counted.
        double l, r;
        const qint64 before = room->queryWork();
        room->spans(all.top() + 1, all.top() + 2, &l, &r);
        QVERIFY2(room->queryWork() - before <= room->segments(), qPrintable(QString::number(room->queryWork() - before)));
    }

    // A room's answers are bounded too: a room of more than kWrapRoomRowPieces pieces answers from rows it is read into once (charged when it is made), an answer that holds the exact one
    // and is no wider than the room; a question counts one, however many pieces the room has. Fails when the rows are off: a question then costs every piece.
    void aBusyRoomAnswersFromRows()
    {
        const QPolygonF zig = randomZigZag(255, 300, 300, 1).toFillPolygon();
        jp::WrapBudget budget = jp::WrapBudget::forCall();
        const auto room = jp::WrapRoom::around(QList<QPolygonF>{zig}, 3, budget);
        QVERIFY(room->segments() > 64);
        QVERIFY(budget.work < jp::kMostWrapWorkPerCall - zig.size() * 5);   // (the rows were charged, beside the points and pieces)
        double l = 0, r = 0;
        const qint64 before = room->queryWork();
        int asked = 0;
        for (double y = 1; y < 299; y += 0.3, ++asked) {
            double exactL = 1e300, exactR = -1e300;
            for (int i = 0; i < zig.size(); ++i) {
                const QPointF a = zig[i], b = zig[(i + 1) % zig.size()];
                if (std::max(a.y(), b.y()) < y || std::min(a.y(), b.y()) > y + 2) continue;
                for (const double yy : {std::max(y, std::min(a.y(), b.y())), std::min(y + 2, std::max(a.y(), b.y()))}) {
                    const double x = a.y() == b.y() ? a.x() : a.x() + (yy - a.y()) * (b.x() - a.x()) / (b.y() - a.y());
                    exactL = std::min(exactL, x);
                    exactR = std::max(exactR, x);
                }
            }
            if (!room->spans(y, y + 2, &l, &r)) { QVERIFY(exactL > exactR); continue; }
            QVERIFY2(exactL > exactR || (l <= exactL + 1e-6 && r >= exactR - 1e-6), qPrintable(QString::number(y)));
            QVERIFY(l >= room->bounds().left() - 1e-9 && r <= room->bounds().right() + 1e-9);
        }
        QVERIFY(asked > 900);
        QCOMPARE(room->queryWork() - before, qint64(asked));
        // A budget with less left than the rows cost makes no room.
        jp::WrapBudget little{room->segments() + zig.size() + 100, 5};
        QVERIFY(!jp::WrapRoom::around(QList<QPolygonF>{zig}, 3, little));
    }

    // The work of a page is counted: a budget with less left than an outline needs gives no room (the caller sets the object round its rectangle), and charges nothing for it.
    void aBudgetWithTooLittleLeftMakesNoRoom()
    {
        const QPainterPath zig = randomZigZag(255, 300, 300, 1);
        jp::WrapBudget none{10, 5};
        const qint64 made0 = jp::WrapRoom::madeForTest();
        QVERIFY(!jp::WrapRoom::around(zig, 3, none));
        QCOMPARE(none.work, qint64(10));
        QCOMPARE(none.shapes, 5);
        jp::WrapBudget noShapes{jp::kMostWrapWorkPerCall, 0};
        QVERIFY(!jp::WrapRoom::around(zig, 3, noShapes));
        QCOMPARE(jp::WrapRoom::madeForTest() - made0, qint64(0));
        // Rooms until the shapes run out: each is charged one shape and its work.
        jp::WrapBudget some{jp::kMostWrapWorkPerCall, 3};
        int made = 0;
        while (jp::WrapRoom::around(zig, 3, some)) ++made;
        QCOMPARE(made, 3);
    }

    // A path of curves is charged what flattening its curves costs (a curve is many segments, more the larger it is), before it is flattened: a page's budget holds one such path, not
    // the twenty that its element count alone would let in. Fails when the charge is only the elements: yes (twenty paths were flattened for a page, 1.5 s a pass for 600 pictures).
    void aPathOfCurvesIsChargedForItsCurves()
    {
        QPainterPath curves;
        curves.moveTo(0, 0);
        unsigned seed = 7;
        auto next = [&] { seed = seed * 1103515245u + 12345u; return double((seed >> 8) % 100000); };
        for (int i = 0; i < 6666; ++i) curves.cubicTo(next(), next(), next(), next(), next(), next());
        QCOMPARE(curves.elementCount(), 19999);
        jp::WrapBudget budget = jp::WrapBudget::forPage();
        int flattened = 0;
        qint64 first = 0;
        for (int i = 0; i < 100; ++i) {
            const qint64 before = budget.work;
            jp::WrapRoom::around(curves, 3, budget);
            if (budget.work == before) break;
            if (!flattened) first = before - budget.work;
            ++flattened;
        }
        QVERIFY2(first >= 50 * 6666, qPrintable(QString::number(first)));
        QVERIFY2(flattened >= 1 && flattened <= 2, qPrintable(QString::number(flattened)));
    }

    // A room of more than 64 pieces and almost no height has rows of a tiny step: a band far below its top is a row number past what an int holds, which must clamp (as a number) to the
    // last row. Fails when the row is cast to int first: no (the cast is undefined, but x86 and ARM happen to land on the right row; this pins the answer, and a sanitizer build catches the cast).
    void aTinyBusyRoomAnswersABandFarBelowIt()
    {
        QPolygonF zig;
        for (int i = 0; i < 100; ++i) zig << QPointF(i % 2 ? 100 : 0, i * 1e-10);
        jp::WrapBudget budget = jp::WrapBudget::forCall();
        const auto room = jp::WrapRoom::around(QList<QPolygonF>{zig}, 0, budget);
        QVERIFY(room);
        QVERIFY(room->segments() > 64);
        double l = 0, r = 0;
        QVERIFY(room->spans(5e-9, 1e7, &l, &r));
        QVERIFY(l <= 0 + 1e-6 && r >= 100 - 1e-6);
        QVERIFY(room->spans(-1e7, 5e-9, &l, &r));
    }

    // Moving, adding, and taking away a point of an outline: a point is added only on an edge, never past the most, and an outline keeps three.
    void aWrapOutlineIsEditedAPointAtATime()
    {
        QPolygonF square;
        square << QPointF(0, 0) << QPointF(1, 0) << QPointF(1, 1) << QPointF(0, 1);
        int at = 0;
        const QPolygonF more = jp::wrapOutlineWithPoint(square, QPointF(0.5, 0.01), 3.0, QSizeF(100, 100), &at);
        QCOMPARE(more.size(), 5);
        QCOMPARE(at, 1);
        QCOMPARE(more[1], QPointF(0.5, 0));
        QCOMPARE(jp::wrapOutlineWithPoint(square, QPointF(0.5, 0.5), 3.0, QSizeF(100, 100), &at).size(), 4);   // (the middle is no edge)
        QCOMPARE(at, -1);
        QCOMPARE(jp::wrapOutlineMoved(square, 2, QPointF(5, -5))[2], QPointF(1.0 + jp::kWrapOutlineReach, -jp::kWrapOutlineReach));
        QCOMPARE(jp::wrapOutlineMoved(square, 9, QPointF(0, 0)), square);
        QCOMPARE(jp::wrapOutlineWithout(square, 1).size(), 3);
        QCOMPARE(jp::wrapOutlineWithout(jp::wrapOutlineWithout(square, 1), 0).size(), 3);
        QPolygonF full;
        for (int i = 0; i < jp::kMostWrapPoints; ++i) full << QPointF(i / double(jp::kMostWrapPoints), 0.0) << QPointF(0, 0);
        full = jp::boundedWrapOutline(QVector<QPointF>(full.begin(), full.end()));
        QCOMPARE(full.size(), jp::kMostWrapPoints);
        QCOMPARE(jp::wrapOutlineWithPoint(full, QPointF(0.01, 0), 100.0, QSizeF(100, 100), &at).size(), jp::kMostWrapPoints);
        QCOMPARE(at, -1);
    }

    // Aspect Ratio, Fill, and Fit: what is cut, and the frame that goes with it.
    void theCropPlansCutFromTheMiddleAndKeepTheScale()
    {
        // A 200 x 100 frame showing all of a picture, cut to a square: the sides lose a quarter each, and the frame is 100 wide.
        jp::CropPlan a = jp::planCropAspect(QSizeF(200, 100), jp::CropShares(), 1, 1);
        QVERIFY(a.valid);
        QCOMPARE(a.frame, QSizeF(100, 100));
        QCOMPARE(a.shares.left, 0.25);
        QCOMPARE(a.shares.right, 0.25);
        QCOMPARE(a.shares.top, 0.0);
        // Cut again to 1:2, from what shows now: the top and bottom, in proportion to what shows.
        a = jp::planCropAspect(a.frame, a.shares, 1, 2);
        QCOMPARE(a.frame, QSizeF(100, 200) * 0.5);
        QCOMPARE(a.shares.left, 0.375);
        QCOMPARE(1.0 - a.shares.left - a.shares.right, 0.25);
        // Nothing usable: no plan.
        QVERIFY(!jp::planCropAspect(QSizeF(0, 5), jp::CropShares(), 1, 1).valid);
        QVERIFY(!jp::planCropAspect(QSizeF(5, 5), jp::CropShares(), 0, 1).valid);
        QVERIFY(!jp::planCropAspect(QSizeF(5, 5), jp::CropShares{0.6, 0, 0.6, 0}, 1, 1).valid);
        // Fill: the frame stays, and the picture (2 : 1) covers a square frame, cut a quarter off each side.
        const jp::CropPlan f = jp::planCropFill(QSizeF(100, 100), QSizeF(200, 100));
        QVERIFY(f.valid);
        QCOMPARE(f.frame, QSizeF(100, 100));
        QCOMPARE(f.shares.left, 0.25);
        QCOMPARE(f.shares.top, 0.0);
        // Fit: room above and below (half the picture's height each), the frame stays; with no room, the frame takes the picture's shape.
        const jp::CropPlan room = jp::planCropFit(QSizeF(100, 100), QSizeF(200, 100), true);
        QCOMPARE(room.frame, QSizeF(100, 100));
        QCOMPARE(room.shares.top, -0.5);
        QCOMPARE(room.shares.bottom, -0.5);
        QCOMPARE(jp::planCropFit(QSizeF(100, 100), QSizeF(200, 100), false).frame, QSizeF(100, 50));
        QCOMPARE(jp::planCropFit(QSizeF(100, 100), QSizeF(200, 100), false).shares.top, 0.0);
        // (A picture far wider than the frame is tall would be more room than the picture is high: the frame is made smaller.)
        const jp::CropPlan wide = jp::planCropFit(QSizeF(100, 100), QSizeF(800, 100), true);
        QCOMPARE(wide.frame, QSizeF(100, 12.5));
        QCOMPARE(wide.shares.top, 0.0);
    }

    // Crop by dragging: the frame's sides follow the pointer, the picture stays, and the shares come back from the frame and the picture.
    void aCropDragMovesTheFrameSidesAndTheSharesFollow()
    {
        const jp::CropView whole = jp::cropViewOf(QSizeF(200, 100), jp::CropShares());
        QCOMPARE(whole.image, QRectF(0, 0, 200, 100));
        // The right handle (3) pulled in to 150, the top handle (1) down to 20: the picture does not move.
        jp::CropView v = jp::cropByHandle(whole, 3, QPointF(150, 40));
        QCOMPARE(v.frame, QRectF(0, 0, 150, 100));
        QCOMPARE(v.image, whole.image);
        v = jp::cropByHandle(v, 1, QPointF(70, 20));
        QCOMPARE(v.frame, QRectF(0, 20, 150, 80));
        jp::CropPlan plan = jp::cropPlanOf(v);
        QVERIFY(plan.valid);
        QCOMPARE(plan.frame, QSizeF(150, 80));
        QCOMPARE(plan.shares.left, 0.0);
        QCOMPARE(plan.shares.right, 0.25);
        QCOMPARE(plan.shares.top, 0.2);
        QCOMPARE(plan.shares.bottom, 0.0);
        // A corner (4, bottom right) moves two sides; one pulled past the opposite side stops 2 short of it.
        v = jp::cropByHandle(whole, 4, QPointF(-50, 30));
        QCOMPARE(v.frame, QRectF(0, 0, jp::kLeastCropFrame, 30));
        // Out past the picture leaves room: a negative share, but not past one picture's width.
        v = jp::cropByHandle(whole, 3, QPointF(260, 0));
        plan = jp::cropPlanOf(v);
        QVERIFY(plan.valid);
        QCOMPARE(plan.shares.right, -0.3);
        QVERIFY(!jp::cropPlanOf(jp::cropByHandle(whole, 3, QPointF(500, 0))).valid);
        // The picture dragged inside the frame: the frame stays, the shares slide.
        v = jp::cropMoveImage(jp::cropViewOf(QSizeF(100, 100), jp::CropShares{0.25, 0, 0.25, 0}), QPointF(-20, 0));
        plan = jp::cropPlanOf(v);
        QCOMPARE(plan.frame, QSizeF(100, 100));
        QCOMPARE(plan.shares.left, 0.35);
        QCOMPARE(plan.shares.right, 0.15);
        // A view made from shares gives them back; nothing usable gives no plan.
        const jp::CropShares in{0.1, 0.2, -0.1, 0.05};
        const jp::CropPlan back = jp::cropPlanOf(jp::cropViewOf(QSizeF(90, 70), in));
        QVERIFY(back.valid);
        QVERIFY(qAbs(back.shares.left - in.left) < 1e-12 && qAbs(back.shares.top - in.top) < 1e-12);
        QVERIFY(qAbs(back.shares.right - in.right) < 1e-12 && qAbs(back.shares.bottom - in.bottom) < 1e-12);
        QVERIFY(!jp::cropPlanOf(jp::CropView{QRectF(), QRectF(0, 0, 10, 10)}).valid);
        QCOMPARE(jp::cropHandlePoint(QRectF(10, 20, 100, 60), 4), QPointF(110, 80));
        QCOMPARE(jp::cropHandlePoint(QRectF(10, 20, 100, 60), 7), QPointF(10, 50));
        QCOMPARE(jp::cropByHandle(whole, 9, QPointF(1, 1)).frame, whole.frame);
    }

    // ---- spreadsheet cells on the clipboard
    void clipboardCellsComeFromAnHtmlTableOrTabSeparatedLines()
    {
        const auto html = clipTable(QStringLiteral("<html><body><table><tr><td>a</td><td>b</td></tr><tr><td>c</td><td>d</td></tr></table></body></html>"), QString());
        QVERIFY(html);
        QCOMPARE(html->rows.size(), 2);
        QCOMPARE(html->rows[1], (QStringList{QStringLiteral("c"), QStringLiteral("d")}));
        const auto tsv = clipTable(QString(), QStringLiteral("1\t2\t3\r\n4\t5\t6\r\n"));
        QVERIFY(tsv);
        QCOMPARE(tsv->rows.size(), 2);
        QCOMPARE(tsv->rows[0].size(), 3);
        // One cell, plain words, a line of tabs alone, or words around a table are no spreadsheet.
        QVERIFY(!clipTable(QStringLiteral("<table><tr><td>one</td></tr></table>"), QString()));
        QVERIFY(!clipTable(QString(), QStringLiteral("just words\nand more")));
        QVERIFY(!clipTable(QString(), QStringLiteral("a\tb")));
        QVERIFY(!clipTable(QString(), QStringLiteral("a\tb\nwords without a tab")));
        QVERIFY(!clipTable(QStringLiteral("<p>Before</p><table><tr><td>a</td><td>b</td></tr></table>"), QString()));
    }

    // A look at the clipboard that costs no parse: the commands that need cells are on or off by it.
    void aCheapLookTellsWhetherTheClipboardMayHoldCells()
    {
        QVERIFY(mayBeClipTable(QStringLiteral("<html><BODY><TABLE><tr><td>a</td></tr></TABLE>"), QString()));
        QVERIFY(mayBeClipTable(QString(), QStringLiteral("a\tb\nc\td")));
        QVERIFY(!mayBeClipTable(QStringLiteral("<p>words</p>"), QStringLiteral("words\nmore words")));
        QVERIFY(!mayBeClipTable(QString(), QStringLiteral("a\tb")));
        const int before = clipTableParses();
        mayBeClipTable(QStringLiteral("<table><tr><td>a</td></tr></table>"), QStringLiteral("a\tb\n"));
        QCOMPARE(clipTableParses(), before);
        clipTable(QString(), QStringLiteral("a\tb\nc\td"));
        QCOMPARE(clipTableParses(), before + 1);
    }

    void aClipboardTableIsBoundedInRowsColumnsAndCellText()
    {
        QString big;
        for (int r = 0; r < kMostClipRows + 40; ++r) {
            for (int c = 0; c < kMostClipColumns + 20; ++c) big += (c ? QStringLiteral("\t") : QString()) + QStringLiteral("x");
            big += QLatin1Char('\n');
        }
        auto t = clipTable(QString(), big);
        QVERIFY(t);
        QCOMPARE(t->rows.size(), kMostClipRows);
        QCOMPARE(t->rows[0].size(), kMostClipColumns);
        QVERIFY(t->truncated);
        // The same through HTML, and a cell's words are cut.
        QString h = QStringLiteral("<table>");
        for (int r = 0; r < kMostClipRows + 5; ++r) h += QStringLiteral("<tr><td>") + QString(kMostClipCellChars + 100, QLatin1Char('w')) + QStringLiteral("</td><td>y</td></tr>");
        h += QStringLiteral("</table>");
        t = clipTable(h, QString());
        QVERIFY(t);
        QCOMPARE(t->rows.size(), kMostClipRows);
        QCOMPARE(t->rows[0][0].size(), kMostClipCellChars);
    }

    // ---- a clipboard table that keeps the look its page gave it
    void aClipboardTableKeepsTheFontsFillsBordersAndAlignmentOfItsCells()
    {
        ClipPage page;
        QVERIFY(readClipPage(crunchCopy(), &page));
        const QVector<LookCell> cells = lookCellsOf(page.doc);
        QCOMPARE(cells.size(), 4);
        QCOMPARE(cells[0].text, QStringLiteral("Household Budget 2026"));
        QVERIFY(cells[0].bold);
        QCOMPARE(cells[0].fill, QStringLiteral("13773A"));
        QCOMPARE(cells[0].color, QStringLiteral("FFFFFF"));
        QCOMPARE(cells[0].size, 28);
        QCOMPARE(cells[0].jc, QStringLiteral("center"));
        QCOMPARE(cells[0].vAlign, QStringLiteral("center"));
        QCOMPARE(cells[2].fill, QStringLiteral("E2F0E6"));
        QVERIFY(cells[2].bottom.stated());
        QCOMPARE(cells[2].bottom.val, QStringLiteral("single"));
        QCOMPARE(cells[2].bottom.size, 12);   // (two pixels: a point and a half, in eighths)
        QCOMPARE(cells[2].bottom.color, QStringLiteral("13773A"));
        QVERIFY(!cells[2].top.stated());
        QVERIFY(cells[3].italic && cells[3].underline);
        QCOMPARE(cells[3].text, QStringLiteral("$100.00"));
        QCOMPARE(cells[3].jc, QStringLiteral("right"));
        QCOMPARE(cells[3].font, QStringLiteral("Georgia"));
        QVERIFY(cells[3].left.stated());
        QVERIFY(cells[1].fill.isEmpty() && cells[1].text.isEmpty() && !cells[1].bold);
        QVERIFY(!page.truncated && !page.leftOutPictures);
    }

    void aClipboardTableOfTheOtherSuiteKeepsItsFontsFillsJoinedCellsAndColumnWidths()
    {
        // (what a spreadsheet of another suite puts on the clipboard: col groups, font tags, bgcolor, align, valign, a border in a style, a joined cell)
        const QString html = QStringLiteral("<html><body><table cellspacing=\"0\" border=\"0\"><colgroup width=\"115\"></colgroup><colgroup span=\"2\" width=\"77\"></colgroup>"
                                            "<tr><td style=\"border-bottom: 2px solid #13773a\" colspan=3 align=\"center\" valign=middle bgcolor=\"#E2F0E6\"><b><font face=\"Georgia\" size=3 color=\"#13773A\">Quarterly totals</font></b></td></tr>"
                                            "<tr><td align=\"left\">Rent</td><td align=\"right\"><i>$1,234.50</i></td><td align=\"right\" rowspan=2>$99.00</td></tr>"
                                            "<tr><td>Food</td><td>$5.00</td></tr></table></body></html>");
        ClipPage page;
        QVERIFY(readClipPage(html, &page));
        QVector<int> grid;
        const QVector<LookCell> cells = lookCellsOf(page.doc, &grid);
        QCOMPARE(grid, (QVector<int>{115 * 15 + 216, 77 * 15 + 216, 77 * 15 + 216}));   // (the width of the words, and the cell's two margins)
        QCOMPARE(cells.size(), 7);
        QCOMPARE(cells[0].span, 3);
        QCOMPARE(cells[0].width, 269 * 15 + 3 * 216);
        QCOMPARE(cells[0].font, QStringLiteral("Georgia"));
        QCOMPARE(cells[0].fill, QStringLiteral("E2F0E6"));
        QCOMPARE(cells[0].vAlign, QStringLiteral("center"));
        QVERIFY(cells[0].bold);
        QCOMPARE(cells[0].size, 24);   // (a font tag of size 3 is 12 points: 24 half-points)
        QVERIFY(cells[2].italic);
        QCOMPARE(cells[2].jc, QStringLiteral("right"));
        QCOMPARE(cells[3].vMerge, QStringLiteral("restart"));
        QCOMPARE(cells[6].vMerge, QStringLiteral("continue"));
        QVERIFY(cells[6].text.isEmpty());
    }

    void aClipboardTableWithoutWidthsHasEvenColumnsAndWidthsTooWideAreFitted()
    {
        ClipPage even;
        QVERIFY(readClipPage(QStringLiteral("<table><tr><td>a</td><td>b</td><td>c</td></tr></table>"), &even));
        QVector<int> grid;
        lookCellsOf(even.doc, &grid);
        QCOMPARE(grid.size(), 3);
        QCOMPARE(grid[0], grid[1]);
        QCOMPARE(grid[1], grid[2]);
        ClipPage wide;
        QVERIFY(readClipPage(QStringLiteral("<table><colgroup span=\"2\" width=\"2000\"></colgroup><tr><td>a</td><td>b</td></tr></table>"), &wide));
        grid.clear();
        lookCellsOf(wide.doc, &grid);
        QCOMPARE(grid[0] + grid[1], 9360);
        QCOMPARE(grid[0], grid[1]);
    }

    void onlyAPictureInACellIsSaidToBeLeftOut()
    {
        ClipPage page;
        const QString cells = QStringLiteral("<table><tr><td>a</td><td>b</td></tr></table>");
        QVERIFY(readClipPage(QStringLiteral("<p>Words <img src=\"data:image/png;base64,iVBORw0KGgo=\"> and a picture</p>") + cells, &page));
        QVERIFY(!page.leftOutPictures);
        QVERIFY(readClipPage(QStringLiteral("<table><tr><td>a <img src=\"http://127.0.0.1:9/x.png\"></td><td>b</td></tr></table>"), &page));
        QVERIFY(page.leftOutPictures);
        QVERIFY(readClipPage(cells + QStringLiteral("<p><img src=\"http://127.0.0.1:9/x.png\"></p>"), &page));
        QVERIFY(!page.leftOutPictures);
    }

    void aTablePastTheLimitsOfSizeSaysWhyItIsRefused()
    {
        ClipPage page;
        ClipRefusal why = ClipRefusal::None;
        QVERIFY(!readClipPage(QStringLiteral("<p>No table</p>"), &page, kClipPageWidthTwips, &why));
        QCOMPARE(why, ClipRefusal::NoTable);
        QVERIFY(!readClipPage(QString(kMostClipHtmlBytes + 1, QLatin1Char(' ')) + QStringLiteral("<table><tr><td>a</td><td>b</td></tr></table>"), &page, kClipPageWidthTwips, &why));
        QCOMPARE(why, ClipRefusal::TooLarge);
        QVERIFY(readClipPage(QStringLiteral("<table><tr><td>a</td><td>b</td></tr></table>"), &page, kClipPageWidthTwips, &why));
    }

    void aPageWithWordsAndATableIsBothAndAPictureInACellIsLeftOut()
    {
        ClipPage page;
        QVERIFY(readClipPage(QStringLiteral("<p>Before</p><table><tr><td>a<img src=\"data:image/png;base64,iVBORw0KGgo=\"></td><td>b</td></tr></table><p>After</p>"), &page));
        QVERIFY(page.leftOutPictures);
        QVector<QString> texts;
        for (const Block &b : page.doc.body)
            if (!b.isRaw) {
                QString t;
                for (const Inline &in : b.para.content) t += in.text;
                if (!t.isEmpty()) texts << t;
            }
        QCOMPARE(texts, (QVector<QString>{QStringLiteral("Before"), QStringLiteral("a"), QStringLiteral("b"), QStringLiteral("After")}));
        QVERIFY(!readClipPage(QStringLiteral("<p>No table</p>"), &page));
        QVERIFY(!readClipPage(QStringLiteral("<table><tr><td>one</td></tr></table>"), &page));
    }

    void aClipboardTableNeverNamesAnythingToFetchAndIgnoresScriptsAndStyleSheets()
    {
        ClipPage page;
        QVERIFY(readClipPage(QStringLiteral("<html><head><link rel=\"stylesheet\" href=\"http://127.0.0.1:9/x.css\"><script>alert(1)</script></head><body onload=\"alert(2)\"><table background=\"http://127.0.0.1:9/b.png\">"
                                            "<tr><td style=\"background:url(http://127.0.0.1:9/c.png)\" onclick=\"alert(3)\"><a href=\"http://127.0.0.1:9/l\">link</a><script>alert(4)</script></td><td>b</td></tr></table></body></html>"), &page));
        const QVector<LookCell> cells = lookCellsOf(page.doc);
        QCOMPARE(cells.size(), 2);
        QCOMPARE(cells[0].text, QStringLiteral("link"));
        QVERIFY(cells[0].fill.isEmpty());
        for (const KeptPart &p : page.doc.parts) QVERIFY(!p.name.contains(QLatin1String("alert")));
    }

    void aClipboardTableIsBoundedAndEveryLimitHolds()
    {
        // rows, columns, characters of a cell, and paragraphs of a cell
        QString h = QStringLiteral("<table>");
        for (int r = 0; r < kMostClipRows + 40; ++r) {
            h += QStringLiteral("<tr>");
            for (int c = 0; c < kMostClipColumns + 20; ++c) h += QStringLiteral("<td>x</td>");
            h += QStringLiteral("</tr>");
        }
        h += QStringLiteral("</table>");
        ClipPage page;
        QVERIFY(readClipPage(h, &page));
        QVERIFY(page.truncated);
        QCOMPARE(lookCellsOf(page.doc).size(), kMostClipRows * kMostClipColumns);
        QVERIFY(page.cutSize && !page.cutText && !page.cutNesting);
        // a cell holds a whole article: 4,400 characters and 150 paragraphs arrive whole
        QString words = QStringLiteral("<table><tr><td>menu</td><td>") + QString(4400, QLatin1Char('w')) + QStringLiteral("</td><td>");
        for (int i = 0; i < 150; ++i) words += QStringLiteral("<p>p</p>");
        words += QStringLiteral("</td></tr></table>");
        QVERIFY(readClipPage(words, &page));
        QVERIFY(!page.truncated);
        QVector<LookCell> cells = lookCellsOf(page.doc);
        QCOMPARE(cells[1].text.size(), 4400);
        QCOMPARE(cells[2].text.size(), 150);
        // the words of all the tables together are bounded, and the notice's reason is the words
        QString lots = QStringLiteral("<table><tr><td>a</td><td>");
        for (int i = 0; i < kMostClipPageParagraphs + 50; ++i) lots += QStringLiteral("<p>p</p>");
        lots += QStringLiteral("</td></tr></table>");
        QVERIFY(readClipPage(lots, &page));
        QVERIFY(page.cutText && !page.cutSize && !page.cutNesting);
        cells = lookCellsOf(page.doc);
        QCOMPARE(cells[1].text.size(), kMostClipPageParagraphs - 1);
        // tables inside tables stand as deep as a document allows; deeper are left out
        QString deep;
        for (int i = 0; i < 12; ++i) deep += QStringLiteral("<table><tr><td>d") + QString::number(i) + QStringLiteral("</td><td>");
        deep += QStringLiteral("core");
        for (int i = 0; i < 12; ++i) deep += QStringLiteral("</td></tr></table>");
        QVERIFY(readClipPage(deep, &page));
        QVERIFY(page.cutNesting && !page.cutSize && !page.cutText);
        QCOMPARE(lookCellsOf(page.doc).size(), kMaxTableDepth * 2);
        QVERIFY(!readClipPage(QString(kMostClipHtmlBytes + 1, QLatin1Char(' ')) + QStringLiteral("<table><tr><td>a</td><td>b</td></tr></table>"), &page));
        // the count of cells of all the tables together is a limit of its own
        QString many;
        for (int i = 0; i < 70; ++i) {
            many += QStringLiteral("<table>");
            for (int r = 0; r < 500; ++r) many += QStringLiteral("<tr><td>1</td><td>2</td></tr>");
            many += QStringLiteral("</table><p>x</p>");
        }
        const int before = clipLookParses();
        QVERIFY(readClipPage(many, &page));
        QCOMPARE(clipLookParses(), before + 1);
        QVERIFY(lookCellsOf(page.doc).size() <= kMostClipLookCells);
    }

    // ---- a web page from outside is rewritten into a small form before the page's parser sees it (htmlguard.cpp)
    static QString repeatedText(const QString &unit, qint64 n, const QString &before = QString(), const QString &after = QString())
    {
        QString h = before;
        h.reserve(int(before.size() + after.size() + unit.size() * n));
        for (qint64 i = 0; i < n; ++i) h += unit;
        return h + after;
    }
    // The parser reads the guarded page as it reads the page, down to every look counted above.
    void sameLook(const QString &page, const char *what)
    {
        const GuardedHtml g = guardHtml(page);
        QVERIFY2(g.refusal == HtmlRefusal::None, what);
        Look a = lookOf(page), b = lookOf(g.html);
        // (the space that ends a line is not seen: the guard does not write one before a part that starts a line)
        static const QRegularExpression endOfLine(QStringLiteral(" +(\n|$)"));
        a.text.replace(endOfLine, QStringLiteral("\\1"));
        b.text.replace(endOfLine, QStringLiteral("\\1"));
        QVERIFY2(a.text == b.text, qPrintable(QString::fromLatin1(what) + QStringLiteral(": the words differ: [") + a.text.left(200) + QStringLiteral("] and [") + b.text.left(200) + QLatin1Char(']')));
        QVERIFY2(a.n == b.n, qPrintable(QString::fromLatin1(what) + QStringLiteral(": ") + lookText(a) + QStringLiteral("and ") + lookText(b)));
    }

    void theGuardedPageIsReadAsThePageIsRead_data()
    {
        QTest::addColumn<QString>("page");
        QTest::newRow("words and breaks") << QStringLiteral("<p>One <b>bold</b>, <i>italic</i>, <u>underlined</u>, <s>struck</s>, x<sub>2</sub>, and y<sup>3</sup>.<br>Next line &amp; more &nbsp;&lt;done&gt;</p><p>Two</p>");
        QTest::newRow("headings and alignment") << QStringLiteral("<h1>Title</h1><h3 align=center>Centered</h3><p align=right>Right</p><div>Plain div</div><blockquote>Quoted</blockquote><center>Centered text</center>");
        QTest::newRow("fonts and colors") << QStringLiteral("<p><font color=red size=5 face=Arial>big red</font> <span style=\"color:#00f;font-family:'Times New Roman',serif;font-size:14pt;font-weight:bold\">blue</span> <span style=\"background:#ff0\">marked</span></p>");
        QTest::newRow("links") << QStringLiteral("<p>See <a href=\"https://example.com/a?b=1&amp;c=2\">this page</a> and <a name=top>an anchor</a>.</p>");
        QTest::newRow("lists") << QStringLiteral("<ul><li>one<li>two<ul><li>nested a<li>nested b</ul><li>three</ul><ol start=4><li>four<li>five</ol><dl><dt>Term<dd>Meaning</dl>");
        QTest::newRow("a table") << QStringLiteral("<table border=1 width=\"80%\" cellpadding=3><tr><th>Name<th>Value<tr><td bgcolor=#ccc>a<td align=right>1<tr><td colspan=2 style=\"background:#ff0;font-weight:bold\">total</table><p>after</p>");
        QTest::newRow("spans") << QStringLiteral("<table><tr><td rowspan=2>a<td>b<td>c<tr><td colspan=2>d</table>");
        QTest::newRow("a picture") << QStringLiteral("<p>Text <img src=\"data:image/png;base64,iVBORw0KGgo=\" width=20 height=10> more</p>");
        QTest::newRow("preformatted") << QStringLiteral("<p>Code:</p><pre>first\n    indented &amp; spaced\nlast</pre><p>after</p>");
        QTest::newRow("a browser page") << QStringLiteral("<!DOCTYPE html><html><head><title>T</title><script>var a='<b>';</script></head><body class=x><div><p class=y>Hello <span>there</span></p></div></body></html>");
        QTest::newRow("a page of the html kind") << QStringLiteral("<html><body><p>Hello <b>world</b></p><ul><li>one</li></ul></body></html>");
        QTest::newRow("a page that says its direction") << QStringLiteral("<html dir=rtl><body><p>one</p><ul><li>two</li></ul></body></html>");
        QTest::newRow("a body that says its direction") << QStringLiteral("<html><body dir=rtl><p>one</p><p dir=ltr>two</p></body></html>");
        QTest::newRow("a part with no html around it") << QStringLiteral("<body><p>one</p></body>");
        QTest::newRow("a page that keeps its spaces") << QStringLiteral("<html><head><meta name=\"qrichtext\" content=\"1\" /></head><body><p>a   b</p><p>  indented</p></body></html>");
        QTest::newRow("a copied part of a page") << QStringLiteral("<html><body><p>before the part</p><!--StartFragment--><p>the <b>part</b></p><table><tr><td>cell</td></tr></table><!--EndFragment--><p>after the part</p></body></html>");
        QTest::newRow("a copied part inside a line") << QStringLiteral("<html><head><style>p{color:red}</style></head><body><!--StartFragment-->just <i>some</i> words<!--EndFragment--></body></html>");
        QTest::newRow("slack in the markup") << QStringLiteral("<ul><li>a<li>b</ul><table><tr><td>x<td>y<tr><td>z</table><p>one<p>two<b>bold<i>both</b>only italic</i>");
    }
    // fails when off: no (the guard that changes nothing passes it: it holds the guard to the look of the page)
    void theGuardedPageIsReadAsThePageIsRead()
    {
        QFETCH(QString, page);
        sameLook(page, QTest::currentDataTag());
    }

    // fails when off: yes (the marks of a copied part dropped: the parser then reads the whole page)
    void theMarksOfACopiedPartAreKeptOnceEach()
    {
        const GuardedHtml g = guardHtml(QStringLiteral("<html><body>a<!--StartFragment--><p>b</p><!--StartFragment--><!--EndFragment--> c<!--EndFragment--><!-- other --></body></html>"));
        QCOMPARE(g.html.count(QLatin1String("<!--StartFragment-->")), 1);
        QCOMPARE(g.html.count(QLatin1String("<!--EndFragment-->")), 1);
        QCOMPARE(g.html.count(QLatin1String("<!--")), 2);
        const Look whole = lookOf(QStringLiteral("<html><body>a<p>b</p> c</body></html>"));
        const Look part = lookOf(g.html);
        QVERIFY(!(whole == part));   // (the parser reads between the marks)
        QCOMPARE(part.text, QStringLiteral("b"));
    }

    void whatNoAppUsesIsLeftOutAndItsWordsStay()
    {
        const QString page = QStringLiteral(
            "<html><head><title>The title</title><meta charset=utf-8><style>p{color:red}</style><script>alert('x<b>')</script></head><body onload=\"evil()\">"
            "<!-- a comment <b>hidden</b> --><![CDATA[ cdata <i>hidden</i> ]]><form action=\"/x\"><label>Name</label><input type=text value=v><button onclick=\"go()\">Send</button></form>"
            "<p class=\"c\" id=\"i\" onclick=\"bad()\" data-x=\"1\">Words <abbr title=t>abbr</abbr> <mark>marked</mark> <custom-tag>custom</custom-tag></p>"
            "<iframe src=\"http://x\">frame text</iframe><noscript>no script text</noscript><svg><text>svg text</text></svg></body></html>");
        const GuardedHtml g = guardHtml(page);
        QCOMPARE(g.refusal, HtmlRefusal::None);
        for (const char *gone : {"The title", "alert", "evil", "hidden", "cdata", "onclick", "class=", "id=", "data-x", "script", "<style", "<form", "<input", "<button", "<iframe", "frame text", "no script text", "<svg", "<head", "<abbr", "<mark", "custom-tag", "action"})
            QVERIFY2(!g.html.contains(QLatin1String(gone)), gone);
        for (const char *stays : {"Name", "Send", "Words", "abbr", "marked", "custom", "svg text"})
            QVERIFY2(g.html.contains(QLatin1String(stays)), stays);
        QVERIFY(g.html.contains(QLatin1String("<p style=\"color:red\">")));   // (the page's style sheet is not kept as a part: what it says of the paragraph is written on it)
        QVERIFY2(!g.html.contains(QLatin1Char('\n')), "markup written without a newline");
        // (the page's own wrappers are one each, with nothing of theirs but a direction)
        QVERIFY(g.html.startsWith(QLatin1String("<html><body>")) && g.html.endsWith(QLatin1String("</body></html>")));
        QCOMPARE(g.html.count(QLatin1String("<body")), 1);
    }

    // fails when off: yes, each scheme (the check of linkAddressKept taken out of htmlguard.cpp: the address is written as it stands)
    void aLinkKeepsItsAddressOnlyForTheSchemesThatAreUsed()
    {
        auto hrefOf = [](const QString &address) {
            const GuardedHtml g = guardHtml(QStringLiteral("<p>go <a href=\"") + address + QStringLiteral("\">the words</a></p>"));
            if (!g.html.contains(QLatin1String(">the words</a>"))) return QStringLiteral("!words: ") + g.html;   // (the words always stay)
            const qsizetype at = g.html.indexOf(QLatin1String("href=\""));
            return at < 0 ? QString() : g.html.mid(at + 6, g.html.indexOf(QLatin1Char('"'), at + 6) - at - 6);
        };
        for (const QString &kept : {QStringLiteral("http://example.com/a?b=1"), QStringLiteral("https://example.com/"), QStringLiteral("mailto:me@example.com"), QStringLiteral("MAILTO:me@example.com"),
                                    QStringLiteral("tel:+15551234"), QStringLiteral("ftp://example.com/f"), QStringLiteral("page.html"), QStringLiteral("../up/page.html#part"), QStringLiteral("#top"),
                                    QStringLiteral("//example.com/x"), QStringLiteral("page.html?a=b:c"), QStringLiteral("/root/page.html")}) {
            QCOMPARE(hrefOf(kept), kept);
        }
        for (const QString &left : {QStringLiteral("javascript:alert(1)"), QStringLiteral("JaVaScRiPt:alert(1)"), QStringLiteral("  javascript:alert(1)"), QStringLiteral("java\tscript:alert(1)"),
                                    QStringLiteral("java&#115;cript:alert(1)"), QStringLiteral("&#106;avascript:alert(1)"), QStringLiteral("javascript&#58;alert(1)"), QStringLiteral("vbscript:msgbox(1)"),
                                    QStringLiteral("file:///etc/passwd"), QStringLiteral("data:text/html,<b>x</b>"), QStringLiteral("data:text/html;base64,PGI+eDwvYj4="), QStringLiteral("ms-msdt:/id"),
                                    QStringLiteral("\\\\host\\share"), QStringLiteral("x\x01:y")}) {
            QVERIFY2(hrefOf(left).isEmpty(), qPrintable(left));
        }
        // (the anchor's own name stays, with or without an address)
        QVERIFY(guardHtml(QStringLiteral("<a name=top href=\"javascript:x\">t</a>")).html.contains(QLatin1String("name=\"top\"")));
    }
    // fails when off: yes, each address (the check of pictureAddressKept taken out of htmlguard.cpp)
    void aPictureKeepsItsSourceOnlyWhenAReaderCanUseIt()
    {
        auto kept = [](const QString &src, bool folder) {
            HtmlLimits limits;
            limits.folderPictures = folder;
            const GuardedHtml g = guardHtml(QStringLiteral("<p>a <img src=\"") + src + QStringLiteral("\" width=10> b</p>"), limits);
            if (g.counts.pictures != (g.html.contains(QLatin1String("<img")) ? 1 : 0)) return false;   // (a picture left out is not counted)
            return g.html.contains(QLatin1String("<img src=\"") + src + QLatin1String("\""));
        };
        // a picture the page holds is kept with a folder or without
        for (const QString &yes : {QStringLiteral("data:image/png;base64,iVBORw0KGgo="), QStringLiteral("DATA:image/gif;base64,R0lGOD")}) {
            QVERIFY2(kept(yes, true), qPrintable(yes));
            QVERIFY2(kept(yes, false), qPrintable(yes));
        }
        // a path inside the page's folder is kept for a page that has one (an opened file), and for no other
        for (const QString &yes : {QStringLiteral("a.png"), QStringLiteral("images/a.png?v=2"), QStringLiteral("./a.png"), QStringLiteral("images/a%20b.png"), QStringLiteral("a/b/c.png#x")}) {
            QVERIFY2(kept(yes, true), qPrintable(yes));
            QVERIFY2(!kept(yes, false), qPrintable(yes + QStringLiteral(" without a folder")));
        }
        // no address is kept that is not one of those: the network, a script, a file: address in any form, a path that is not inside the folder in any spelling
        for (const QString &no : {QStringLiteral("http://example.com/a.png"), QStringLiteral("https://example.com/a.png"), QStringLiteral("ftp://example.com/a.png"), QStringLiteral("//example.com/a.png"),
                                  QStringLiteral("javascript:alert(1)"), QStringLiteral("data:text/html;base64,PGI+"), QStringLiteral("data:application/x-sh,x"), QStringLiteral("gopher://x/a.png"),
                                  QStringLiteral("&#104;ttp://x/a.png"), QStringLiteral("file:x.png"), QStringLiteral("file:/x.png"), QStringLiteral("file:///home/me/a.png"), QStringLiteral("file://host/x.png"),
                                  QStringLiteral("FILE:///a.png"), QStringLiteral("File:x.png"), QStringLiteral("  file:///a.png"), QStringLiteral("\x01file:///a.png"), QStringLiteral("\tfile:x.png"),
                                  QStringLiteral("fi\nle:///a.png"), QStringLiteral("&#102;ile:///a.png"), QStringLiteral("&#x66;ile:///a.png"), QStringLiteral("file&colon;///a.png"), QStringLiteral("f&#105;le:/a.png"),
                                  QStringLiteral("file%3a///a.png"), QStringLiteral("/etc/a.png"), QStringLiteral("\\\\host\\share\\a.png"), QStringLiteral("C:/a.png"), QStringLiteral("c:a.png"), QStringLiteral("a\\b.png"),
                                  QStringLiteral("../a.png"), QStringLiteral("images/../../a.png"), QStringLiteral("file:///a/../b.png"), QStringLiteral("a/b/../../../c.png"), QStringLiteral("%2e%2e/a.png"),
                                  QStringLiteral("%2E%2E/a.png"), QStringLiteral(".%2e/a.png"), QStringLiteral("a/%2e%2e/b.png"), QStringLiteral("a%2f..%2fb.png"), QStringLiteral("a/..%5cb.png"), QStringLiteral("a/%252e%252e/b.png"),
                                  QStringLiteral("a/&#46;&#46;/b.png"), QStringLiteral("a/&#x2e;&#x2E;/b.png"), QStringLiteral("a/&period;&period;/b.png"), QStringLiteral("a/..&sol;b.png"), QStringLiteral("a/&#47;..&#47;b.png"),
                                  QStringLiteral("a/...../b.png"), QStringLiteral("a/.. /b.png"), QStringLiteral("a%00b.png"), QStringLiteral("a%0ab.png"), QStringLiteral("a&#10;b.png"), QStringLiteral("a\tb.png"),
                                  QStringLiteral("a/&bogus;/b.png"), QStringLiteral("a&amp;b.png"), QStringLiteral("a/b.png:stream")})
            QVERIFY2(!kept(no, true) && !kept(no, false), qPrintable(no));
    // (a picture with no address has nothing to show)
        QVERIFY(!guardHtml(QStringLiteral("<p>a <img width=10> b</p>")).html.contains(QLatin1String("<img")));
        // (the words around a picture that is left out stay in their place)
        QCOMPARE(QTextDocumentFragment::fromHtml(guardHtml(QStringLiteral("<p>a <img src=\"http://x/a.png\"> b</p>")).html).toPlainText().simplified(), QStringLiteral("a b"));
    }

    // A page's own style sheet with simple rules (a part's name, a class, both) formats the page as the parser formats it without the guard.
    // fails when off: yes (the sheet reader of htmlguard.cpp taken out: the page opens with none of its looks)
    void aPagesSimpleStyleSheetFormatsItAsTheParserDoes_data()
    {
        QTest::addColumn<QString>("page");
        QTest::addColumn<QString>("must");   // a look the page must have, so that the page is not the same by having none
        QTest::newRow("a name") << QStringLiteral("<html><head><style type=\"text/css\">p{color:#0000ff} h1{font-weight:bold;text-align:center}</style></head><body><p>blue</p><h1>Head</h1></body></html>") << QStringLiteral("color=1");
        QTest::newRow("a class") << QStringLiteral("<style>.k{color:red;font-style:italic}</style><p>plain</p><p class=k>red</p><p class=\"a k\">both</p>") << QStringLiteral("italic=2");
        QTest::newRow("a name and a class") << QStringLiteral("<style>td.a{background:#ffff00;font-weight:bold} td{font-size:12pt}</style><table><tr><td class=a>x</td><td>y</td><td class=b>z</td></tr></table>") << QStringLiteral("cell backgrounds=1");
        QTest::newRow("several names") << QStringLiteral("<style>td,th{font-family:Arial;font-size:11pt} th{font-weight:bold}</style><table><tr><th>h</th><td>d</td></tr></table>") << QStringLiteral("font family=2");
        QTest::newRow("the part's own style wins") << QStringLiteral("<style>p{color:#ff0000;background:#00ff00}</style><p style=\"color:#0000ff\">own</p>") << QStringLiteral("text background=1");
        QTest::newRow("comments and rules left out") << QStringLiteral("<style>/* a comment */ p{color:#0000ff} @media print { p{color:#00ff00} } /* p{color:red} */ b{font-style:italic}</style><p>x <b>y</b></p>") << QStringLiteral("italic=1");
        QTest::newRow("a body") << QStringLiteral("<html><head><style>body{font-family:Georgia;color:#333333}</style></head><body><p>text</p></body></html>") << QStringLiteral("font family=1");
    }
    void aPagesSimpleStyleSheetFormatsItAsTheParserDoes()
    {
        QFETCH(QString, page);
        QFETCH(QString, must);
        sameLook(page, "a style sheet");
        QVERIFY2(lookText(lookOf(guardHtml(page).html)).contains(must), qPrintable(must + QStringLiteral(" in ") + lookText(lookOf(guardHtml(page).html))));
        QVERIFY(guardHtml(page).counts.sheetApplied > 0);
    }
    // A copied spreadsheet whose cells say their look with a class (the sheet is in a comment, with other properties too): the fills, bold headers, and alignment of every cell stay.
    // fails when off: yes (the sheet reader taken out)
    void aClassStyledSpreadsheetKeepsItsFillsAndHeaders()
    {
        QString page = QStringLiteral("<html><head><style><!--\ntable{mso-displayed-decimal-separator:\".\"}\ntd{padding-top:1px;mso-number-format:General;vertical-align:bottom}\n.xl65{background:#FFFF00}\n.xl66{font-weight:700;text-align:center}\n.xl67{color:#FF0000;text-align:right}\n--></style></head><body><!--StartFragment--><table border=0 cellpadding=0 cellspacing=0>");
        for (int r = 0; r < 20; ++r) {
            page += QStringLiteral("<tr>");
            for (int c = 0; c < 5; ++c) page += QStringLiteral("<td class=%1>%2</td>").arg(r == 0 ? "xl66" : (c == 0 ? "xl65" : "xl67")).arg(r * 5 + c);
            page += QStringLiteral("</tr>");
        }
        page += QStringLiteral("</table><!--EndFragment--></body></html>");
        const GuardedHtml g = guardHtml(page);
        QCOMPARE(int(g.refusal), int(HtmlRefusal::None));
        QCOMPARE(g.html.count(QLatin1String("background:#FFFF00")), 19);
        QCOMPARE(g.html.count(QLatin1String("font-weight:700;text-align:center")), 5);
        QCOMPARE(g.html.count(QLatin1String("color:#FF0000;text-align:right")), 19 * 4);
        QVERIFY(!g.html.contains(QLatin1String("mso-")));
        const Look l = lookOf(g.html);
        QCOMPARE(l.n.value(QStringLiteral("cell backgrounds")), 19);
        QCOMPARE(l.n.value(QStringLiteral("bold")), 5);
        QCOMPARE(l.n.value(QStringLiteral("aligned")), 5 + 19 * 4);
        QCOMPARE(l.n.value(QStringLiteral("color")), 19 * 4);
    }
    // fails when off: yes, each (the bound taken out of readSheet)
    void aHostileStyleSheetIsBoundedAndSaysNothingMore()
    {
        auto guarded = [](const QString &sheet, const QString &body = QStringLiteral("<p class=a>x</p>")) { return guardHtml(QStringLiteral("<style>") + sheet + QStringLiteral("</style>") + body); };
        // 100,000 rules: only the first few thousand are kept, and the page's own characters of style are no more than the limit
        QString many;
        for (int i = 0; i < 100000; ++i) many += QStringLiteral("p.a%1{color:red}\n").arg(i);
        GuardedHtml g = guarded(many);
        QCOMPARE(int(g.refusal), int(HtmlRefusal::None));
        QCOMPARE(g.counts.sheetRules, kMostHtmlSheetRules);
        QVERIFY(g.counts.sheetChars <= kMostHtmlSheetChars);
        QCOMPARE(int(guarded(many).counts.sheetRules), kMostHtmlSheetRules);
        // a sheet of a megabyte of one selector list, or of one very long selector: nothing kept, and no time for the page
        g = guarded(QString(1 << 20, QLatin1Char('a')) + QStringLiteral("{color:red}"));
        QCOMPARE(g.counts.sheetRules, 0);
        QCOMPARE(g.counts.sheetChars, qint64(kMostHtmlSheetChars));
        QString list;
        for (int i = 0; i < 200000; ++i) list += QStringLiteral("p,");
        g = guarded(list + QStringLiteral("p{color:red}"));
        QCOMPARE(g.counts.sheetRules, 0);   // (the list is over its length: the rule is left out)
        // a rule that never ends is no rule, and ends the sheet
        g = guarded(QStringLiteral("p{color:red"), QStringLiteral("<p>x</p>"));
        QCOMPARE(g.counts.sheetRules, 0);
        QVERIFY(g.html.contains(QLatin1String("<p>x</p>")));
        g = guarded(QStringLiteral("b{font-style:italic} p{color:red; b{color:blue}"), QStringLiteral("<p>x<b>y</b></p>"));
        QCOMPARE(g.counts.sheetRules, 1);
        QVERIFY(!g.html.contains(QLatin1String("color:red")));
        // comments: one in a selector or never closed leaves its rule out; one in a declaration is cut out
        g = guarded(QStringLiteral("p/*{*/{color:red} /* never closed p{color:blue}"), QStringLiteral("<p>x</p>"));
        QCOMPARE(g.counts.sheetRules, 0);
        g = guarded(QStringLiteral("p{color:/* ; background:url(x) */red}"), QStringLiteral("<p>x</p>"));
        QVERIFY2(g.html.contains(QLatin1String("<p style=\"color:red\">")), qPrintable(g.html));
        // an end tag inside a string ends the sheet there (as for a page's own parser); what follows is a page's own markup, and its script is left out
        g = guarded(QStringLiteral("p{content:\""), QStringLiteral("</style><script>alert(1)</script><p>x</p>\"}"));
        QVERIFY2(!g.html.contains(QLatin1String("alert")) && !g.html.contains(QLatin1String("<script")), qPrintable(g.html));
        // nothing a style attribute may not say: no address, no script, no other rule
        g = guarded(QStringLiteral("@import url(http://x/a.css); p{background:url(javascript:alert(1));color:red;behavior:url(x.htc);width:expression(alert(1))} td{background-image:url(x)} a:hover{color:blue} p#x{color:blue} p p{color:blue} p[x]{color:blue} *{color:blue}"),
                    QStringLiteral("<p>x</p><td>y</td>"));
        QVERIFY2(g.html.contains(QLatin1String("<p style=\"color:red\">")), qPrintable(g.html));
        QVERIFY2(!g.html.contains(QLatin1String("url")) && !g.html.contains(QLatin1String("alert")) && !g.html.contains(QLatin1String("blue")) && !g.html.contains(QLatin1String("behavior")), qPrintable(g.html));
        QCOMPARE(g.counts.sheetRules, 1);
        // a rule of many declarations is held to the declarations a style keeps, and a name's rules to the characters of one style
        QString decls;
        for (int i = 0; i < 100; ++i) decls += QStringLiteral("margin-top:%1px;").arg(i);
        g = guarded(QStringLiteral("p{") + decls + QStringLiteral("}"), QStringLiteral("<p>x</p>"));
        QCOMPARE(g.html.count(QLatin1String("margin-top")), kMostStyleDeclarations);
        // style sheets in many elements: the characters read are all of them, never more than the limit
        QString repeated;
        for (int i = 0; i < 200; ++i) repeated += QStringLiteral("<style>") + QString(2000, QLatin1Char(' ')) + QStringLiteral("p{color:red}</style>");
        g = guardHtml(repeated + QStringLiteral("<p>x</p>"));
        QCOMPARE(g.counts.sheetRules, 200);
        QVERIFY(g.counts.sheetChars <= kMostHtmlSheetChars);
        g = guardHtml(repeated + repeated + QStringLiteral("<p>x</p>"));   // (twice that: the characters stop at the limit)
        QCOMPARE(g.counts.sheetChars, qint64(kMostHtmlSheetChars));
        QVERIFY(g.counts.sheetRules < 400);
        // a sheet with limits turned down: the rules are the limit, the characters are the limit
        HtmlLimits few;
        few.sheetRules = 3;
        QCOMPARE(guardHtml(QStringLiteral("<style>a{color:red}b{color:red}i{color:red}u{color:red}s{color:red}</style><p>x</p>"), few).counts.sheetRules, 3);
        few = HtmlLimits();
        few.sheetChars = 20;
        QCOMPARE(guardHtml(QStringLiteral("<style>a{color:red}b{color:red}i{color:red}u{color:red}s{color:red}</style><p>x</p>"), few).counts.sheetRules, 1);   // (the text is cut at 20 characters: one rule, and half of the next)
    }

    // A copied spreadsheet block: a style on every cell, as another program writes it to the clipboard.
    static QString styledSheet(int rows, int cols)
    {
        QString page = QStringLiteral("<html><body><!--StartFragment--><table border=0 cellpadding=0 cellspacing=0 style=\"border-collapse:collapse;table-layout:fixed\">");
        for (int r = 0; r < rows; ++r) {
            page += QStringLiteral("<tr height=20 style=\"height:15.0pt\">");
            for (int c = 0; c < cols; ++c) {
                page += QStringLiteral("<td class=xl65 style=\"%1font-size:11.0pt;font-family:Calibri,sans-serif;text-align:general;vertical-align:bottom;border:none;mso-ignore:padding;color:black;background:#%2\">%3</td>")
                            .arg(r == 0 ? QStringLiteral("font-weight:700;") : QString(), (r + c) % 7 == 0 ? QStringLiteral("FFFF00") : QStringLiteral("FFFFFF"), QString::number(r * cols + c));
            }
            page += QStringLiteral("</tr>");
        }
        return page + QStringLiteral("</table><!--EndFragment--></body></html>");
    }
    // The two everyday blocks that the style cap must let through with every look kept: 5,000 x 20 cells (10 million characters of style), and a price list of 20,000 x 8 (16.3 million).
    // fails when off: yes for the cap (a cap under 16.3 million leaves out looks of the price list, and the count says so; theStylesOfAPageAreHeldToTheCharacterCap fails with the check taken out)
    void aCopiedSpreadsheetKeepsTheLookOfEveryCell()
    {
        for (const QPair<int, int> shape : {QPair<int, int>(5000, 20), QPair<int, int>(20000, 8)}) {
            const GuardedHtml g = guardHtml(styledSheet(shape.first, shape.second));
            QCOMPARE(int(g.refusal), int(HtmlRefusal::None));
            QCOMPARE(g.counts.cells, qint64(shape.first) * shape.second);
            QCOMPARE(g.counts.stylesLeftOut, 0);
            QCOMPARE(g.html.count(QLatin1String("font-family:Calibri,sans-serif")), shape.first * shape.second);
            QVERIFY(g.html.contains(QLatin1String("background:#FFFF00")));
            QVERIFY(g.html.contains(QLatin1String("font-weight:700")));
            QVERIFY(!g.html.contains(QLatin1String("mso-")));
            QVERIFY(g.counts.styleChars <= kMostHtmlStyleChars);
        }
    }
    // fails when off: yes (the check of the style characters taken out of htmlguard.cpp)
    void theStylesOfAPageAreHeldToTheCharacterCap()
    {
        QStringList family;   // (eight long declarations: a value is at most 100 characters)
        for (int i = 0; i < 8; ++i) family << QStringLiteral("font-family:") + QString(90, QLatin1Char('a'));
        const QString unit = QStringLiteral("<span style=\"") + family.join(QLatin1Char(';')) + QStringLiteral("\">x</span>");
        const qint64 each = guardHtml(unit).counts.styleChars;
        QVERIFY(each > 800);
        const qint64 fit = kMostHtmlStyleChars / each;
        GuardedHtml g = guardHtml(repeatedText(unit, fit));
        QCOMPARE(g.counts.stylesLeftOut, 0);
        QVERIFY(g.counts.styleChars <= kMostHtmlStyleChars);
        g = guardHtml(repeatedText(unit, fit + 2));
        QCOMPARE(g.counts.stylesLeftOut, 2);
        QVERIFY(g.counts.styleChars <= kMostHtmlStyleChars);
        QCOMPARE(int(g.refusal), int(HtmlRefusal::None));
    }

    // A table's own style that says "no border" over its own border attribute (what a copied web spreadsheet writes) is not a default, and the table comes out as it does unguarded.
    // fails when off: yes (the border test of isDefault taken back to the border of the table the part stands in)
    void aTableStyleThatSaysNoBorderOverItsBorderAttributeIsKept()
    {
        const QString page = QStringLiteral("<table border=1 style=\"border:none\"><tr><td>a</td><td style=\"border:none\">b</td></tr></table>");
        const GuardedHtml g = guardHtml(page);
        QVERIFY2(g.html.contains(QLatin1String("<table border=\"1\" style=\"border:none\">")), qPrintable(g.html));
        auto border = [](const QString &html) {
            QTextDocument d;
            d.setHtml(html);
            auto *t = qobject_cast<QTextTable *>(d.rootFrame()->childFrames().value(0));
            return t ? QStringLiteral("%1 %2").arg(t->format().border()).arg(int(t->format().borderStyle())) : QString();
        };
        QCOMPARE(border(g.html), border(page));
        // a table with no border attribute, and one that stands in a bordered table, still drop what they have anyway
        QVERIFY2(!guardHtml(QStringLiteral("<table style=\"border:none\"><tr><td>a</td></tr></table>")).html.contains(QLatin1String("border:none")), "a default is kept");
        QVERIFY2(!guardHtml(QStringLiteral("<table border=1><tr><td><table style=\"border:none\"><tr><td>a</td></tr></table></td></tr></table>")).html.contains(QLatin1String("border:none")), "a default is kept");
    }

    void aStyleKeepsOnlyWhatIsUsed()
    {
        auto styleOf = [](const QString &style, const QString &open = QStringLiteral("<span")) {
            const GuardedHtml g = guardHtml(open + QStringLiteral(" style=\"") + style + QStringLiteral("\">x</span>"));
            const qsizetype at = g.html.indexOf(QLatin1String("style=\""));
            return at < 0 ? QString() : g.html.mid(at + 7, g.html.indexOf(QLatin1Char('"'), at + 7) - at - 7);
        };
        QCOMPARE(styleOf(QStringLiteral("color:red;mso-number-format:General;font-size:11pt;behavior:url(x.htc)")), QStringLiteral("color:red;font-size:11pt"));
        QCOMPARE(styleOf(QStringLiteral("COLOR : Red !important ; Background-Color:#FF0")), QStringLiteral("color:Red;background-color:#FF0"));
        QCOMPARE(styleOf(QStringLiteral("background:url(http://x/y.png) red;color:blue")), QStringLiteral("color:blue"));
        QCOMPARE(styleOf(QStringLiteral("font-family:&quot;Times New Roman&quot;, serif")), QStringLiteral("font-family:'Times New Roman', serif"));
        QCOMPARE(styleOf(QStringLiteral("width:expression(alert(1));color:blue")), QStringLiteral("color:blue"));
        // (what a part has without being told is not said again: the parser takes time for each word)
        QCOMPARE(styleOf(QStringLiteral("border:none;font-weight:400;font-style:normal;text-decoration:none;text-align:general;color:red")), QStringLiteral("color:red"));
        QCOMPARE(styleOf(QStringLiteral("font-weight:normal"), QStringLiteral("<b><span")), QStringLiteral("font-weight:normal"));   // (inside bold it says something)
        QCOMPARE(styleOf(QStringLiteral("border:none"), QStringLiteral("<table border=1><tr><td")), QStringLiteral("border:none"));
        // the declarations and the characters of one style are bounded
        QString many;
        for (int i = 0; i < 3 * kMostStyleDeclarations; ++i) many += QStringLiteral("margin-top:%1px;").arg(i);
        QCOMPARE(styleOf(many).count(QLatin1Char(';')), kMostStyleDeclarations - 1);
        QVERIFY(styleOf(QStringLiteral("color:red;") + QString(kMostStyleChars, QLatin1Char(' ')) + QStringLiteral("margin:1px")) == QStringLiteral("color:red"));
        // and so are the styles of a page: the first ones are kept, the rest are left out, and the count says how many
        HtmlLimits few;
        few.styles = 5;
        const GuardedHtml g = guardHtml(repeatedText(QStringLiteral("<span style=\"color:red\">x</span>"), 12), few);
        QCOMPARE(g.counts.styles, qint64(5));
        QCOMPARE(g.counts.stylesLeftOut, 7);
        QCOMPARE(g.html.count(QLatin1String("style=")), 5);
        HtmlLimits short1;
        short1.styleChars = 40;
        const GuardedHtml h = guardHtml(repeatedText(QStringLiteral("<span style=\"color:red;font-size:11pt\">x</span>"), 4), short1);
        QCOMPARE(h.counts.styles, qint64(1));   // (24 characters fit in 40, and 24 more do not)
        QCOMPARE(h.counts.stylesLeftOut, 3);
    }

    void aPageNestedPastTheLimitIsFlattenedAndKeepsItsWords()
    {
        const int deep = kMostHtmlNesting + 500;
        for (const QString &open : {QStringLiteral("<div>"), QStringLiteral("<blockquote>"), QStringLiteral("<span>"), QStringLiteral("<b>"), QStringLiteral("<ul><li>"), QStringLiteral("<p><div>")}) {
            const QString page = repeatedText(open, deep, QString(), QStringLiteral("the words"));
            const GuardedHtml g = guardHtml(page);
            QVERIFY2(g.refusal == HtmlRefusal::None, qPrintable(open));
            QVERIFY2(g.counts.deepest <= kMostHtmlNesting, qPrintable(open));
            QVERIFY2(g.counts.flattened > 0, qPrintable(open));
            QVERIFY2(lookOf(g.html).text.contains(QLatin1String("the words")), qPrintable(open));
        }
        // parts left open are counted as they are: a page of thousands of unclosed ones (past what is held open at once) is flat, and keeps its words
        const GuardedHtml open = guardHtml(repeatedText(QStringLiteral("<i>w"), 3 * kMostHtmlOpen));
        QCOMPARE(open.refusal, HtmlRefusal::None);
        QVERIFY(open.counts.deepest <= kMostHtmlNesting);
        QCOMPARE(open.counts.mostOpen, kMostHtmlOpen);   // (the page's parts are held open up to the limit and no more: the memory of the guard is its input's)
        QCOMPARE(lookOf(open.html).text.size(), 3 * kMostHtmlOpen);
        // tables nested past the limit become their words
        QString tables;
        for (int i = 0; i < kMostHtmlTableDepth + 7; ++i) tables += QStringLiteral("<table><tr><td>level%1 ").arg(i);
        const GuardedHtml t = guardHtml(tables);
        QCOMPARE(t.refusal, HtmlRefusal::None);
        QCOMPARE(t.counts.tables, kMostHtmlTableDepth);
        QCOMPARE(t.html.count(QLatin1String("<table")), kMostHtmlTableDepth);
        const QString text = lookOf(t.html).text;
        for (int i = 0; i < kMostHtmlTableDepth + 7; ++i) QVERIFY2(text.contains(QStringLiteral("level%1").arg(i)), qPrintable(QString::number(i)));
    }

    // The guard's own work: one pass, whatever the page holds. The count is characters read and parts closed.
    void theGuardWorksInTimeThatGrowsWithThePageAndNoMore_data()
    {
        QTest::addColumn<QString>("unit");
        QTest::addColumn<QString>("before");
        QTest::newRow("unclosed bold") << QStringLiteral("<b>x") << QString();
        QTest::newRow("stray end tags") << QStringLiteral("</b></td></tr></table></ul>") << QStringLiteral("<table><tr><td><ul><li><b>");
        QTest::newRow("end tags for an open part far down") << QStringLiteral("</i><u>") << QStringLiteral("<i>");
        QTest::newRow("cells left open") << QStringLiteral("<td>a") << QStringLiteral("<table><tr>");
        QTest::newRow("rows left open") << QStringLiteral("<tr><td>a<td>b") << QStringLiteral("<table>");
        QTest::newRow("items left open") << QStringLiteral("<li>a") << QStringLiteral("<ul>");
        QTest::newRow("tables left open") << QStringLiteral("<table><tr><td>") << QString();
        QTest::newRow("a part closed by one far above it") << QStringLiteral("<p>a<div>") << QStringLiteral("<table><tr><td>");
        QTest::newRow("less-than signs") << QStringLiteral("< <<< </ <! <?") << QString();
        QTest::newRow("long names and attributes") << QStringLiteral("<aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa a=b c=\"d\" e f=g>") << QString();
        QTest::newRow("quotes that never end") << QStringLiteral("<div a=\"") << QString();
        QTest::newRow("comments that never end") << QStringLiteral("<!-- <b>") << QString();
        QTest::newRow("a style that never ends") << QStringLiteral("<style>x") << QString();
        QTest::newRow("scripts") << QStringLiteral("<script>a</script><style>b</style>") << QString();
        QTest::newRow("long styles") << QStringLiteral("<span style=\"color:red;margin:1px;padding:2px;font-size:9pt;border:1px solid red\">x</span>") << QString();
        QTest::newRow("spans") << QStringLiteral("<tr><td colspan=999 rowspan=999>a") << QStringLiteral("<table>");
        QTest::newRow("pictures") << QStringLiteral("<p><img src=\"data:image/png;base64,iVBORw0KGgo=\">") << QString();
        QTest::newRow("preformatted lines") << QStringLiteral("a\n") << QStringLiteral("<pre>");
    }
    // fails when off: no (it holds the guard to one pass; a pass that went over the page again for each part would fail it, as the version that looked up the stack for each end tag did when it was tried by hand)
    void theGuardWorksInTimeThatGrowsWithThePageAndNoMore()
    {
        QFETCH(QString, unit);
        QFETCH(QString, before);
        for (const int times : {2000, 16000, 120000}) {
            const QString page = repeatedText(unit, times, before);
            HtmlLimits wide;   // (the limits stop a page early: they are set out of the way, so that the work is the guard's whole)
            wide.parts = wide.cells = wide.rows = wide.pictures = 1 << 30;
            wide.grid = Q_INT64_C(1) << 40;
            const GuardedHtml g = guardHtml(page, wide);
            QVERIFY2(g.counts.work <= 3 * qint64(page.size()) + 100, qPrintable(QStringLiteral("%1 times: work %2 for %3 characters").arg(times).arg(g.counts.work).arg(page.size())));
            QVERIFY(g.counts.work >= qint64(page.size()) / 2);
        }
    }

    void theLimitsAreKept_data()
    {
        QTest::addColumn<QString>("limit");
        QTest::addColumn<int>("refusal");
        QTest::newRow("bytes") << QStringLiteral("bytes") << int(HtmlRefusal::TooLarge);
        QTest::newRow("words") << QStringLiteral("text") << int(HtmlRefusal::TooLarge);
        QTest::newRow("parts") << QStringLiteral("parts") << int(HtmlRefusal::TooManyParts);
        QTest::newRow("cells") << QStringLiteral("cells") << int(HtmlRefusal::TooManyCells);
        QTest::newRow("rows") << QStringLiteral("rows") << int(HtmlRefusal::TooManyCells);
        QTest::newRow("grid") << QStringLiteral("grid") << int(HtmlRefusal::TooManyCells);
        QTest::newRow("pictures") << QStringLiteral("pictures") << int(HtmlRefusal::TooManyParts);
    }
    // fails when off: yes, each (the check of that limit taken out of htmlguard.cpp and the test run again)
    void theLimitsAreKept()
    {
        QFETCH(QString, limit);
        QFETCH(int, refusal);
        // (each at its limit passes and one more is refused: with the limit turned down to 40 here, and for the ones that are cheap, at the constant itself)
        auto page = [&](int n) {
            if (limit == QLatin1String("bytes")) return QString(n, QLatin1Char('a'));
            if (limit == QLatin1String("text")) return QString(n, QLatin1Char('a'));
            if (limit == QLatin1String("parts")) return repeatedText(QStringLiteral("<b>x</b>"), n);
            if (limit == QLatin1String("cells")) return repeatedText(QStringLiteral("<td>"), n, QStringLiteral("<table><tr>"));
            if (limit == QLatin1String("rows")) return repeatedText(QStringLiteral("<tr>"), n, QStringLiteral("<table>"));
            if (limit == QLatin1String("grid")) return repeatedText(QStringLiteral("<tr><td>a<td>b<td>c<td>d"), n, QStringLiteral("<table>"));
            return repeatedText(QStringLiteral("<p><img src=\"data:image/png;base64,iVBORw0KGgo=\">"), n);
        };
        auto limits = [&](int n) {
            HtmlLimits l;
            if (limit == QLatin1String("bytes")) l.bytes = n;
            else if (limit == QLatin1String("text")) l.text = n;
            else if (limit == QLatin1String("parts")) l.parts = n;
            else if (limit == QLatin1String("cells")) l.cells = n;
            else if (limit == QLatin1String("rows")) l.rows = n;
            else if (limit == QLatin1String("grid")) l.grid = n * 4;   // (four cells to a row, in the rows)
            else l.pictures = n;
            return l;
        };
        const int n = 40;
        QCOMPARE(int(guardHtml(page(n), limits(n)).refusal), int(HtmlRefusal::None));
        QCOMPARE(int(guardHtml(page(n + 1), limits(n)).refusal), refusal);
        // and the constants themselves, for the limits a page can reach cheaply
        HtmlLimits d;
        const qint64 most = limit == QLatin1String("bytes") ? d.bytes : limit == QLatin1String("text") ? d.text : limit == QLatin1String("parts") ? d.parts : limit == QLatin1String("cells") ? d.cells
            : limit == QLatin1String("rows") ? d.rows : d.pictures;
        if (limit == QLatin1String("bytes") || limit == QLatin1String("text") || limit == QLatin1String("grid")) return;
        QCOMPARE(int(guardHtml(page(int(most)), d).refusal), int(HtmlRefusal::None));
        QCOMPARE(int(guardHtml(page(int(most) + 1), d).refusal), refusal);
    }
    void theLimitOfBytesIsTheConstant()
    {
        QCOMPARE(int(guardHtml(QByteArray(int(kMostHtmlBytes) + 1, 'a')).refusal), int(HtmlRefusal::TooLarge));
        QCOMPARE(int(guardHtml(QString(int(kMostHtmlBytes) + 1, QLatin1Char('a'))).refusal), int(HtmlRefusal::TooLarge));
        // (the words a page may hold are the constant, as one paragraph)
        const QString words = QString(int(kMostHtmlText), QLatin1Char('a'));
        QCOMPARE(int(guardHtml(words).refusal), int(HtmlRefusal::None));
        QCOMPARE(int(guardHtml(words + QLatin1Char('b')).refusal), int(HtmlRefusal::TooLarge));
    }

    void aCellSpansNoMoreThanTheTableHas()
    {
        // columns: no more than the widest row has
        QString g = guardHtml(QStringLiteral("<table><tr><td colspan=2000000000>a</td><td>b</td></tr><tr><td>c</td><td>d</td><td>e</td></tr></table>")).html;
        QVERIFY2(g.contains(QLatin1String("colspan=\"000003\"")), qPrintable(g));
        // rows: no more than the rows left in the table
        g = guardHtml(QStringLiteral("<table><tr><td rowspan=1000>a</td><td>b</td></tr><tr><td rowspan=2>c</td><td>d</td></tr><tr><td>e</td></tr></table>")).html;
        QVERIFY2(g.contains(QLatin1String("rowspan=\"000003\"")), qPrintable(g));
        QVERIFY2(g.contains(QLatin1String("rowspan=\"000002\"")), qPrintable(g));
        // a span is no more than the table has (here, a row of 2,001 cells)
        g = guardHtml(repeatedText(QStringLiteral("<tr><td>x"), 3, QStringLiteral("<table><tr><td colspan=5000>a</td>") + repeatedText(QStringLiteral("<td>b"), 2000), QString())).html;
        QVERIFY2(g.contains(QStringLiteral("colspan=\"002001\"")), qPrintable(g.left(300)));
        // a span of more than 999 is kept as it is when the table is that tall (cut to 999, the cells of the rows after it would stand a column over)
        g = guardHtml(QStringLiteral("<table><tr><td rowspan=2500>a</td><td>b</td></tr>") + repeatedText(QStringLiteral("<tr><td>x</td></tr>"), 2999, QString(), QStringLiteral("</table>"))).html;
        QVERIFY2(g.contains(QStringLiteral("rowspan=\"002500\"")), qPrintable(g.left(300)));
        // the parser reads the clamped spans as spans
        QTextDocument d;
        d.setHtml(guardHtml(QStringLiteral("<table><tr><td colspan=2000000000>a</td><td>b</td></tr><tr><td>c</td><td>d</td><td>e</td></tr></table>")).html);
        auto *table = qobject_cast<QTextTable *>(d.rootFrame()->childFrames().value(0));
        QVERIFY(table);
        QCOMPARE(table->columns(), 4);   // (a cell of three, and one: the cell spans the three that the widest row has)
        QCOMPARE(table->cellAt(0, 0).columnSpan(), 3);
    }
    // Every cell of a table, in its row and column, as the parser reads it (the text of the cell at each place, and what the cell spans).
    static QStringList tableCells(const QString &page, bool guard)
    {
        QTextDocument d;
        d.setUndoRedoEnabled(false);
        d.setHtml(guard ? guardHtml(page).html : page);
        QStringList cells;
        auto *table = qobject_cast<QTextTable *>(d.rootFrame()->childFrames().value(0));
        if (!table) return cells;
        for (int r = 0; r < table->rows(); ++r) {
            for (int c = 0; c < table->columns(); ++c) {
                const QTextTableCell cell = table->cellAt(r, c);
                if (cell.row() != r || cell.column() != c) continue;
                QTextCursor cur = cell.firstCursorPosition();
                cur.setPosition(cell.lastCursorPosition().position(), QTextCursor::KeepAnchor);
                cells << QStringLiteral("%1,%2 %3x%4 %5").arg(r).arg(c).arg(cell.rowSpan()).arg(cell.columnSpan()).arg(cur.selectedText());
            }
        }
        return cells;
    }
    // fails when off: yes (with the old cut-off at 3,000 rows put back, the cells of the second half stand a column to the left)
    void aTallTableWithRowSpansKeepsEveryCellInItsColumn()
    {
        for (const int groups : {1750, 12000}) {   // 3,500 rows, and 24,000 rows
            QString page = QStringLiteral("<table border=1>");
            for (int i = 0; i < groups; ++i) page += QStringLiteral("<tr><td rowspan=2>g%1</td><td>a%1</td></tr><tr><td>b%1</td></tr>").arg(i);
            page += QStringLiteral("</table>");
            const GuardedHtml g = guardHtml(page);
            QCOMPARE(int(g.refusal), int(HtmlRefusal::None));
            QCOMPARE(g.counts.spanCells, groups);
            const QStringList plain = tableCells(page, false), guarded = tableCells(page, true);
            QCOMPARE(plain.size(), groups * 3);
            QCOMPARE(guarded, plain);
            QCOMPARE(guarded.value(3 * (groups - 1)), QStringLiteral("%1,0 2x1 g%2").arg(2 * (groups - 1)).arg(groups - 1));
            QCOMPARE(guarded.value(3 * (groups - 1) + 2), QStringLiteral("%1,1 1x1 b%2").arg(2 * (groups - 1) + 1).arg(groups - 1));
        }
        // a cell that spans more rows than the old limit of 999 reaches the last of them
        QString tall = QStringLiteral("<table><tr><td rowspan=2500>a</td><td>b</td></tr>");
        for (int i = 1; i < 2500; ++i) tall += QStringLiteral("<tr><td>x%1</td></tr>").arg(i);
        tall += QStringLiteral("</table>");
        QCOMPARE(tableCells(tall, true), tableCells(tall, false));
        QVERIFY(tableCells(tall, true).contains(QStringLiteral("0,0 2500x1 a")));
    }

    // An opened page keeps a picture beside it and no file outside its folder, by any path (the folder is the only one a kept path is read against); a pasted page keeps no path at all.
    // fails when off: yes (the check of the path taken out of htmlguard.cpp: the file outside is read; and with the pasted-page rule off, the relative sources stay)
    void anOpenedPageReadsPicturesOnlyInsideItsFolder()
    {
        QImage image(6, 4, QImage::Format_RGB32);
        image.fill(QColor(200, 30, 60));
        QByteArray png;
        {
            QBuffer b(&png);
            QVERIFY(b.open(QIODevice::WriteOnly));
            QVERIFY(image.save(&b, "PNG"));
        }
        QTemporaryDir root;
        QVERIFY(root.isValid());
        QVERIFY(QDir(root.path()).mkpath(QStringLiteral("site/pages")));
        auto put = [&](const QString &rel) {
            QFile f(root.filePath(rel));
            QVERIFY(f.open(QIODevice::WriteOnly));
            f.write(png);
        };
        put(QStringLiteral("secret.png"));
        put(QStringLiteral("site/pages/beside.png"));
        put(QStringLiteral("site/up.png"));
        const QString folder = root.filePath(QStringLiteral("site/pages"));
        const QString outside = root.filePath(QStringLiteral("secret.png"));
        auto drawings = [&](const QStringList &sources, const QString &base) {
            QString page = QStringLiteral("<html><body><p>");
            for (const QString &src : sources) page += QStringLiteral("<img src=\"%1\"> ").arg(src);
            page += QStringLiteral("</p></body></html>");
            Document d;
            QString err;
            if (!readHtml(page.toUtf8(), &d, &err, base)) return -1;
            int n = 0;
            for (const Block &b : d.body)
                if (!b.isRaw)
                    for (const Inline &in : b.para.content) n += in.kind == Inline::RunAtom && in.tag == QLatin1String("drawing");
            return n;
        };
        QCOMPARE(drawings({QStringLiteral("beside.png")}, folder), 1);
        // (a path that goes up out of the folder, an absolute path, and a file: address: none is read, though each file exists)
        QCOMPARE(drawings({QStringLiteral("../up.png"), QStringLiteral("../../secret.png"), outside, QStringLiteral("file://") + outside, QUrl::fromLocalFile(outside).toString(), QStringLiteral("%2e%2e/up.png")}, folder), 0);
        QCOMPARE(drawings({QStringLiteral("beside.png"), QStringLiteral("../up.png"), outside}, folder), 1);
        // a pasted page (no folder of its own): no path is kept, whatever it names
        QCOMPARE(drawings({QStringLiteral("beside.png"), QStringLiteral("./beside.png")}, QString()), 0);
        QCOMPARE(drawings({QStringLiteral("data:image/png;base64,") + QString::fromLatin1(png.toBase64()), QStringLiteral("beside.png")}, QString()), 1);
        const GuardedHtml pasted = guardHtml(QStringLiteral("<p>x <img src=\"beside.png\"> <img src=\"data:image/png;base64,") + QString::fromLatin1(png.toBase64()) + QStringLiteral("\"></p>"));
        QCOMPARE(pasted.counts.pictures, qint64(1));
        QCOMPARE(pasted.html.count(QLatin1String("beside.png")), 0);
        // (a link to a file in the folder that is a symbolic link to a file outside: the reader's own check of where the file really is stops it, where the system can make one)
        if (QFile::link(outside, QDir(folder).filePath(QStringLiteral("link.png")))) {
            QCOMPARE(drawings({QStringLiteral("link.png")}, folder), 0);
        }
    }

    // A cell's spans are never cut to a number that moves the cells after it: a page the budget cannot hold is refused.
    // fails when off: yes (the checks of the span budget taken out of htmlguard.cpp)
    void theSpansOfAPageAreHeldToABudgetAndRefuseTheWholePage()
    {
        const QString cells = repeatedText(QStringLiteral("<tr><td colspan=2>a</td><td>b</td></tr>"), 10, QStringLiteral("<table>"), QStringLiteral("</table>"));
        HtmlLimits few;
        few.spanCells = 9;
        QCOMPARE(int(guardHtml(cells, few).refusal), int(HtmlRefusal::TooManyCells));
        few.spanCells = 10;
        const GuardedHtml g = guardHtml(cells, few);
        QCOMPARE(int(g.refusal), int(HtmlRefusal::None));
        QCOMPARE(g.counts.spanCells, 10);
        QCOMPARE(g.html.count(QLatin1String("colspan=\"000002\"")), 10);
        HtmlLimits covers;
        covers.spanCovered = 9;   // (each of these covers one cell)
        QCOMPARE(int(guardHtml(cells, covers).refusal), int(HtmlRefusal::TooManyCells));
        covers.spanCovered = 10;
        QCOMPARE(int(guardHtml(cells, covers).refusal), int(HtmlRefusal::None));
        // the constants: a page of cells that span, up to the limit, is read whole; one more is refused
        const QString many = repeatedText(QStringLiteral("<tr><td colspan=2>a</td><td>b</td></tr>"), kMostHtmlSpanCells, QStringLiteral("<table>"), QStringLiteral("</table>"));
        QCOMPARE(int(guardHtml(many).refusal), int(HtmlRefusal::None));
        QCOMPARE(int(guardHtml(many + QStringLiteral("<table><tr><td colspan=2>a</td><td>b</td></tr></table>")).refusal), int(HtmlRefusal::TooManyCells));
        // a calendar of 25,000 merged cells, and a sheet of 50,000 two-by-two merges, are read whole
        const GuardedHtml calendar = guardHtml(repeatedText(QStringLiteral("<tr>") + repeatedText(QStringLiteral("<td colspan=2>d</td>"), 25) + QStringLiteral("</tr>"), 1000, QStringLiteral("<table>"), QStringLiteral("</table>")));
        QCOMPARE(int(calendar.refusal), int(HtmlRefusal::None));
        QCOMPARE(calendar.counts.spanCells, 25000);
        QString merges = QStringLiteral("<table>");
        for (int r = 0; r < 200; ++r) merges += QStringLiteral("<tr>") + repeatedText(QStringLiteral("<td rowspan=2 colspan=2>m</td>"), 250) + QStringLiteral("</tr><tr></tr>");
        merges += QStringLiteral("</table>");
        const GuardedHtml sheet = guardHtml(merges);
        QCOMPARE(int(sheet.refusal), int(HtmlRefusal::None));
        QCOMPARE(sheet.counts.spanCells, 50000);
        QCOMPARE(sheet.counts.spanCovered, qint64(150000));
        // spans that pile up (each row's cell spans all the rows below it) cover more cells than the budget holds
        const GuardedHtml piled = guardHtml(repeatedText(QStringLiteral("<tr><td rowspan=1000>a</td><td>b</td></tr>"), 1000, QStringLiteral("<table>"), QStringLiteral("</table>")));
        QCOMPARE(int(piled.refusal), int(HtmlRefusal::TooManyCells));
        QVERIFY(piled.html.isEmpty());
        // columns: the grid of a table is its rows times its widest row, counted with the spans
        HtmlLimits l;
        const GuardedHtml wide = guardHtml(QStringLiteral("<table><tr><td colspan=100>a</td></tr>") + repeatedText(QStringLiteral("<tr><td>x</td></tr>"), 50, QString(), QStringLiteral("</table>")) + QString(), l);
        QCOMPARE(wide.counts.rows, qint64(51));
        QCOMPARE(wide.counts.grid, qint64(51));   // (a span is no more than the widest row, which is one cell)
        const GuardedHtml real = guardHtml(QStringLiteral("<table><tr>") + repeatedText(QStringLiteral("<td>a"), 30) + QStringLiteral("</tr>") + repeatedText(QStringLiteral("<tr><td colspan=30>x</td></tr>"), 20) + QStringLiteral("</table>"));
        QCOMPARE(real.counts.grid, qint64(21 * 30));
    }

    void aLongListIsWrittenAsSeveralThatGoOn()
    {
        const int items = 2 * kMostHtmlListItems + 50;
        for (const bool ordered : {true, false}) {
            const QString tag = ordered ? QStringLiteral("ol") : QStringLiteral("ul");
            QString page = QStringLiteral("<%1>").arg(tag);
            for (int i = 0; i < items; ++i) page += QStringLiteral("<li>item%1</li>").arg(i);
            page += QStringLiteral("</%1><p>after</p>").arg(tag);
            const GuardedHtml g = guardHtml(page);
            QCOMPARE(g.counts.listSplits, 2);
            QCOMPARE(g.html.count(QStringLiteral("<%1").arg(tag)), 3);
            if (ordered) {
                QVERIFY(g.html.contains(QStringLiteral("<ol start=\"%1\">").arg(kMostHtmlListItems + 1)));
                QVERIFY(g.html.contains(QStringLiteral("<ol start=\"%1\">").arg(2 * kMostHtmlListItems + 1)));
            }
            QTextDocument d;
            d.setHtml(g.html);
            int count = 0;
            for (QTextBlock b = d.begin(); b.isValid(); b = b.next()) {
                if (!b.textList()) continue;
                QCOMPARE(b.text(), QStringLiteral("item%1").arg(count));
                if (ordered) QCOMPARE(b.textList()->itemNumber(b) + b.textList()->format().start(), count + 1);
                ++count;
            }
            QCOMPARE(count, items);
        }
        // a list of the limit's size is one list
        QCOMPARE(guardHtml(repeatedText(QStringLiteral("<li>x"), kMostHtmlListItems, QStringLiteral("<ul>"))).counts.listSplits, 0);
        QCOMPARE(guardHtml(repeatedText(QStringLiteral("<li>x"), kMostHtmlListItems + 1, QStringLiteral("<ul>"))).counts.listSplits, 1);
    }

    void preformattedTextIsABlockForEachLineAndKeepsItsSpaces()
    {
        const QString page = QStringLiteral("<pre>\nfirst\n    indented &amp; <b>bold\n</b>spaced\r\n\nlast  </pre>");
        const GuardedHtml g = guardHtml(page);
        QVERIFY(!g.html.contains(QLatin1String("<pre")));
        QTextDocument d;
        d.setHtml(g.html);
        const QStringList lines = d.toPlainText().split(QLatin1Char('\n'));
        QCOMPARE(lines, (QStringList{QStringLiteral("first"), QStringLiteral("    indented & bold"), QStringLiteral("spaced"), QStringLiteral(" "), QStringLiteral("last  ")}));
        // (a line with a part open in it is cut by a line break, the rest by a block each)
        QCOMPARE(d.blockCount(), 4);
        QTextCursor c(&d);
        c.setPosition(d.toPlainText().indexOf(QLatin1String("bold")) + 1);
        QVERIFY(c.charFormat().fontWeight() >= QFont::Bold);
        // every line is a part, so that a page of many lines is held to the limit of parts
        HtmlLimits few;
        few.parts = 30;
        QCOMPARE(int(guardHtml(repeatedText(QStringLiteral("line\n"), 100, QStringLiteral("<pre>")), few).refusal), int(HtmlRefusal::TooManyParts));
        QCOMPARE(int(guardHtml(repeatedText(QStringLiteral("line\n"), 20, QStringLiteral("<pre>")), few).refusal), int(HtmlRefusal::None));
    }

    void wordsAndMarkupCharactersAreWrittenSoThePageReadsTheSame()
    {
        for (const char *page : {"AT&T and &bogus; and &#65;&#x42; and &amp; and a &lt; b &gt; c", "3 > 2 and x &lt; y and <b>bold</b>", "tab\tand\nnewlines   and    runs", "&nbsp;&nbsp;two nbsp", "<p title=\"a &amp; b &quot;q&quot; &lt;x&gt;\">attr</p>", "<a href=\"a?b=1&c=2&amp;d=3\">link</a>"})
            sameLook(QString::fromLatin1(page), page);
        // a character the page cannot hold is not written
        const QString g = guardHtml(QString::fromLatin1("a\x01\x02" "b<p>c\x1f</p>")).html;
        QVERIFY2(!g.contains(QChar(1)) && !g.contains(QChar(2)) && !g.contains(QChar(0x1f)), qPrintable(g));
        // a "<" that starts no part is a word (the page's parser takes "< 2 and 3 >" for a part)
        const GuardedHtml lt = guardHtml(QStringLiteral("1 < 2 and 3 > 2 and <3"));
        QCOMPARE(lt.html, QStringLiteral("1 &lt; 2 and 3 &gt; 2 and &lt;3"));
        QCOMPARE(lookOf(lt.html).text, QStringLiteral("1 < 2 and 3 > 2 and <3"));
        // an entity of any length is not kept, but is an ampersand
        QVERIFY(guardHtml(QStringLiteral("&aaaaaaaaaaaaaaaaaaaa;")).html.startsWith(QLatin1String("&amp;aaaa")));
    }

    // ---- ordinary pages are accepted, with their look (each against what the page's parser makes of the page as it came)
    // (a copy of cells from a spreadsheet program: a style on every cell and every row; the price list's is a shorter one)
    static QString spreadsheetPage(int rows, int cols, bool shortStyle = false)
    {
        const QString style = shortStyle ? QStringLiteral("font-size:11pt;font-family:Arial,sans-serif;border:none;mso-ignore:padding;color:black;background:#%1")
                                         : QStringLiteral("font-size:11.0pt;font-family:Calibri,sans-serif;vertical-align:bottom;border:none;mso-ignore:padding;color:black;font-weight:400;font-style:normal;text-decoration:none;text-align:general;white-space:nowrap;background:#%1");
        QString h = QStringLiteral("<html><head><meta charset=utf-8><style>td{mso-number-format:General}</style></head><body><!--StartFragment--><table border=0 cellpadding=0 cellspacing=0 style=\"border-collapse:collapse\"><col width=64 span=%1>").arg(cols);
        h.reserve(rows * cols * 330);
        for (int r = 0; r < rows; ++r) {
            h += QStringLiteral("<tr height=20 style=\"height:15.0pt\">");
            for (int c = 0; c < cols; ++c)
                h += QStringLiteral("<td class=xl65 style=\"") + style.arg((r + c) % 7 == 0 ? QStringLiteral("FFFF00") : QStringLiteral("FFFFFF")) + QStringLiteral("\">") + (c % 3 ? QString::number(r * 7 + c) + QStringLiteral(".25") : QStringLiteral("Item %1").arg(r)) + QStringLiteral("</td>");
            h += QStringLiteral("</tr>");
        }
        return h + QStringLiteral("</table><!--EndFragment--></body></html>");
    }
    // fails when off: yes (the guard of main's design, which refused it for its size: the sizes here are the ones that were refused)
    void aSpreadsheetCopiedAsAStyledTableIsAccepted_data()
    {
        QTest::addColumn<int>("rows");
        QTest::addColumn<int>("cols");
        QTest::addColumn<bool>("shortStyle");
        QTest::newRow("5,000 rows of 20 cells") << 5000 << 20 << false;
        QTest::newRow("a price list of 20,000 rows of 8 cells") << 20000 << 8 << true;
    }
    void aSpreadsheetCopiedAsAStyledTableIsAccepted()
    {
        QFETCH(int, rows);
        QFETCH(int, cols);
        QFETCH(bool, shortStyle);
        const QString page = spreadsheetPage(rows, cols, shortStyle);
        QVERIFY(page.size() > 10 * 1024 * 1024);
        QVERIFY(page.size() < kMostHtmlBytes);
        const GuardedHtml g = guardHtml(page);
        QCOMPARE(int(g.refusal), int(HtmlRefusal::None));
        QCOMPARE(g.counts.cells, qint64(rows) * cols);
        QCOMPARE(g.counts.rows, qint64(rows));
        QCOMPARE(g.counts.stylesLeftOut, 0);
        QCOMPARE(g.counts.styles, qint64(rows) * cols + rows + 1);   // (one for each cell, one for each row, and the table's)
        QVERIFY(g.html.size() < page.size());
        // what is kept: the cell's text, its fill, its font, and its size; what is left out: the class, the default says, and the program's own properties
        QVERIFY(g.html.contains(QLatin1String("background:#FFFF00")));
        QVERIFY(g.html.contains(shortStyle ? QLatin1String("font-family:Arial,sans-serif") : QLatin1String("font-family:Calibri,sans-serif")));
        QVERIFY(g.html.contains(shortStyle ? QLatin1String("font-size:11pt") : QLatin1String("font-size:11.0pt")));
        QVERIFY(g.html.contains(QStringLiteral("Item %1").arg(rows - 1)));
        QVERIFY(g.html.contains(QLatin1String("<!--StartFragment--><table")) && g.html.contains(QLatin1String("</table><!--EndFragment-->")));
        for (const char *gone : {"mso-", "class=", "font-weight:400", "text-decoration:none", "border:none", "<col", "<style"})
            QVERIFY2(!g.html.contains(QLatin1String(gone)), gone);
    }
    // fails when off: no (the look of the same page, smaller)
    void aStyledSpreadsheetKeepsItsLookInTheParser()
    {
        sameLook(spreadsheetPage(120, 20), "120 rows of 20");
    }

    static QString articlePage(int sections)
    {
        QString h = QStringLiteral("<html><head><title>x</title></head><body><article>");
        for (int p = 0; p < sections; ++p) {
            h += QStringLiteral("<h2>Section %1</h2>").arg(p);
            for (int k = 0; k < 45; ++k) h += QStringLiteral("<p>Lorem <b>ipsum</b> dolor sit <i>amet</i>, <a href=\"https://example.com/%1/%2\">consectetur</a> adipiscing &amp; elit.</p>").arg(p).arg(k);
            h += QStringLiteral("<ul>") + repeatedText(QStringLiteral("<li>item</li>"), 8) + QStringLiteral("</ul>");
        }
        return h + QStringLiteral("</article></body></html>");
    }
    static QString browserPage(int blocks)
    {
        return repeatedText(QStringLiteral("<div class=\"row\"><p><span style=\"color:#333;font-size:14px\">words of the page</span> <a href=\"/x\"><span>link</span></a></p></div>"), blocks,
                            QStringLiteral("<html><head><style>.a{color:red}</style></head><body>") + repeatedText(QStringLiteral("<div class=c>"), 40), repeatedText(QStringLiteral("</div>"), 40) + QStringLiteral("</body></html>"));
    }
    static QString quotedEmail(int levels)
    {
        QString h = QStringLiteral("<html><body>");
        for (int lv = 0; lv < levels; ++lv) h += QStringLiteral("<div>On Monday someone wrote:<br>Reply at level %1 with <b>bold</b>.</div><blockquote style=\"margin:0 0 0 .8ex;border-left:1px #ccc solid;padding-left:1ex\">").arg(lv);
        return h + QStringLiteral("<p>original</p>") + repeatedText(QStringLiteral("</blockquote>"), levels) + QStringLiteral("</body></html>");
    }
    static QString wikiPage(int paragraphs)
    {
        QString h = QStringLiteral("<html><body><h1>Wiki</h1>");
        for (int k = 0; k < paragraphs; ++k) {
            for (int j = 0; j < 5; ++j) h += QStringLiteral("<a href=\"/wiki/Page_%1_%2\" title=\"t\">Link %2</a> ").arg(k).arg(j);
            if (k % 3 == 0 && k < 900) h += QStringLiteral("<img src=\"data:image/png;base64,iVBORw0KGgo=\" width=100 height=80> ");
            h += QStringLiteral("<p>trailing words.</p>");
        }
        return h + QStringLiteral("</body></html>");
    }
    static QString calendarPage(int months)
    {
        QString h = QStringLiteral("<html><body>");
        for (int m = 0; m < months; ++m) {
            h += QStringLiteral("<h3>Month %1</h3><table border=1><tr><th>S<th>M<th>T<th>W<th>T<th>F<th>S</tr>").arg(m);
            for (int r = 0, d = 1; r < 5; ++r) {
                h += QStringLiteral("<tr>");
                for (int c = 0; c < 7; ++c) h += QStringLiteral("<td align=right>%1</td>").arg(d++);
                h += QStringLiteral("</tr>");
            }
            h += QStringLiteral("</table>");
        }
        return h + QStringLiteral("</body></html>");
    }
    void ordinaryPagesAreAcceptedAtFullSize()
    {
        GuardedHtml g = guardHtml(articlePage(200));   // (a 200-page article)
        QCOMPARE(int(g.refusal), int(HtmlRefusal::None));
        QVERIFY(g.counts.parts > 30000);
        QCOMPARE(g.counts.listSplits, 0);
        g = guardHtml(browserPage(3000));   // (a page saved from a browser, 40 deep)
        QCOMPARE(int(g.refusal), int(HtmlRefusal::None));
        QCOMPARE(g.counts.flattened, 0);
        QVERIFY(g.counts.deepest >= 44);
        g = guardHtml(quotedEmail(30));   // (an email with 30 levels of quotes)
        QCOMPARE(int(g.refusal), int(HtmlRefusal::None));
        QCOMPARE(g.counts.flattened, 0);
        QCOMPARE(g.html.count(QLatin1String("<blockquote")), 30);
        g = guardHtml(wikiPage(1000));   // (5,000 links and 300 pictures)
        QCOMPARE(int(g.refusal), int(HtmlRefusal::None));
        QCOMPARE(g.html.count(QLatin1String("<a href=")), 5000);
        QCOMPARE(g.counts.pictures, qint64(300));
        g = guardHtml(calendarPage(600));   // (many small tables)
        QCOMPARE(int(g.refusal), int(HtmlRefusal::None));
        QCOMPARE(g.counts.tables, 600);
        QCOMPARE(g.counts.cells, qint64(600 * 42));
    }
    // fails when off: no (the look of each of these pages, smaller)
    void ordinaryPagesKeepTheirLookInTheParser()
    {
        sameLook(articlePage(3), "an article");
        sameLook(browserPage(40), "a browser page");
        sameLook(quotedEmail(30), "an email");
        sameLook(wikiPage(30), "a wiki page");
        sameLook(calendarPage(6), "a calendar");
        sameLook(QStringLiteral("<ul><ul><ul><li>x</li></ul></ul></ul>"), "an outline");
    }

    // ---- the callers
    void aRefusedPageGivesPlainWordsForAPaste()
    {
        QCOMPARE(htmlPlainText(QStringLiteral("<div><b>one</b> two &amp; <i>three</i></div>")), QStringLiteral("one two & three"));
        const QString refused = repeatedText(QStringLiteral("<b>x</b>"), kMostHtmlParts + 1, QStringLiteral("<div>words"));
        bool wasRefused = false;
        QMimeData withText;
        withText.setHtml(refused);
        withText.setText(QStringLiteral("the text of the page"));
        auto plain = guardedMimeData(&withText, &wasRefused);
        QVERIFY(plain && wasRefused);
        QVERIFY(!plain->hasHtml());
        QCOMPARE(plain->text(), QStringLiteral("the text of the page"));
        QMimeData htmlOnly;
        htmlOnly.setHtml(refused);
        QVERIFY(guardedMimeData(&htmlOnly, &wasRefused)->text().startsWith(QLatin1String("wordsxxxx")));
        QVERIFY(wasRefused);
        QVERIFY(!guardedMimeData(nullptr));
        QMimeData none;
        none.setText(QStringLiteral("text only"));
        QVERIFY(!guardedMimeData(&none));
    }
    // fails when off: yes (a mime that is handed on as it came keeps its script, and its other formats are not lost)
    void aPageThatIsNotRefusedIsHandedOnGuardedWithItsOtherFormats()
    {
        QMimeData page;
        page.setHtml(QStringLiteral("<p onclick=\"bad()\">hello <script>alert(1)</script><b>bold</b></p>"));
        page.setText(QStringLiteral("hello bold"));
        page.setData(QStringLiteral("application/x-test"), "kept");
        page.setData(QStringLiteral("application/x-qrichtext"), "<p onclick=\"bad()\">rich</p><script>x</script>");
        bool refused = true;
        const auto g = guardedMimeData(&page, &refused);
        QVERIFY(g);
        QVERIFY(!refused);
        QCOMPARE(g->html(), QStringLiteral("<p>hello <b>bold</b></p>"));
        QCOMPARE(g->text(), QStringLiteral("hello bold"));
        QCOMPARE(g->data(QStringLiteral("application/x-test")), QByteArray("kept"));
        QCOMPARE(g->data(QStringLiteral("application/x-qrichtext")), QByteArray("<p>rich</p>"));
        QCOMPARE(g->formats(), page.formats());   // (in the order they came)
        // a rich text format that is refused takes the page's html with it
        QMimeData bad;
        bad.setHtml(QStringLiteral("<p>fine</p>"));
        bad.setText(QStringLiteral("fine"));
        bad.setData(QStringLiteral("application/x-qrichtext"), repeatedText(QStringLiteral("<b>x</b>"), kMostHtmlParts + 1).toUtf8());
        const auto p = guardedMimeData(&bad, &refused);
        QVERIFY(refused);
        QVERIFY(!p->hasHtml() && !p->hasFormat(QStringLiteral("application/x-qrichtext")));
        QCOMPARE(p->text(), QStringLiteral("fine"));
    }
    // fails when off: yes (the readers parsed the page as it came)
    void everyReaderOfAPageParsesTheGuardedPage()
    {
        const QByteArray page = "<html><head><style>td{color:red}</style><script>x</script></head><body><table><tr><td>a<td>b<tr><td>c<td>d</table></body></html>";
        const auto tables = readHtmlTables(page);
        QCOMPARE(tables.size(), 1);
        QCOMPARE(tables[0].rows.size(), 2);
        QCOMPARE(tables[0].rows[1], (QStringList{QStringLiteral("c"), QStringLiteral("d")}));
        const auto clip = clipTable(QString::fromUtf8(page), QString());
        QVERIFY(clip);
        QCOMPARE(clip->rows.size(), 2);
        // a page that is too much is refused with the word for it, by each reader
        const QByteArray many = repeatedText(QStringLiteral("<td>"), kMostHtmlCells + 1, QStringLiteral("<table><tr>")).toUtf8();
        QString why;
        QVERIFY(readHtmlTables(many, nullptr, &why).isEmpty());
        QVERIFY2(why.contains(QLatin1String("too many")), qPrintable(why));
        Document d;
        why.clear();
        QVERIFY(!readHtml(many, &d, &why));
        QVERIFY(why.contains(QLatin1String("too many")));
        QVERIFY(!clipTable(QString::fromUtf8(many), QString()));
        why.clear();
        QVERIFY(!readHtml(QByteArray(int(kMostHtmlBytes) + 1, 'a'), &d, &why));
        QVERIFY2(why.contains(QLatin1String("too large")), qPrintable(why));
        // a page nested past the limits is read, flat, with its words
        QString deep;
        for (int i = 0; i < 3 * kMostHtmlNesting; ++i) deep += QStringLiteral("<table><tr><td>");
        deep += QStringLiteral("the deep words");
        QVERIFY(readHtml(deep.toUtf8(), &d, &why));
        QVERIFY(!readHtmlTables(deep.toUtf8(), nullptr, &why).isEmpty());
    }
};

QTEST_MAIN(WmlTests)
#include "tst_wml.moc"
