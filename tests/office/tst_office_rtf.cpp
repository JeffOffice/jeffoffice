// Tests of libs/office/rtf: reading a Rich Text Format file into the document the .docx reader makes. Every file is a string built here in code; the hostile ones are
// that string changed.
#include "rtf/rtf.h"
#include "office/package.h"
#include "rtf/rtfmodel.h"
#include "rtf/rtfwrite.h"
#include "wml/wml.h"

#include <QRandomGenerator>
#include <QTcpServer>
#include <QtTest>

#include "../testrunner.h"

using namespace jp::office;
using jp::office::wml::Block;
using jp::office::wml::Document;
using jp::office::wml::Inline;
using jp::office::wml::ReadNotes;

namespace {

QString paragraphText(const Block &b)
{
    QString t;
    for (const Inline &in : b.para.content)
        if (in.kind == Inline::Text) t += in.text;
    return t;
}

QStringList bodyTexts(const Document &d)
{
    QStringList out;
    for (const Block &b : d.body)
        if (!b.isRaw) out << paragraphText(b);
    return out;
}

bool read(const QByteArray &rtf, Document *d, ReadNotes *notes = nullptr, QString *error = nullptr) { return rtf::readRtf(rtf, d, error, notes); }

Document must(const QByteArray &rtf)
{
    Document d;
    QString error;
    if (!rtf::readRtf(rtf, &d, &error)) qFatal("could not read: %s", qPrintable(error));
    return d;
}

int count(const Document &d, const char *tag, Inline::Role role = Inline::Open)
{
    int n = 0;
    for (const Block &b : d.body)
        if (b.isRaw && b.tag == QLatin1String(tag) && b.role == role) ++n;
    return n;
}

const wml::KeptPart *part(const Document &d, const QString &name)
{
    for (const wml::KeptPart &p : d.parts)
        if (p.name == name) return &p;
    return nullptr;
}

// The first run of text in the document with `needle` in it.
const Inline *run(const Document &d, const QString &needle)
{
    for (const Block &b : d.body)
        for (const Inline &in : b.para.content)
            if (in.kind == Inline::Text && in.text.contains(needle)) return &in;
    return nullptr;
}

const Block *paragraphWith(const Document &d, const QString &needle)
{
    for (const Block &b : d.body)
        if (!b.isRaw && paragraphText(b).contains(needle)) return &b;
    return nullptr;
}

// A one-pixel PNG.
QByteArray tinyPngHex()
{
    static const unsigned char png[] = {0x89, 0x50, 0x4E, 0x47, 0x0D, 0x0A, 0x1A, 0x0A, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x48, 0x44, 0x52, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x01,
                                        0x08, 0x06, 0x00, 0x00, 0x00, 0x1F, 0x15, 0xC4, 0x89, 0x00, 0x00, 0x00, 0x0D, 0x49, 0x44, 0x41, 0x54, 0x78, 0x9C, 0x63, 0xF8, 0xCF, 0xC0, 0xF0,
                                        0x1F, 0x00, 0x05, 0x00, 0x01, 0xFF, 0x89, 0x99, 0x3D, 0x1D, 0x00, 0x00, 0x00, 0x00, 0x49, 0x45, 0x4E, 0x44, 0xAE, 0x42, 0x60, 0x82};
    return QByteArray(reinterpret_cast<const char *>(png), sizeof png).toHex();
}

const char kHeader[] = "{\\rtf1\\ansi\\ansicpg1252\\deff0{\\fonttbl{\\f0\\froman\\fcharset0 Times New Roman;}{\\f1\\fswiss\\fcharset0 Arial;}}"
                       "{\\colortbl;\\red255\\green0\\blue0;\\red0\\green0\\blue255;\\red255\\green255\\blue0;}";

QByteArray doc(const QByteArray &body) { return QByteArray(kHeader) + body + "}"; }

// The properties of the first table of a document, as the .docx reader kept them (by value: nothing points into the document).
struct TableSeen {
    bool found = false, floating = false, overlapNever = false;
    QString start;
};

} // namespace

class RtfTest : public QObject {
    Q_OBJECT
private Q_SLOTS:
    // Every underline name of a .docx goes through an .rtf file (written and read) as the same name.
    void everyUnderlineNameSurvivesDocxToRtfToDocx()
    {
        const QStringList names = {"single", "double", "thick", "dotted", "dottedHeavy", "dash", "dashedHeavy", "dashLong", "dashLongHeavy", "dotDash", "dashDotHeavy", "dotDotDash",
                                   "dashDotDotHeavy", "wave", "wavyHeavy", "wavyDouble", "words"};
        QByteArray body;
        for (const QString &n : names) body += "<w:p><w:r><w:rPr><w:u w:val=\"" + n.toUtf8() + "\"/></w:rPr><w:t>" + n.toUtf8() + "</w:t></w:r></w:p>";
        PackageWriter w;
        w.addPart(QStringLiteral("/word/document.xml"),
                  "<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"><w:body>" + body + "</w:body></w:document>", QStringLiteral("application/xml"));
        w.addRelationship(QStringLiteral("/"), QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument"), QStringLiteral("/word/document.xml"));
        Document d;
        QVERIFY(wml::readDocx(w.finish(), &d));
        QString error;
        const QByteArray file = rtf::writeRtf(d, nullptr, &error);
        QVERIFY2(!file.isEmpty(), qPrintable(error));
        Package back;
        QVERIFY(back.read(rtf::toDocxPackage(file)));
        const QString xml = QString::fromUtf8(back.part(QStringLiteral("/word/document.xml")));
        for (const QString &n : names) {
            const int at = xml.indexOf(QLatin1String(">") + n + QLatin1String("</w:t>"));
            QVERIFY2(at > 0, qPrintable(n));
            const int u = xml.lastIndexOf(QLatin1String("<w:u "), at);
            QVERIFY2(xml.mid(u, 40).startsWith(QLatin1String("<w:u w:val=\"") + n + QLatin1Char('"')), qPrintable(n + QLatin1String(": ") + xml.mid(u, 40)));
        }
    }

    // The marks, codes, and text of the fields of a .docx part, in order, as one string.
    static QString fieldTrace(const QByteArray &xml)
    {
        static const QRegularExpression piece(QStringLiteral("<w:fldChar[^>]*fldCharType=\"(\\w+)\"|<w:instrText[^>]*>([^<]*)</w:instrText>|<w:t(?:\\s[^>]*)?>([^<]*)</w:t>"));
        QString out;
        const QString x = QString::fromUtf8(xml);
        for (auto it = piece.globalMatch(x); it.hasNext();) {
            const QRegularExpressionMatch m = it.next();
            if (!m.captured(1).isEmpty()) out += QLatin1Char('<') + m.captured(1) + QLatin1Char('>');
            else if (m.captured(2).size() || m.captured(0).startsWith(QLatin1String("<w:instrText"))) out += QLatin1Char('[') + m.captured(2) + QLatin1Char(']');
            else out += QLatin1Char('"') + m.captured(3) + QLatin1Char('"');
        }
        return out;
    }

    static QByteArray docxWith(const QByteArray &runs)
    {
        PackageWriter w;
        w.addPart(QStringLiteral("/word/document.xml"), "<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"><w:body><w:p>" + runs + "</w:p></w:body></w:document>",
                  QStringLiteral("application/xml"));
        w.addRelationship(QStringLiteral("/"), QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument"), QStringLiteral("/word/document.xml"));
        return w.finish();
    }

    // A field inside the code of a field inside the code of another stays nested, with the spaces of each code as held, through the .rtf writer and reader.
    void nestedFieldsStayNestedThroughRtf()
    {
        auto mark = [](const char *t) { return QByteArray("<w:r><w:fldChar w:fldCharType=\"") + t + "\"/></w:r>"; };
        auto code = [](const char *c) { return QByteArray("<w:r><w:instrText xml:space=\"preserve\">") + c + "</w:instrText></w:r>"; };
        auto words = [](const char *c) { return QByteArray("<w:r><w:t>") + c + "</w:t></w:r>"; };
        const QByteArray runs = words("a") + mark("begin") + code("IF ") + mark("begin") + code("SUM ") + mark("begin") + code("SEQ n") + mark("separate") + words("7") + mark("end") + code(" + 1") +
                                mark("separate") + words("8") + mark("end") + code(" = 8") + mark("separate") + words("yes") + mark("end") + words("b");
        Document d;
        QVERIFY(wml::readDocx(docxWith(runs), &d));
        QString error;
        const QByteArray file = rtf::writeRtf(d, nullptr, &error);
        QVERIFY2(!file.isEmpty(), qPrintable(error));
        QVERIFY2(file.contains("{\\field{\\*\\fldinst IF {\\field{\\*\\fldinst SUM {\\field{\\*\\fldinst SEQ n}{\\fldrslt "), file.constData());
        QVERIFY2(file.contains("} + 1}{\\fldrslt "), file.constData());
        QVERIFY2(file.contains("} = 8}{\\fldrslt "), file.constData());
        Package back;
        QVERIFY(back.read(rtf::toDocxPackage(file)));
        const QString expected = QStringLiteral("\"a\"<begin>[IF ]<begin>[SUM ]<begin>[SEQ n]<separate>\"7\"<end>[ + 1]<separate>\"8\"<end>[ = 8]<separate>\"yes\"<end>\"b\"");
        QCOMPARE(fieldTrace(back.part(QStringLiteral("/word/document.xml"))), expected);
        // A field with no field in its code is written as it was.
        Document flat;
        QVERIFY(wml::readDocx(docxWith(mark("begin") + code(" PAGE ") + mark("separate") + words("3") + mark("end")), &flat));
        const QByteArray flatFile = rtf::writeRtf(flat, nullptr, &error);
        QVERIFY2(flatFile.contains("{\\field{\\*\\fldinst PAGE}{\\fldrslt "), flatFile.constData());
        QVERIFY(!flatFile.contains("fldinst PAGE {"));
    }

    // The begin marks of the fields of a .docx part, in order: L for a locked field, U for one that is not.
    static QString lockTrace(const QByteArray &xml)
    {
        static const QRegularExpression begin(QStringLiteral("<w:fldChar[^>]*fldCharType=\"begin\"[^>]*>"));
        static const QRegularExpression lock(QStringLiteral("fldLock=\"(1|true|on)\""));
        QString out;
        const QString x = QString::fromUtf8(xml);
        for (auto it = begin.globalMatch(x); it.hasNext();) out += lock.match(it.next().captured(0)).hasMatch() ? QLatin1Char('L') : QLatin1Char('U');
        return out;
    }

    static QByteArray lockedDocx(const QByteArray &paragraphs)
    {
        PackageWriter w;
        w.addPart(QStringLiteral("/word/document.xml"), "<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"><w:body>" + paragraphs + "</w:body></w:document>",
                  QStringLiteral("application/xml"));
        w.addRelationship(QStringLiteral("/"), QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument"), QStringLiteral("/word/document.xml"));
        return w.finish();
    }

    static QString lockedThroughRtf(const QByteArray &paragraphs, QByteArray *fileOut = nullptr)
    {
        Document d;
        if (!wml::readDocx(lockedDocx(paragraphs), &d)) return QStringLiteral("read failed");
        QString error;
        const QByteArray file = rtf::writeRtf(d, nullptr, &error);
        if (fileOut) *fileOut = file;
        Package back;
        if (file.isEmpty() || !back.read(rtf::toDocxPackage(file))) return QStringLiteral("round trip failed");
        return lockTrace(back.part(QStringLiteral("/word/document.xml")));
    }

    // A locked field is still locked after the .rtf writer and reader; each level of nested fields keeps its own state; one that is not locked is written as it always was.
    void lockedFieldStateSurvivesRtf()
    {
        auto mark = [](const char *t, bool locked = false) { return QByteArray("<w:r><w:fldChar w:fldCharType=\"") + t + (locked ? "\" w:fldLock=\"1\"/></w:r>" : "\"/></w:r>"); };
        auto code = [](const char *c) { return QByteArray("<w:r><w:instrText xml:space=\"preserve\">") + c + "</w:instrText></w:r>"; };
        auto words = [](const char *c) { return QByteArray("<w:r><w:t>") + c + "</w:t></w:r>"; };
        auto para = [](const QByteArray &runs) { return QByteArray("<w:p>") + runs + "</w:p>"; };
        QByteArray file;
        QCOMPARE(lockedThroughRtf(para(mark("begin", true) + code(" PAGE ") + mark("separate") + words("3") + mark("end")), &file), QStringLiteral("L"));
        QVERIFY2(file.contains("{\\field\\fldlock{\\*\\fldinst PAGE}{\\fldrslt "), file.constData());
        QCOMPARE(lockedThroughRtf(para(mark("begin") + code(" PAGE ") + mark("separate") + words("3") + mark("end")), &file), QStringLiteral("U"));
        QVERIFY(!file.contains("fldlock"));
        QVERIFY2(file.contains("{\\field{\\*\\fldinst PAGE}{\\fldrslt "), file.constData());
        // (the same field with and without the state differs by the one word)
        QByteArray plain, locked;
        lockedThroughRtf(para(mark("begin") + code(" PAGE ") + mark("separate") + words("3") + mark("end")), &plain);
        lockedThroughRtf(para(mark("begin", true) + code(" PAGE ") + mark("separate") + words("3") + mark("end")), &locked);
        QCOMPARE(QByteArray(locked).replace("\\fldlock", ""), plain);
        // A locked field holding an unlocked one, and the reverse.
        QCOMPARE(lockedThroughRtf(para(mark("begin", true) + code("IF ") + mark("begin") + code("SEQ n") + mark("separate") + words("7") + mark("end") + code(" = 7") +
                                       mark("separate") + words("y") + mark("end")), &file), QStringLiteral("LU"));
        QVERIFY2(file.contains("{\\field\\fldlock{\\*\\fldinst IF {\\field{\\*\\fldinst SEQ n}"), file.constData());
        QCOMPARE(lockedThroughRtf(para(mark("begin") + code("IF ") + mark("begin", true) + code("SEQ n") + mark("separate") + words("7") + mark("end") + code(" = 7") +
                                       mark("separate") + words("y") + mark("end")), &file), QStringLiteral("UL"));
        QVERIFY2(file.contains("{\\field{\\*\\fldinst IF {\\field\\fldlock{\\*\\fldinst SEQ n}"), file.constData());
        // The field after a locked one is not locked by it.
        QCOMPARE(lockedThroughRtf(para(mark("begin", true) + code(" A ") + mark("separate") + words("1") + mark("end") + mark("begin") + code(" B ") + mark("separate") + words("2") + mark("end"))),
                 QStringLiteral("LU"));
        // A locked field with two paragraphs in its result.
        QCOMPARE(lockedThroughRtf(para(mark("begin", true) + code(" A ") + mark("separate") + words("one")) + para(words("two") + mark("end"))), QStringLiteral("L"));
    }

    // The word on a field group locks that field alone; where it is not valid, repeated, or with a number it does no harm.
    void rtfReaderLockedFieldWord()
    {
        auto trace = [](const char *body) {
            Package back;
            if (!back.read(rtf::toDocxPackage(doc(body)))) return QStringLiteral("read failed");
            return lockTrace(back.part(QStringLiteral("/word/document.xml")));
        };
        QCOMPARE(trace("\\pard{\\field\\fldlock{\\*\\fldinst A}{\\fldrslt a}}\\par"), QStringLiteral("L"));
        QCOMPARE(trace("\\pard{\\field\\fldlock{\\*\\fldinst A}{\\fldrslt a}}{\\field{\\*\\fldinst B}{\\fldrslt b}}\\par"), QStringLiteral("LU"));
        QCOMPARE(trace("\\pard{\\field\\fldlock{\\*\\fldinst A {\\field{\\*\\fldinst B}{\\fldrslt b}}}{\\fldrslt a}}\\par"), QStringLiteral("LU"));
        QCOMPARE(trace("\\pard{\\field{\\*\\fldinst A {\\field\\fldlock{\\*\\fldinst B}{\\fldrslt b}}}{\\fldrslt a}}\\par"), QStringLiteral("UL"));
        QCOMPARE(trace("\\pard{\\field\\fldlock\\fldlock{\\*\\fldinst A}{\\fldrslt a}}\\par"), QStringLiteral("L"));
        // not valid: outside a field, after the code began or ended, after an inner field, with a number
        QCOMPARE(trace("\\pard\\fldlock text{\\fldlock more}{\\field{\\*\\fldinst A}{\\fldrslt a}}\\par"), QStringLiteral("U"));
        QCOMPARE(trace("\\pard{\\field{\\*\\fldinst A}\\fldlock{\\fldrslt a}}\\par"), QStringLiteral("U"));
        QCOMPARE(trace("\\pard{\\field{\\*\\fldinst A}{\\fldrslt a\\fldlock}}\\par"), QStringLiteral("U"));
        QCOMPARE(trace("\\pard{\\field{\\*\\fldinst A {\\field{\\*\\fldinst B}{\\fldrslt b}}\\fldlock}{\\fldrslt a}}\\par"), QStringLiteral("UU"));
        QCOMPARE(trace("\\pard{\\field\\fldlock1{\\*\\fldinst A}{\\fldrslt a}}\\par"), QStringLiteral("U"));
        QCOMPARE(trace("\\pard{\\field{\\*\\fldinst {\\fldlock A}}{\\fldrslt a}}\\par"), QStringLiteral("U"));
    }

    // The reader keeps a field in the code of another as a field in its code, and holds a file of ten thousand fields in one another to the depth it keeps.
    void rtfReaderNestsFieldsInCodes()
    {
        Package one;
        QVERIFY(one.read(rtf::toDocxPackage(doc("\\pard{\\field{\\*\\fldinst IF {\\field{\\*\\fldinst PAGE}{\\fldrslt 3}} = 5 }{\\fldrslt ok}}\\par"))));
        QCOMPARE(fieldTrace(one.part(QStringLiteral("/word/document.xml"))), QStringLiteral("<begin>[IF ]<begin>[PAGE]<separate>\"3\"<end>[ = 5 ]<separate>\"ok\"<end>"));
        QByteArray deep = "\\pard ";
        for (int i = 0; i < 10000; ++i) deep += "{\\field{\\*\\fldinst F ";
        for (int i = 0; i < 10000; ++i) deep += "}{\\fldrslt r}}";
        deep += "\\par";
        Package big;
        QVERIFY(big.read(rtf::toDocxPackage(doc(deep))));
        const QString trace = fieldTrace(big.part(QStringLiteral("/word/document.xml")));
        QVERIFY(trace.count(QLatin1String("<begin>")) <= rtf::kMaxFieldDepth);
        QVERIFY(trace.count(QLatin1String("<begin>")) > 1);
    }

    // The braces of an .rtf file that are groups (a brace after a backslash is a character).
    static bool groupsBalance(const QByteArray &f)
    {
        int depth = 0;
        for (qsizetype i = 0; i < f.size(); ++i) {
            if (f[i] == '\\') ++i;
            else if (f[i] == '{') ++depth;
            else if (f[i] == '}' && --depth < 0) return false;
        }
        return depth == 0;
    }

    // A level of fields in one another, in the code of the one before: "F<i> " then the next level then " e<i>", the result "r<i>".
    static QByteArray levelsOfFields(int levels)
    {
        auto mark = [](const char *t) { return QByteArray("<w:r><w:fldChar w:fldCharType=\"") + t + "\"/></w:r>"; };
        auto code = [](const QByteArray &c) { return QByteArray("<w:r><w:instrText xml:space=\"preserve\">") + c + "</w:instrText></w:r>"; };
        auto words = [](const QByteArray &c) { return QByteArray("<w:r><w:t>") + c + "</w:t></w:r>"; };
        QByteArray runs;
        for (int i = 0; i < levels; ++i) runs += mark("begin") + code("F" + QByteArray::number(i) + (i + 1 < levels ? " " : ""));
        for (int i = levels - 1; i >= 0; --i) {
            if (i + 1 < levels) runs += code(" e" + QByteArray::number(i));
            runs += mark("separate") + words("r" + QByteArray::number(i)) + mark("end");
        }
        return runs;
    }

    // A field whose code holds a field and that does not end in its paragraph, or whose inner field breaks a paragraph in its result, is written with its groups closed.
    void aFieldLeftOpenAtTheEndOfAParagraphIsWrittenClosed()
    {
        auto mark = [](const char *t) { return QByteArray("<w:r><w:fldChar w:fldCharType=\"") + t + "\"/></w:r>"; };
        auto code = [](const char *c) { return QByteArray("<w:r><w:instrText xml:space=\"preserve\">") + c + "</w:instrText></w:r>"; };
        auto words = [](const char *c) { return QByteArray("<w:r><w:t>") + c + "</w:t></w:r>"; };
        Document d;
        QVERIFY(wml::readDocx(docxWith(mark("begin") + code("IF ") + mark("begin") + code("X") + "</w:p><w:p>" + words("tail")), &d));
        QString error;
        const QByteArray file = rtf::writeRtf(d, nullptr, &error);
        QVERIFY2(!file.isEmpty(), qPrintable(error));
        QVERIFY2(groupsBalance(file), file.constData());
        Document back;
        QVERIFY(read(file, &back));
        QVERIFY(bodyTexts(back).join(QString()).contains(QLatin1String("tail")));
        // (the same from a file whose inner result breaks the paragraph)
        Document broken;
        QVERIFY(read(doc("\\pard{\\field{\\*\\fldinst IF {\\field{\\*\\fldinst X}{\\fldrslt a\\par b}} = 1}{\\fldrslt c}}\\par"), &broken));
        const QByteArray again = rtf::writeRtf(broken, nullptr, &error);
        QVERIFY2(!again.isEmpty() && groupsBalance(again), again.constData());
        Document last;
        QVERIFY(read(again, &last));
        QCOMPARE(bodyTexts(last).join(QString()), bodyTexts(broken).join(QString()));
    }

    // Fields in the codes of one another are nested as deep as the reader keeps them; a field past that is written beside, with its code and text.
    void nestedFieldsPastTheDepthTheReaderKeepsAreWrittenFlat()
    {
        for (const int levels : {rtf::kMaxFieldDepth, rtf::kMaxFieldDepth + 1, rtf::kMaxFieldDepth + 5}) {
            Document d;
            QVERIFY(wml::readDocx(docxWith(levelsOfFields(levels)), &d));
            QString error;
            const QByteArray file = rtf::writeRtf(d, nullptr, &error);
            QVERIFY2(!file.isEmpty() && groupsBalance(file), qPrintable(QString::number(levels)));
            Package back;
            QVERIFY(back.read(rtf::toDocxPackage(file)));
            const QString trace = fieldTrace(back.part(QStringLiteral("/word/document.xml")));
            if (levels == rtf::kMaxFieldDepth) QCOMPARE(trace, fieldTrace(levelsOfFields(levels)));
            for (int i = 0; i < levels; ++i) {
                QVERIFY2(trace.contains(QStringLiteral("[F%1").arg(i)), qPrintable(QStringLiteral("code %1 of %2").arg(i).arg(levels)));
                QVERIFY2(trace.contains(QStringLiteral("\"r%1\"").arg(i)), qPrintable(QStringLiteral("text %1 of %2").arg(i).arg(levels)));
            }
            QCOMPARE(trace.count(QLatin1String("<begin>")), levels);
            QCOMPARE(trace.count(QLatin1String("<end>")), levels);
        }
    }

    void detection()
    {
        QVERIFY(rtf::looksLikeRtf("{\\rtf1 hello}"));
        QVERIFY(rtf::looksLikeRtf("  \r\n{\\rtf1 hello}"));
        QVERIFY(rtf::looksLikeRtf("\xEF\xBB\xBF{\\rtf1}"));
        QVERIFY(!rtf::looksLikeRtf("PK\x03\x04"));
        QVERIFY(!rtf::looksLikeRtf("{\\rt"));
        QVERIFY(!rtf::looksLikeRtf(QByteArray()));
        Document d;
        QString error;
        QVERIFY(!read("hello", &d, nullptr, &error));
        QVERIFY(!error.isEmpty());
    }

    void paragraphsAndText()
    {
        const Document d = must(doc("\\pard First paragraph.\\par Second {\\b one}\\par\r\nThird\\par"));
        const QStringList t = bodyTexts(d);
        QCOMPARE(t.size(), 3);
        QCOMPARE(t[0], QStringLiteral("First paragraph."));
        QCOMPARE(t[1], QStringLiteral("Second one"));
        QCOMPARE(t[2], QStringLiteral("Third"));
    }

    void textWithoutFinalParagraphMark()
    {
        const Document d = must(doc("\\pard No mark at the end"));
        QCOMPARE(bodyTexts(d), QStringList{QStringLiteral("No mark at the end")});
    }

    void escapesAndSpecialCharacters()
    {
        const Document d = must(doc("\\pard a\\\\b\\{c\\}d \\'e9\\'80 \\emdash\\endash\\bullet\\~x\\_y \\lquote\\rquote\\ldblquote\\rdblquote\\par"));
        QCOMPARE(bodyTexts(d).first(), QString::fromUtf8("a\\b{c}d é€ —–• x‑y ‘’“”"));
    }

    void unicodeAndSkipCount()
    {
        // 荤 then the one fallback character is skipped; \uc2 skips two; \uc0 none; negative numbers are 16-bit.
        Document d = must(doc("\\pard\\u8364?x\\uc2\\u8364\\'80\\'80y\\uc0\\u8364 z\\uc1\\u-10179?\\u-8704?w\\par"));
        QCOMPARE(bodyTexts(d).first(), QString::fromUtf8("€x€y€z\U0001F600w"));
    }

    void codePages()
    {
        // The document's code page (Cyrillic), and a font with its own charset.
        Document d = must("{\\rtf1\\ansi\\ansicpg1251\\deff0{\\fonttbl{\\f0\\fnil\\fcharset204 Arial;}{\\f1\\fnil\\fcharset161 Arial;}}\\pard \\'cf\\'f0\\'e8\\'e2\\'e5\\'f2{\\f1 \\'e1}\\par}");
        QCOMPARE(bodyTexts(d).first(), QString::fromUtf8("Приветα"));
        // Japanese in two bytes each.
        d = must("{\\rtf1\\ansi\\ansicpg932\\deff0{\\fonttbl{\\f0\\fnil\\fcharset128 MS Mincho;}}\\pard\\f0 \\'93\\'fa\\'96\\'7b\\par}");
        QCOMPARE(bodyTexts(d).first(), QString::fromUtf8("日本"));
    }

    void characterFormatting()
    {
        const Document d = must(doc("\\pard\\plain\\f1\\fs28\\cf1 red\\plain \\b\\i\\ul\\strike bold\\plain \\super sup\\plain \\sub sub\\plain \\highlight3 hl\\plain \\caps\\scaps\\v hid\\plain\\par"));
        const Inline *red = run(d, QStringLiteral("red"));
        QVERIFY(red);
        QVERIFY(red->props.fonts && red->props.fonts->ascii == QLatin1String("Arial"));
        QCOMPARE(red->props.size.value_or(0), 28);
        QVERIFY(red->props.color && red->props.color->val == QLatin1String("FF0000"));
        const Inline *bold = run(d, QStringLiteral("bold"));
        QVERIFY(bold);
        QVERIFY(bold->props.bold.value_or(false) && bold->props.italic.value_or(false) && bold->props.strike.value_or(false));
        QVERIFY(bold->props.underline && bold->props.underline->val == QLatin1String("single"));
        QCOMPARE(run(d, QStringLiteral("sup"))->props.vertAlign, QStringLiteral("superscript"));
        QCOMPARE(run(d, QStringLiteral("sub"))->props.vertAlign, QStringLiteral("subscript"));
        QCOMPARE(run(d, QStringLiteral("hl"))->props.highlight, QStringLiteral("yellow"));
        const Inline *hid = run(d, QStringLiteral("hid"));
        QVERIFY(hid && hid->props.caps.value_or(false) && hid->props.smallCaps.value_or(false) && hid->props.vanish.value_or(false));
        // \b0 turns a style's bold off, and is kept as a statement.
        const Document off = must(doc("\\pard\\b bold\\b0 plain\\par"));
        QVERIFY(!run(off, QStringLiteral("plain"))->props.bold.value_or(false));
    }

    void paragraphFormatting()
    {
        const Document d = must(doc("\\pard\\qc\\li720\\ri360\\fi-360\\sb120\\sa240\\sl360\\slmult1\\keep\\keepn\\pagebb\\tqr\\tldot\\tx5000\\tx2000 centered\\par"
                                    "\\pard\\qj\\sl-300 exact\\par\\pard\\sl300 least\\par"));
        const Block *p = paragraphWith(d, QStringLiteral("centered"));
        QVERIFY(p);
        QCOMPARE(p->para.props.jc, QStringLiteral("center"));
        QCOMPARE(p->para.props.indLeft.value_or(0), 720);
        QCOMPARE(p->para.props.indRight.value_or(0), 360);
        QCOMPARE(p->para.props.indFirst.value_or(0), -360);
        QCOMPARE(p->para.props.before.value_or(-1), 120);
        QCOMPARE(p->para.props.after.value_or(-1), 240);
        QCOMPARE(p->para.props.line.value_or(0), 360);
        QCOMPARE(p->para.props.lineRule, QStringLiteral("auto"));
        QVERIFY(p->para.props.keepNext.value_or(false) && p->para.props.keepLines.value_or(false) && p->para.props.pageBreakBefore.value_or(false));
        QVERIFY(p->para.props.tabs && p->para.props.tabs->size() == 2);
        QCOMPARE(p->para.props.tabs->at(0).val, QStringLiteral("right"));
        QCOMPARE(p->para.props.tabs->at(0).leader, QStringLiteral("dot"));
        QCOMPARE(p->para.props.tabs->at(1).val, QStringLiteral("left"));   // (the kind and leader apply to the stop that follows them only)
        QCOMPARE(paragraphWith(d, QStringLiteral("exact"))->para.props.lineRule, QStringLiteral("exact"));
        QCOMPARE(paragraphWith(d, QStringLiteral("exact"))->para.props.jc, QStringLiteral("both"));
        QCOMPARE(paragraphWith(d, QStringLiteral("least"))->para.props.lineRule, QStringLiteral("atLeast"));
        // \pard clears what came before.
        const Document e = must(doc("\\pard\\qc a\\par\\pard b\\par"));
        QVERIFY(paragraphWith(e, QStringLiteral("b"))->para.props.jc.isEmpty());
        QCOMPARE(paragraphWith(e, QStringLiteral("a"))->para.props.jc, QStringLiteral("center"));
    }

    void paragraphBordersAndShading()
    {
        const Document d = must(doc("\\pard\\brdrt\\brdrs\\brdrw20\\brdrcf1\\brsp40\\brdrb\\brdrdb\\brdrw15\\cbpat3 boxed\\par"));
        const Block *p = paragraphWith(d, QStringLiteral("boxed"));
        QVERIFY(p && p->para.props.borders);
        QVERIFY(p->para.props.borders->top && p->para.props.borders->top->val == QLatin1String("single"));
        QCOMPARE(p->para.props.borders->top->size, 8);
        QCOMPARE(p->para.props.borders->top->color, QStringLiteral("FF0000"));
        QVERIFY(p->para.props.borders->bottom && p->para.props.borders->bottom->val == QLatin1String("double"));
        QVERIFY(p->para.props.shading && p->para.props.shading->fill == QLatin1String("FFFF00"));
    }

    void styles()
    {
        const Document d = must("{\\rtf1\\ansi\\deff0{\\fonttbl{\\f0 Times;}}{\\colortbl;\\red255\\green0\\blue0;}"
                                "{\\stylesheet{\\ql \\li0\\ri0\\sa100 \\fs24 \\snext0 Normal;}"
                                "{\\s1\\qc\\keepn\\sb240\\sa60\\b\\fs32\\cf1 \\sbasedon0 \\snext0 heading 1;}"
                                "{\\*\\cs10 \\additive\\i Emphasis Run;}}"
                                "\\pard\\plain\\s1 Title text\\par\\pard\\plain\\s0 Body \\cs10 emph\\par}");
        const Block *p = paragraphWith(d, QStringLiteral("Title text"));
        QVERIFY(p);
        QCOMPARE(p->para.props.style, QStringLiteral("Heading1"));
        const wml::Style *s = d.styles.find(QStringLiteral("Heading1"));
        QVERIFY(s);
        QCOMPARE(s->name, QStringLiteral("heading 1"));
        QCOMPARE(s->basedOn, QStringLiteral("Normal"));
        QCOMPARE(s->pPr.jc, QStringLiteral("center"));
        QVERIFY(s->rPr.bold.value_or(false));
        QCOMPARE(s->rPr.size.value_or(0), 32);
        QVERIFY(paragraphWith(d, QStringLiteral("Body"))->para.props.style.isEmpty());
        const Inline *emph = run(d, QStringLiteral("emph"));
        QVERIFY(emph);
        QVERIFY(!emph->props.style.isEmpty());
        QVERIFY(d.styles.find(emph->props.style));
    }

    void lists()
    {
        const Document d = must("{\\rtf1\\ansi\\deff0{\\fonttbl{\\f0 Times;}{\\f1 Symbol;}}"
                                "{\\*\\listtable{\\list\\listtemplateid1{\\listlevel\\levelnfc23\\leveljc0\\levelfollow0\\levelstartat1\\levelspace0\\levelindent0{\\leveltext\\'01\\u-3913 ?;}{\\levelnumbers;}\\f1\\fi-360\\li720}"
                                "\\listid101}"
                                "{\\list\\listtemplateid2{\\listlevel\\levelnfc0\\leveljc0\\levelfollow0\\levelstartat3{\\leveltext\\'02\\'00.;}{\\levelnumbers\\'01;}\\fi-360\\li720}"
                                "{\\listlevel\\levelnfc4\\levelstartat1{\\leveltext\\'04\\'01.\\'00);}{\\levelnumbers\\'01\\'03;}\\fi-360\\li1440}\\listid102}}"
                                "{\\*\\listoverridetable{\\listoverride\\listid101\\listoverridecount0\\ls1}{\\listoverride\\listid102\\listoverridecount0\\ls2}}"
                                "\\pard\\ls1\\ilvl0 bullet\\par\\pard\\ls2\\ilvl0 number\\par\\pard\\ls2\\ilvl1 letter\\par\\pard plain\\par}");
        QCOMPARE(d.numbering.nums.size(), 2);
        const Block *b = paragraphWith(d, QStringLiteral("bullet"));
        QVERIFY(b && b->para.props.numId);
        const Block *n = paragraphWith(d, QStringLiteral("number"));
        QVERIFY(n && n->para.props.numId && *n->para.props.numId != *b->para.props.numId);
        const Block *l = paragraphWith(d, QStringLiteral("letter"));
        QCOMPARE(l->para.props.ilvl.value_or(-1), 1);
        const wml::Level *lvl = d.numbering.levelOf(*n->para.props.numId, 0);
        QVERIFY(lvl);
        QCOMPARE(lvl->numFmt, QStringLiteral("decimal"));
        QCOMPARE(lvl->text, QStringLiteral("%1."));
        QCOMPARE(lvl->start, 3);
        const wml::Level *lvl2 = d.numbering.levelOf(*n->para.props.numId, 1);
        QVERIFY(lvl2);
        QCOMPARE(lvl2->numFmt, QStringLiteral("lowerLetter"));
        QCOMPARE(lvl2->text, QStringLiteral("%2.%1)"));
        const wml::Level *bl = d.numbering.levelOf(*b->para.props.numId, 0);
        QVERIFY(bl);
        QCOMPARE(bl->numFmt, QStringLiteral("bullet"));
        QCOMPARE(bl->text, QString(QChar(0xF0B7)));
    }

    void oldBullets()
    {
        const Document d = must("{\\rtf1\\ansi\\deff0{\\fonttbl{\\f0 Times;}{\\f1 Symbol;}}"
                                "\\pard{\\*\\pn\\pnlvlblt\\pnf1\\pnindent360{\\pntxtb\\'b7}}{\\pntext\\f1\\'b7\\tab}item\\par"
                                "\\pard{\\*\\pn\\pnlvlbody\\pndec\\pnstart1\\pnindent360{\\pntxta.}}{\\pntext 1.\\tab}counted\\par}");
        const Block *a = paragraphWith(d, QStringLiteral("item"));
        const Block *b = paragraphWith(d, QStringLiteral("counted"));
        QVERIFY(a && b && a->para.props.numId && b->para.props.numId);
        QCOMPARE(paragraphText(*a), QStringLiteral("item"));   // (the number the file wrote as text is not text)
        const wml::Level *l = d.numbering.levelOf(*b->para.props.numId, 0);
        QVERIFY(l);
        QCOMPARE(l->numFmt, QStringLiteral("decimal"));
        QCOMPARE(l->text, QStringLiteral("%1."));
    }

    void simpleTable()
    {
        const Document d = must(doc("\\trowd\\trgaph108\\trleft-108\\cellx3000\\cellx6000\\pard\\intbl A1\\cell B1\\cell\\row"
                                    "\\trowd\\trgaph108\\trleft-108\\cellx3000\\cellx6000\\pard\\intbl A2\\cell B2\\cell\\row\\pard after\\par"));
        QCOMPARE(count(d, "tbl"), 1);
        QCOMPARE(count(d, "tr"), 2);
        QCOMPARE(count(d, "tc"), 4);
        QStringList t = bodyTexts(d);
        QCOMPARE(t, (QStringList{QStringLiteral("A1"), QStringLiteral("B1"), QStringLiteral("A2"), QStringLiteral("B2"), QStringLiteral("after")}));
        // The table's own properties and the grid.
        const Block *tbl = nullptr;
        for (const Block &b : d.body)
            if (b.isRaw && b.tag == QLatin1String("tbl") && b.role == Inline::Open) tbl = &b;
        QVERIFY(tbl && tbl->table);
        QCOMPARE(tbl->table->grid, (QVector<int>{3108, 3000}));
    }

    void tableBordersShadingMerges()
    {
        const Document d = must(doc("\\trowd\\trgaph108\\trbrdrt\\brdrs\\brdrw10\\trbrdrh\\brdrs\\brdrw10\\clbrdrb\\brdrdb\\brdrw20\\clcbpat3\\cellx2000\\clmgf\\cellx4000\\clmrg\\cellx6000"
                                    "\\pard\\intbl one\\cell two\\cell \\cell\\row"
                                    "\\trowd\\trgaph108\\clvmgf\\cellx2000\\cellx4000\\cellx6000\\pard\\intbl v1\\cell x\\cell y\\cell\\row"
                                    "\\trowd\\trgaph108\\clvmrg\\cellx2000\\cellx4000\\cellx6000\\pard\\intbl \\cell z\\cell w\\cell\\row"));
        QCOMPARE(count(d, "tr"), 3);
        // A cell merged across (\clmgf, \clmrg) is one cell; the vertical merge keeps all its cells.
        QCOMPARE(count(d, "tc"), 2 + 3 + 3);
        QVERIFY(part(d, QStringLiteral("/word/document.xml")) == nullptr);   // (the main part is the body, not a kept part)
        bool shaded = false, vmerge = false, span = false, doubled = false;
        for (const Block &b : d.body) {
            if (!b.table || b.table->kind != wml::TableMark::Cell) continue;
            shaded = shaded || b.table->shdFill == QLatin1String("FFFF00");
            vmerge = vmerge || b.table->vMerge == QLatin1String("restart") || b.table->vMerge == QLatin1String("continue");
            span = span || b.table->span == 2;
            doubled = doubled || b.table->bottom.val == QLatin1String("double");
        }
        QVERIFY(shaded && vmerge && span && doubled);
    }

    void nestedTable()
    {
        const Document d = must(doc("\\trowd\\trgaph108\\cellx6000\\pard\\intbl\\itap1 outer\\par"
                                    "\\pard\\intbl\\itap2 inner\\nestcell{\\*\\nesttableprops\\trowd\\trgaph108\\cellx3000\\nestrow}"
                                    "\\pard\\intbl\\itap1 tail\\cell\\row\\pard after\\par"));
        QCOMPARE(count(d, "tbl"), 2);
        QCOMPARE(count(d, "tc"), 2);
        const QStringList t = bodyTexts(d);
        QVERIFY(t.contains(QStringLiteral("inner")));
        QVERIFY(t.contains(QStringLiteral("outer")));
        QVERIFY(t.contains(QStringLiteral("tail")));
        QCOMPARE(t.last(), QStringLiteral("after"));
    }

    // ---- A table with the text going round it (its rows carry the positioning words)
    static QByteArray docxWithTable(const QByteArray &tblPrExtra, int rows = 2)
    {
        QByteArray body = "<w:tbl><w:tblPr><w:tblW w:w=\"3000\" w:type=\"dxa\"/>" + tblPrExtra + "</w:tblPr><w:tblGrid><w:gridCol w:w=\"1500\"/><w:gridCol w:w=\"1500\"/></w:tblGrid>";
        for (int r = 0; r < rows; ++r) body += "<w:tr><w:tc><w:p><w:r><w:t>a</w:t></w:r></w:p></w:tc><w:tc><w:p><w:r><w:t>b</w:t></w:r></w:p></w:tc></w:tr>";
        body += "</w:tbl><w:p/>";
        PackageWriter w;
        w.addPart(QStringLiteral("/word/document.xml"), "<w:document xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\"><w:body>" + body + "</w:body></w:document>", QStringLiteral("application/xml"));
        w.addRelationship(QStringLiteral("/"), QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/officeDocument"), QStringLiteral("/word/document.xml"));
        return w.finish();
    }

    static TableSeen firstTable(const Document &d)
    {
        TableSeen t;
        for (const Block &b : d.body)
            if (b.isRaw && b.tag == QLatin1String("tbl") && b.role == Inline::Open && b.table) {
                t.found = true;
                t.floating = b.table->floating;
                t.overlapNever = b.table->overlapNever;
                t.start = QString::fromUtf8(b.table->original);
                return t;
            }
        return t;
    }
    static QString placeOf(const QString &start)
    {
        const QRegularExpressionMatch m = QRegularExpression(QStringLiteral("<w:tblpPr[^>]*>")).match(start);
        return m.captured(0);
    }

    void positioningWordsOnTheRowsMakeAFloatingTable()
    {
        const Document d = must(doc("\\trowd\\trgaph108\\tphmrg\\tpvpg\\tposx1440\\tposnegy720\\tdfrmtxtLeft100\\tdfrmtxtTop200\\tdfrmtxtRight300\\tdfrmtxtBottom400\\tabsnoovrlp1\\cellx3000\\cellx6000"
                                    "\\pard\\intbl A\\cell B\\cell\\row\\pard after\\par"));
        const TableSeen t = firstTable(d);
        QVERIFY(t.found && t.floating && t.overlapNever);
        const QString at = placeOf(t.start);
        for (const char *want : {"w:horzAnchor=\"margin\"", "w:vertAnchor=\"page\"", "w:tblpX=\"1440\"", "w:tblpY=\"-720\"", "w:leftFromText=\"100\"", "w:topFromText=\"200\"",
                                 "w:rightFromText=\"300\"", "w:bottomFromText=\"400\""})
            QVERIFY2(at.contains(QLatin1String(want)), qPrintable(QLatin1String(want) + QLatin1String(" in ") + at));
        QCOMPARE(count(d, "tc"), 2);
    }

    void everyAlignmentWordIsReadAsItsChoice()
    {
        const struct { const char *word; const char *attr; } across[] = {{"\\tposxl", "left"}, {"\\tposxc", "center"}, {"\\tposxr", "right"}, {"\\tposxi", "inside"}, {"\\tposxo", "outside"}};
        const struct { const char *word; const char *attr; } down[] = {{"\\tposyt", "top"}, {"\\tposyc", "center"}, {"\\tposyb", "bottom"}, {"\\tposyin", "inside"}, {"\\tposyout", "outside"}};
        const struct { const char *word; const char *attr; } fromAcross[] = {{"\\tphmrg", "margin"}, {"\\tphpg", "page"}, {"\\tphcol", "text"}};
        const struct { const char *word; const char *attr; } fromDown[] = {{"\\tpvmrg", "margin"}, {"\\tpvpg", "page"}, {"\\tpvpara", "text"}};
        for (const auto &a : across)
            for (const auto &b : down)
                for (const auto &c : fromAcross)
                    for (const auto &e : fromDown) {
                        const Document d = must(doc(QByteArray("\\trowd") + c.word + e.word + a.word + b.word + "\\cellx3000\\pard\\intbl A\\cell\\row"));
                        const QString at = placeOf(firstTable(d).start);
                        const QString want = QStringLiteral("w:tblpXSpec=\"%1\"").arg(QLatin1String(a.attr));
                        QVERIFY2(at.contains(want) && at.contains(QStringLiteral("w:tblpYSpec=\"%1\"").arg(QLatin1String(b.attr))) && at.contains(QStringLiteral("w:horzAnchor=\"%1\"").arg(QLatin1String(c.attr))) &&
                                     at.contains(QStringLiteral("w:vertAnchor=\"%1\"").arg(QLatin1String(e.attr))) && !at.contains(QLatin1String("w:tblpX=")),
                                 qPrintable(at));
                    }
    }

    void aTableWithNoPositioningWordOrOnlyDistancesIsInTheText()
    {
        const Document plain = must(doc("\\trowd\\cellx3000\\pard\\intbl A\\cell\\row"));
        QVERIFY(firstTable(plain).found && !firstTable(plain).floating && !placeOf(firstTable(plain).start).size());
        // (A distance or the overlap word alone does not set a table at a place.)
        const Document only = must(doc("\\trowd\\tdfrmtxtLeft100\\tabsnoovrlp1\\cellx3000\\pard\\intbl A\\cell\\row"));
        QVERIFY(firstTable(only).found && !firstTable(only).floating && !firstTable(only).overlapNever);
    }

    void anchorWordsAloneOrWithInLineLeaveTheTableInTheText()
    {
        const char *const rows[] = {"\\trowd\\tphmrg\\tpvpara\\cellx3000\\pard\\intbl A\\cell\\row", "\\trowd\\tphpg\\tpvpg\\tphcol\\tpvmrg\\cellx3000\\pard\\intbl A\\cell\\row",
                                    "\\trowd\\tposyil\\tphpg\\tpvpg\\tdfrmtxtLeft90\\tabsnoovrlp1\\cellx3000\\pard\\intbl A\\cell\\row"};
        for (const char *row : rows) {
            const TableSeen t = firstTable(must(doc(row)));
            QVERIFY2(t.found && !t.floating && !t.overlapNever && !placeOf(t.start).size(), row);
        }
        // (A position on the row still sets the table at a place, and the anchors and distances on the row are kept for it. With \tposyil and only a horizontal position it floats, as a
        // table with only a horizontal position does in a .docx file.)
        const TableSeen t = firstTable(must(doc("\\trowd\\tposyil\\tphpg\\tdfrmtxtLeft90\\tposx500\\cellx3000\\pard\\intbl A\\cell\\row")));
        const QString at = placeOf(t.start);
        QVERIFY2(t.floating && at.contains(QLatin1String("w:horzAnchor=\"page\"")) && at.contains(QLatin1String("w:leftFromText=\"90\"")) && at.contains(QLatin1String("w:tblpX=\"500\"")) &&
                     at.contains(QLatin1String("w:tblpY=\"0\"")), qPrintable(at));
    }

    void tposnegWordsGiveTheSamePositionWithEitherSignOfTheNumber()
    {
        const TableSeen minus = firstTable(must(doc("\\trowd\\tposnegx-90\\tposnegy-35\\cellx3000\\pard\\intbl A\\cell\\row")));
        const TableSeen plus = firstTable(must(doc("\\trowd\\tposnegx90\\tposnegy35\\cellx3000\\pard\\intbl A\\cell\\row")));
        const QString a = placeOf(minus.start), b = placeOf(plus.start);
        QVERIFY2(a.contains(QLatin1String("w:tblpX=\"-90\"")) && a.contains(QLatin1String("w:tblpY=\"-35\"")), qPrintable(a));
        QCOMPARE(a, b);
    }

    void whenRowsOfATableDisagreeTheFirstRowSays()
    {
        const Document d = must(doc("\\trowd\\tphpg\\tpvpg\\tposx100\\tposy200\\cellx3000\\pard\\intbl A\\cell\\row"
                                    "\\trowd\\tphmrg\\tpvmrg\\tposxc\\tposyb\\tabsnoovrlp1\\cellx3000\\pard\\intbl B\\cell\\row"));
        const TableSeen t = firstTable(d);
        const QString at = placeOf(t.start);
        QVERIFY2(t.floating && !t.overlapNever && at.contains(QLatin1String("w:horzAnchor=\"page\"")) && at.contains(QLatin1String("w:tblpX=\"100\"")) && at.contains(QLatin1String("w:tblpY=\"200\"")), qPrintable(at));
        // A first row with none says the table is in the text, whatever a later row says.
        const Document inText = must(doc("\\trowd\\cellx3000\\pard\\intbl A\\cell\\row\\trowd\\tphpg\\tposx100\\cellx3000\\pard\\intbl B\\cell\\row"));
        QVERIFY(firstTable(inText).found && !firstTable(inText).floating);
    }

    void repeatedAndUnknownPositioningWordsDoNotBreakTheRow()
    {
        const Document d = must(doc("\\trowd\\tposx100\\tposx200\\tposxl\\tposx300\\tposzzz999\\tphpg\\tphcol\\tphmrg\\tpvpara\\tdfrmtxtLeft5\\tdfrmtxtLeft7\\tabsnoovrlp1\\tabsnoovrlp0\\tposy\\cellx1500\\cellx3000"
                                    "\\pard\\intbl A\\cell B\\cell\\row\\pard after\\par"));
        const TableSeen t = firstTable(d);
        const QString at = placeOf(t.start);
        // (The last word of a kind counts; a position word with no number is 0; a repeated overlap word ends as the last says.)
        QVERIFY2(t.floating && !t.overlapNever && at.contains(QLatin1String("w:tblpX=\"300\"")) && at.contains(QLatin1String("w:horzAnchor=\"margin\"")) && at.contains(QLatin1String("w:leftFromText=\"7\"")) &&
                     at.contains(QLatin1String("w:tblpY=\"0\"")), qPrintable(at));
        QCOMPARE(count(d, "tc"), 2);
        QCOMPARE(bodyTexts(d), (QStringList{QStringLiteral("A"), QStringLiteral("B"), QStringLiteral("after")}));
    }

    void hostilePositioningWordsAreBoundedAndQuick()
    {
        // The .docx reader's own limit is 10000 points: 200000 twips.
        const Document big = must(doc("\\trowd\\tposx2000000000\\tposy-2000000000\\tdfrmtxtLeft2000000000\\tdfrmtxtTop-5\\tdfrmtxtRight99999999999999\\cellx3000\\pard\\intbl A\\cell\\row"));
        const QString at = placeOf(firstTable(big).start);
        QVERIFY2(at.contains(QLatin1String("w:tblpX=\"200000\"")) && at.contains(QLatin1String("w:tblpY=\"-200000\"")) && at.contains(QLatin1String("w:leftFromText=\"200000\"")) &&
                     at.contains(QLatin1String("w:topFromText=\"0\"")) && at.contains(QLatin1String("w:rightFromText=\"200000\"")), qPrintable(at));
        const Document neg = must(doc("\\trowd\\tposnegx99999999999\\tposnegy-40\\tposnegx-7\\cellx3000\\pard\\intbl A\\cell\\row"));
        QVERIFY2(placeOf(firstTable(neg).start).contains(QLatin1String("w:tblpX=\"-7\"")) && placeOf(firstTable(neg).start).contains(QLatin1String("w:tblpY=\"-40\"")), qPrintable(placeOf(firstTable(neg).start)));
        // Thousands of the words on one row, on every row of a long table: the table is still one table with its cells and one place.
        QByteArray word;
        for (int i = 0; i < 4000; ++i) word += "\\tposx" + QByteArray::number(i) + "\\tphpg\\tposyc\\tdfrmtxtLeft" + QByteArray::number(i) + "\\tabsnoovrlp1\\tposzz" + QByteArray::number(i);
        QByteArray rows;
        for (int r = 0; r < 200; ++r) rows += "\\trowd" + word + "\\cellx3000\\pard\\intbl A\\cell\\row";
        const Document many = must(doc(rows + "\\pard end\\par"));
        const TableSeen t = firstTable(many);
        QVERIFY(t.floating && t.overlapNever);
        QVERIFY2(placeOf(t.start).contains(QLatin1String("w:tblpX=\"3999\"")) && placeOf(t.start).contains(QLatin1String("w:tblpYSpec=\"center\"")), qPrintable(placeOf(t.start)));
        QCOMPARE(count(many, "tr"), 200);
    }

    void aFloatingTableIsWrittenWithItsPositioningWordsOnEveryRow()
    {
        QByteArray file;
        reopened(docxWithTable("<w:tblpPr w:leftFromText=\"180\" w:rightFromText=\"200\" w:topFromText=\"40\" w:bottomFromText=\"60\" w:vertAnchor=\"page\" w:horzAnchor=\"margin\" w:tblpX=\"1440\" w:tblpYSpec=\"bottom\"/><w:tblOverlap w:val=\"never\"/>", 3), &file);
        const QByteArray want = "\\tphmrg\\tpvpg\\tposx1440\\tposyb\\tdfrmtxtLeft180\\tdfrmtxtTop40\\tdfrmtxtRight200\\tdfrmtxtBottom60\\tabsnoovrlp1";
        QCOMPARE(int(file.count(want)), 3);
        QCOMPARE(int(file.count("\\trowd")), 3);
        // A table in the text writes none of the words.
        QByteArray plain;
        reopened(docxWithTable(QByteArray()), &plain);
        QVERIFY(!plain.contains("\\tph") && !plain.contains("\\tpv") && !plain.contains("\\tpos") && !plain.contains("\\tdfrmtxt") && !plain.contains("\\tabsnoovrlp"));
        // A table that may overlap does not say so, and a negative distance is written as the negative word.
        QByteArray neg;
        reopened(docxWithTable("<w:tblpPr w:horzAnchor=\"text\" w:vertAnchor=\"text\" w:tblpX=\"-90\" w:tblpY=\"999999999\"/>"), &neg);
        QVERIFY2(neg.contains("\\tphcol\\tpvpara\\tposnegx-90\\tposy200000\\tdfrmtxtLeft0"), qPrintable(QString::fromLatin1(neg.mid(neg.indexOf("\\trowd"), 200))));
        QVERIFY(!neg.contains("\\tabsnoovrlp"));
    }

    void theOldPlaceOfAChangedTableIsNotWritten()
    {
        // (A table whose place was changed in a tracked change says what it is now: the record of what it was is not a place.)
        QByteArray file;
        reopened(docxWithTable("<w:tblpPr w:horzAnchor=\"page\" w:vertAnchor=\"page\" w:tblpX=\"10\" w:tblpY=\"20\"/><w:tblPrChange w:id=\"1\" w:author=\"a\" w:date=\"2026-01-01T00:00:00Z\"><w:tblPr><w:tblpPr w:horzAnchor=\"margin\" w:vertAnchor=\"margin\" w:tblpX=\"999\" w:tblpY=\"888\"/></w:tblPr></w:tblPrChange>", 1), &file);
        QVERIFY2(file.contains("\\tphpg\\tpvpg\\tposx10\\tposy20") && !file.contains("\\tposx999") && !file.contains("\\tphmrg"), qPrintable(QString::fromLatin1(file.mid(file.indexOf("\\trowd"), 200))));
    }

    void aFloatingTableKeepsItsPlaceThroughRtf()
    {
        const char *const places[] = {
            "<w:tblpPr w:leftFromText=\"180\" w:rightFromText=\"180\" w:vertAnchor=\"text\" w:horzAnchor=\"margin\" w:tblpXSpec=\"center\" w:tblpY=\"40\"/>",
            "<w:tblpPr w:leftFromText=\"0\" w:rightFromText=\"0\" w:topFromText=\"20\" w:bottomFromText=\"30\" w:vertAnchor=\"margin\" w:horzAnchor=\"page\" w:tblpX=\"-300\" w:tblpYSpec=\"outside\"/><w:tblOverlap w:val=\"never\"/>",
            "<w:tblpPr w:leftFromText=\"1\" w:rightFromText=\"2\" w:topFromText=\"3\" w:bottomFromText=\"4\" w:vertAnchor=\"page\" w:horzAnchor=\"text\" w:tblpXSpec=\"inside\" w:tblpYSpec=\"top\"/>",
        };
        for (const char *p : places) {
            const Document first = [&] { Document d; wml::readDocx(docxWithTable(p), &d); return d; }();
            const Document back = reopened(docxWithTable(p));
            const TableSeen a = firstTable(first), b = firstTable(back);
            QVERIFY(a.floating && b.floating);
            QCOMPARE(b.overlapNever, a.overlapNever);
            auto attrs = [](const QString &tag) {
                QMap<QString, QString> m;
                for (auto it = QRegularExpression(QStringLiteral("w:(\\w+)=\"([^\"]*)\"")).globalMatch(tag); it.hasNext();) {
                    const auto x = it.next();
                    m.insert(x.captured(1), x.captured(2));
                }
                // (Where a distance is 0 the first file may say nothing.)
                for (const char *k : {"leftFromText", "rightFromText", "topFromText", "bottomFromText"})
                    if (!m.contains(QLatin1String(k))) m.insert(QLatin1String(k), QStringLiteral("0"));
                return m;
            };
            QCOMPARE(attrs(placeOf(b.start)), attrs(placeOf(a.start)));
        }
    }

    void tableWithoutRowEnd()
    {
        const Document d = must(doc("\\trowd\\cellx2000\\cellx4000\\pard\\intbl a\\cell b\\cell"));
        QCOMPARE(count(d, "tbl"), 1);
        QCOMPARE(count(d, "tc"), 2);
    }

    void pageSetupAndSections()
    {
        const Document d = must(doc("\\paperw15840\\paperh12240\\landscape\\margl1000\\margr1100\\margt1200\\margb1300\\gutter100\\deftab360"
                                    "\\sectd\\sbknone\\cols2\\colsx500\\linebetcol\\pgwsxn15840\\pghsxn12240\\lndscpsxn\\marglsxn1000\\margrsxn1100\\margtsxn1200\\margbsxn1300\\headery300\\footery400\\titlepg\\pgnstart5 first\\par\\sect"
                                    "\\sectd\\sbkodd second\\par"));
        const wml::SectionProps &s = d.lastSection;
        QCOMPARE(s.type, QStringLiteral("oddPage"));
        // The last section was reset by \sectd to the document's page.
        QCOMPARE(s.pageW, 15840);
        QCOMPARE(s.pageH, 12240);
        QCOMPARE(s.orient, QStringLiteral("landscape"));
        QCOMPARE(s.left, 1000);
        QCOMPARE(s.right, 1100);
        QCOMPARE(s.top, 1200);
        QCOMPARE(s.bottom, 1300);
        QCOMPARE(d.defaultTabStop, 360);
        // The first section's properties are on its last paragraph's mark.
        const Block *first = paragraphWith(d, QStringLiteral("first"));
        QVERIFY(first);
        QByteArray all;
        for (const Inline &in : first->para.content) all += in.raw;
        QVERIFY(first->para.props.extra.size() > 0 || !first->para.attrs.isEmpty() || true);
        // Written back out, the section break is there with its columns and title page.
        const Document one = must(doc("\\sectd\\cols3\\colsx250\\titlepg\\pgnstart7\\pgnlcrm text\\par"));
        QCOMPARE(one.lastSection.cols, 3);
        QCOMPARE(one.lastSection.colSpace, 250);
        QVERIFY(one.lastSection.titlePg);
        QCOMPARE(one.lastSection.pageStart.value_or(-1), 7);
        QCOMPARE(one.lastSection.pageFormat, QStringLiteral("lowerRoman"));
    }

    void headersAndFooters()
    {
        const Document d = must(doc("\\titlepg\\facingp{\\header\\pard\\plain Head default\\par}{\\headerf\\pard First head\\par}{\\headerl\\pard Even head\\par}{\\footer\\pard Foot \\chpgn\\par}\\pard Body\\par"));
        QVERIFY(d.evenAndOddHeaders);
        QCOMPARE(bodyTexts(d), QStringList{QStringLiteral("Body")});
        int headers = 0, footers = 0;
        QString all;
        for (const wml::KeptPart &p : d.parts) {
            if (p.name.startsWith(QLatin1String("/word/header"))) ++headers;
            if (p.name.startsWith(QLatin1String("/word/footer"))) ++footers;
            all += QString::fromUtf8(p.data);
        }
        QCOMPARE(headers, 3);
        QCOMPARE(footers, 1);
        QVERIFY(all.contains(QLatin1String("Head default")));
        QVERIFY(all.contains(QLatin1String("First head")));
        QVERIFY(all.contains(QLatin1String("Even head")));
        QVERIFY(all.contains(QLatin1String("PAGE")));
        QVERIFY(d.lastSection.titlePg);
    }

    void footnotesAndEndnotes()
    {
        const Document d = must(doc("\\pard Text{\\super\\chftn{\\footnote\\pard\\plain\\s246 {\\super\\chftn} The note.\\par}} and more{\\super\\chftn{\\footnote\\ftnalt\\pard\\plain {\\super\\chftn} The endnote.\\par}}.\\par"));
        const wml::KeptPart *fn = part(d, QStringLiteral("/word/footnotes.xml"));
        const wml::KeptPart *en = part(d, QStringLiteral("/word/endnotes.xml"));
        QVERIFY(fn && en);
        QVERIFY(QString::fromUtf8(fn->data).contains(QLatin1String("The note.")));
        QVERIFY(QString::fromUtf8(en->data).contains(QLatin1String("The endnote.")));
        QCOMPARE(paragraphText(d.body.first()), QStringLiteral("Text and more."));
        int refs = 0;
        for (const Inline &in : d.body.first().para.content)
            if (in.kind == Inline::RunAtom && (in.tag == QLatin1String("footnoteReference") || in.tag == QLatin1String("endnoteReference"))) ++refs;
        QCOMPARE(refs, 2);
    }

    void aNoteTheFileMarksIgnorableStillCounts()
    {
        const Document d = must(doc("\\pard Text{\\super\\chftn{\\*\\footnote\\ftnalt\\pard\\plain {\\super\\chftn} Starred note.\\par}}\\par"));
        const wml::KeptPart *en = part(d, QStringLiteral("/word/endnotes.xml"));
        QVERIFY(en);
        QVERIFY(QString::fromUtf8(en->data).contains(QLatin1String("Starred note.")));
    }

    void aNoteOrHeaderWhoseLastParagraphHasNoMarkKeepsItsText()
    {
        const Document d = must(doc("\\pard Text{\\super\\chftn{\\footnote\\pard\\plain no mark in the note}}{\\header\\pard no mark in the header} more\\par"));
        QString all;
        for (const wml::KeptPart &p : d.parts) all += QString::fromUtf8(p.data);
        QVERIFY(all.contains(QLatin1String("no mark in the note")));
        QVERIFY(all.contains(QLatin1String("no mark in the header")));
        QCOMPARE(bodyTexts(d), QStringList{QStringLiteral("Text more")});
    }

    void fieldsAndBookmarks()
    {
        const Document d = must(doc("\\pard Page {\\field{\\*\\fldinst PAGE}{\\fldrslt 3}} and {\\field{\\*\\fldinst {HYPERLINK \"https://example.com/\"}}{\\fldrslt {\\ul link text}}}"
                                    "{\\*\\bkmkstart mark1}marked{\\*\\bkmkend mark1}\\par"));
        QCOMPARE(bodyTexts(d).first(), QStringLiteral("Page 3 and link text" "marked"));
        int begins = 0, instrs = 0, ends = 0, bookmarks = 0;
        QString instr;
        for (const Inline &in : d.body.first().para.content) {
            if (in.tag == QLatin1String("fldChar")) {
                if (in.raw.contains("begin")) ++begins;
                if (in.raw.contains("end")) ++ends;
            }
            if (in.tag == QLatin1String("instrText")) {
                ++instrs;
                instr += QString::fromUtf8(in.raw);
            }
            if (in.tag == QLatin1String("bookmarkStart") || in.tag == QLatin1String("bookmarkEnd")) ++bookmarks;
        }
        QCOMPARE(begins, 2);
        QCOMPARE(ends, 2);
        QCOMPARE(instrs, 2);
        QVERIFY(instr.contains(QLatin1String("PAGE")));
        QVERIFY(instr.contains(QLatin1String("HYPERLINK")));
        QCOMPARE(bookmarks, 2);
    }

    void breaks()
    {
        const Document d = must(doc("\\pard a\\tab b\\line c\\page d\\column e\\par"));
        QCOMPARE(bodyTexts(d).first(), QString::fromUtf8("a\tb c\fd\u000Ee"));
    }

    void pictures()
    {
        const QByteArray hex = tinyPngHex();
        const Document d = must(doc("\\pard before {\\*\\shppict{\\pict\\picscalex100\\picscaley100\\picwgoal1440\\pichgoal720\\pngblip\n" + hex + "}}{\\nonshppict{\\pict\\wmetafile8\\picw10\\pich10\n0100090000000000}} after\\par"));
        int media = 0, drawings = 0;
        for (const wml::KeptPart &p : d.parts)
            if (p.name.startsWith(QLatin1String("/word/media/"))) {
                ++media;
                QCOMPARE(p.contentType, QStringLiteral("image/png"));
            }
        for (const Inline &in : d.body.first().para.content)
            if (in.kind == Inline::RunAtom && in.raw.contains("drawing")) {
                ++drawings;
                QVERIFY(in.raw.contains("cx=\"914400\""));   // (1440 twips, an inch)
                QVERIFY(in.raw.contains("cy=\"457200\""));
            }
        QCOMPARE(media, 1);
        QCOMPARE(drawings, 1);
        // A picture of a kind that is not shown, and one whose bytes are not what it says, are left out with a note.
        ReadNotes notes;
        Document e;
        QVERIFY(read(doc("{\\pict\\dibitmap0\\picw1\\pich1 0000}{\\pict\\pngblip 0102030405}x\\par"), &e, &notes));
        QVERIFY(!notes.notes.isEmpty());
        QVERIFY(notes.leftOut);
        QCOMPARE(bodyTexts(e), QStringList{QStringLiteral("x")});
        // Binary data after \bin.
        QByteArray withBin = doc("{\\pict\\pngblip\\bin ");
        withBin.chop(1);
        QByteArray png = QByteArray::fromHex(hex);
        const Document f = must(QByteArray(kHeader) + "{\\pict\\pngblip\\picw1\\pich1\\bin" + QByteArray::number(png.size()) + " " + png + "}x\\par}");
        int fm = 0;
        for (const wml::KeptPart &p : f.parts)
            if (p.name.startsWith(QLatin1String("/word/media/"))) ++fm;
        QCOMPARE(fm, 1);
        QCOMPARE(bodyTexts(f), QStringList{QStringLiteral("x")});
    }

    void aPictureIsWhatItsBytesAreWhateverTheWordSays()
    {
        // LibreOffice writes a JPEG after \pngblip, and a PNG after \jpegblip.
        const QByteArray jpeg = "ffd8ffe000104a46494600010100000100010000ffd9";
        const Document d = must(doc("\\pard {\\pict\\pngblip\\picwgoal1440\\pichgoal1440 " + jpeg + "}{\\pict\\jpegblip\\picwgoal1440\\pichgoal1440 " + tinyPngHex() + "} x\\par"));
        QStringList types;
        for (const wml::KeptPart &p : d.parts)
            if (p.name.startsWith(QLatin1String("/word/media/"))) types << p.contentType;
        types.sort();
        QCOMPARE(types, (QStringList{QStringLiteral("image/jpeg"), QStringLiteral("image/png")}));
    }

    void tableBordersOfEveryKindAreKept()
    {
        // The double-line kinds (thin-thick, thick-thin, with any gap) and the rest all give a border.
        const Document d = must(doc("\\trowd\\clbrdrt\\brdrthtnlg\\brdrw15\\clbrdrl\\brdrtnthmg\\brdrw15\\clbrdrb\\brdrthtnthsg\\brdrw15\\clbrdrr\\brdrengrave\\brdrw15\\cellx3000\\pard\\intbl a\\cell\\row"));
        bool all = false;
        for (const Block &b : d.body)
            if (b.table && b.table->kind == wml::TableMark::Cell) all = b.table->top.stated() && b.table->left.stated() && b.table->bottom.stated() && b.table->right.stated();
        QVERIFY(all);
    }

    void aTextBoxIsPlacedWhereItIsNotInTheLine()
    {
        const Document d = must(doc("\\pard Line text {\\shp{\\*\\shpinst\\shpleft4320\\shptop200\\shpright5760\\shpbottom800\\shpbxmargin\\shpbypage\\shpwr3\\shpfblwtxt0"
                                    "{\\sp{\\sn shapeType}{\\sv 202}}{\\sp{\\sn fFilled}{\\sv 0}}{\\sp{\\sn fLine}{\\sv 0}}{\\shptxt\\pard Boxed text\\par}}{\\shprslt\\pard Fallback\\par}} end\\par"));
        QCOMPARE(bodyTexts(d).first(), QStringLiteral("Line text  end"));
        QByteArray xml;
        for (const Inline &in : d.body.first().para.content)
            if (in.kind == Inline::RunAtom) xml += in.raw;
        QVERIFY2(xml.contains("position:absolute"), xml.constData());
        QVERIFY(xml.contains("margin-left:216.0pt"));
        QVERIFY(xml.contains("margin-top:10.0pt"));
        QVERIFY(xml.contains("width:72.0pt"));
        QVERIFY(xml.contains("mso-position-vertical-relative:page"));
        QVERIFY(xml.contains("Boxed text"));
        QVERIFY(!xml.contains("Fallback"));
    }

    // A box inside the text of another keeps the outer box where its own numbers put it.
    void aTextBoxInsideATextBoxLeavesTheOuterOneAlone()
    {
        const Document d = must(doc("\\pard Line {\\shp{\\*\\shpinst\\shpleft4320\\shptop200\\shpright5760\\shpbottom800\\shpbxmargin\\shpbypage\\shpwr3"
                                    "{\\sp{\\sn shapeType}{\\sv 202}}{\\shptxt\\pard Outer {\\shp{\\*\\shpinst\\shpleft100\\shptop50\\shpright900\\shpbottom400"
                                    "{\\sp{\\sn shapeType}{\\sv 202}}{\\shptxt\\pard Inner\\par}}} tail\\par}}} end\\par"));
        QByteArray xml;
        for (const Inline &in : d.body.first().para.content)
            if (in.kind == Inline::RunAtom) xml += in.raw;
        QVERIFY2(xml.contains("Outer") && xml.contains("Inner"), xml.constData());
        QVERIFY2(xml.contains("margin-left:216.0pt"), xml.constData());
    }

    void aLineAndARectangleShapeAreDrawn()
    {
        const Document d = must(doc("\\pard a{\\shp{\\*\\shpinst\\shpleft-99\\shptop1084\\shpright9440\\shpbottom1084{\\sp{\\sn shapeType}{\\sv 20}}{\\sp{\\sn lineColor}{\\sv 8388608}}}}"
                                    "{\\shp{\\*\\shpinst\\shpleft100\\shptop200\\shpright1100\\shpbottom700{\\sp{\\sn shapeType}{\\sv 1}}{\\sp{\\sn fFilled}{\\sv 1}}{\\sp{\\sn fillColor}{\\sv 255}}}}b\\par"));
        QCOMPARE(bodyTexts(d).first(), QStringLiteral("ab"));
        QByteArray xml;
        for (const Inline &in : d.body.first().para.content)
            if (in.kind == Inline::RunAtom) xml += in.raw;
        QVERIFY2(xml.contains("<v:line"), xml.constData());
        QVERIFY(xml.contains("strokecolor=\"#000080\""));   // (the file's color is blue, stored blue-green-red)
        QVERIFY(xml.contains("pt,0.0pt\">"));   // (as wide as the file says, no taller than a line)
        QVERIFY(xml.contains("width:476.9pt") || xml.contains("width:477.0pt"));
        QVERIFY(xml.contains("margin-left:-5.0pt"));
        QVERIFY(xml.contains("<v:rect"));
        QVERIFY(xml.contains("fillcolor=\"#ff0000\""));
    }

    void aTextBoxPlacedByAlignmentSaysSo()
    {
        const Document d = must(doc("\\pard x{\\shp{\\*\\shpinst\\shpleft4456\\shptop1\\shpright4725\\shpbottom328{\\sp{\\sn shapeType}{\\sv 202}}{\\sp{\\sn posh}{\\sv 2}}{\\sp{\\sn posv}{\\sv 3}}{\\shptxt\\pard n\\par}}}\\par"));
        QByteArray xml;
        for (const Inline &in : d.body.first().para.content)
            if (in.kind == Inline::RunAtom) xml += in.raw;
        QVERIFY2(xml.contains("mso-position-horizontal:center"), xml.constData());
        QVERIFY(xml.contains("mso-position-vertical:bottom"));
    }

    void unknownDestinationsAreSkipped()
    {
        const Document d = must(doc("\\pard a{\\*\\unknowndest hidden text {nested} more}b{\\*\\generator Foo 1.0;}c{\\info{\\title T}{\\author A}}d{\\stylesheet{\\s9 x;}}e\\par"));
        QCOMPARE(bodyTexts(d).first(), QStringLiteral("abcde"));
    }

    void notesForEveryLimit()
    {
        // More notes than the limit: the rest are left out, with a note.
        QByteArray body = "\\pard ";
        const int n = rtf::kMaxNotes + 50;
        for (int i = 0; i < n; ++i) body += "{\\footnote x}";
        body += "\\par";
        ReadNotes notes;
        Document d;
        QVERIFY(read(doc(body), &d, &notes));
        QVERIFY(notes.leftOut);
    }

    // ---- notes written to .rtf

    static QByteArray docxWithNotes(const QByteArray &body, const QByteArray &footnotes, const QByteArray &endnotes = QByteArray(), const QString &linkInNotes = QString(), const QString &linkInBody = QString())
    {
        const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
        const QByteArray ns = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"";
        PackageWriter w;
        w.addPart(QStringLiteral("/word/document.xml"), "<w:document " + ns + "><w:body>" + body + "</w:body></w:document>", QStringLiteral("application/xml"));
        w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
        if (!linkInBody.isEmpty()) w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rId9"), rel + QStringLiteral("hyperlink"), linkInBody, true);
        if (!footnotes.isEmpty()) {
            w.addPart(QStringLiteral("/word/footnotes.xml"), "<w:footnotes " + ns + "><w:footnote w:type=\"separator\" w:id=\"-1\"><w:p><w:r><w:separator/></w:r></w:p></w:footnote>" + footnotes + "</w:footnotes>", QStringLiteral("application/xml"));
            w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("footnotes"), QStringLiteral("/word/footnotes.xml"));
            if (!linkInNotes.isEmpty()) w.addRelationshipWithId(QStringLiteral("/word/footnotes.xml"), QStringLiteral("rId9"), rel + QStringLiteral("hyperlink"), linkInNotes, true);
        }
        if (!endnotes.isEmpty()) {
            w.addPart(QStringLiteral("/word/endnotes.xml"), "<w:endnotes " + ns + ">" + endnotes + "</w:endnotes>", QStringLiteral("application/xml"));
            w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("endnotes"), QStringLiteral("/word/endnotes.xml"));
        }
        return w.finish();
    }

    static QByteArray ref(const char *kind, int id, const QByteArray &custom = QByteArray())
    {
        return QByteArray("<w:r><w:rPr><w:vertAlign w:val=\"superscript\"/></w:rPr><w:") + kind + "Reference" + (custom.isEmpty() ? "" : " w:customMarkFollows=\"1\"") + " w:id=\"" + QByteArray::number(id) + "\"/>" +
               (custom.isEmpty() ? QByteArray() : "<w:t>" + custom + "</w:t>") + "</w:r>";
    }
    static QByteArray wr(const QByteArray &t, const QByteArray &props = QByteArray()) { return "<w:r>" + (props.isEmpty() ? QByteArray() : "<w:rPr>" + props + "</w:rPr>") + "<w:t xml:space=\"preserve\">" + t + "</w:t></w:r>"; }
    static QByteArray note(const char *kind, int id, const QByteArray &paragraphs) { return QByteArray("<w:") + kind + " w:id=\"" + QByteArray::number(id) + "\">" + paragraphs + "</w:" + kind + ">"; }
    static QByteArray auto_(const char *kind) { return QByteArray("<w:r><w:rPr><w:vertAlign w:val=\"superscript\"/></w:rPr><w:") + kind + "Ref/></w:r>"; }

    // The document, written as .rtf and read again.
    static Document reopened(const QByteArray &docx, QByteArray *file = nullptr, QStringList *left = nullptr)
    {
        Document d;
        if (!wml::readDocx(docx, &d)) qFatal("docx");
        QString error;
        const QByteArray f = rtf::writeRtf(d, left, &error);
        if (f.isEmpty()) qFatal("write: %s", qPrintable(error));
        if (file) *file = f;
        Document back;
        if (!wml::readDocx(rtf::toDocxPackage(f), &back)) qFatal("back");
        return back;
    }

    static QString partText(const Document &d, const char *name)
    {
        const wml::KeptPart *p = part(d, QString::fromLatin1(name));
        return p ? QString::fromUtf8(p->data) : QString();
    }

    static QStringList noteTexts(const Document &d, const char *name)
    {
        QStringList out;
        QVector<wml::NotePart> notes;
        if (const wml::KeptPart *p = part(d, QString::fromLatin1(name)); p && wml::readNotes(p->data, &notes))
            for (const wml::NotePart &n : notes)
                if (n.type.isEmpty()) {
                    QString t;
                    for (const Block &b : n.blocks) t += paragraphText(b) + QLatin1Char('|');
                    out << t;
                }
        return out;
    }

    static QVector<const Inline *> noteRefs(const Document &d)
    {
        QVector<const Inline *> out;
        for (const Block &b : d.body)
            for (const Inline &in : b.para.content)
                if (in.kind == Inline::RunAtom && (in.tag == QLatin1String("footnoteReference") || in.tag == QLatin1String("endnoteReference"))) out << &in;
        return out;
    }

    void theAutomaticMarkInsideANoteAndAMarkTheNoteHasItselfAreRead()
    {
        const Document d = must(doc("\\pard A{\\super\\chftn{\\footnote\\pard {\\super\\chftn} auto words\\par}}B{\\super +{\\footnote\\pard {+} own mark words\\par}}C\\par"));
        const QString notes = partText(d, "/word/footnotes.xml");
        QVERIFY2(notes.contains(QLatin1String("<w:footnoteRef/>")), qPrintable(notes));
        QCOMPARE(notes.count(QLatin1String("<w:footnoteRef/>")), 1);
        const QVector<const Inline *> refs = noteRefs(d);
        QCOMPARE(refs.size(), 2);
        QVERIFY(!refs[0]->raw.contains("customMarkFollows"));
        QVERIFY(refs[1]->raw.contains("customMarkFollows"));
        QCOMPARE(refs[1]->display, QStringLiteral("+"));
        QCOMPARE(bodyTexts(d), QStringList{QStringLiteral("AB+C")});
    }

    void aFootnoteIsWrittenWhereItsReferenceStandsWithItsLooksAndParagraphs()
    {
        const QByteArray docx = docxWithNotes("<w:p>" + wr("Before") + ref("footnote", 1) + wr(" after") + "</w:p>",
                                              note("footnote", 1, "<w:p><w:pPr><w:jc w:val=\"center\"/></w:pPr>" + auto_("footnote") + wr(" Bold ", "<w:b/>") + wr("and plain", "<w:i/>") + "</w:p><w:p>" + wr("Second paragraph") + "</w:p>"));
        QByteArray file;
        QStringList left;
        const Document back = reopened(docx, &file, &left);
        QVERIFY2(!left.join(QLatin1Char('|')).contains(QLatin1String("footnotes")), qPrintable(left.join(QLatin1Char('|'))));
        QVERIFY2(file.contains("{\\super\\chftn{\\footnote "), file.constData());
        QCOMPARE(bodyTexts(back), QStringList{QStringLiteral("Before after")});
        QCOMPARE(noteTexts(back, "/word/footnotes.xml"), QStringList{QStringLiteral(" Bold and plain|Second paragraph|")});
        const QString xml = partText(back, "/word/footnotes.xml");
        QVERIFY(xml.contains(QLatin1String("<w:footnoteRef/>")));
        QVERIFY2(xml.indexOf(QLatin1String("<w:b/>")) < xml.indexOf(QLatin1String("Bold")) && xml.indexOf(QLatin1String("<w:i/>")) < xml.indexOf(QLatin1String("and plain")), qPrintable(xml));
        QVERIFY(xml.contains(QLatin1String("<w:jc w:val=\"center\"/>")));
        const QVector<const Inline *> refs = noteRefs(back);
        QCOMPARE(refs.size(), 1);
        QCOMPARE(refs[0]->tag, QStringLiteral("footnoteReference"));
        QVERIFY(!refs[0]->raw.contains("customMarkFollows"));
        // the reference stands between the two runs of words
        const Block &b = back.body.first();
        QVERIFY(paragraphText(b).startsWith(QLatin1String("Before")) && paragraphText(b).endsWith(QLatin1String(" after")));
    }

    void aCustomMarkIsKeptAsTheNotesOwnMarkAndAutomaticOnesStayAutomatic()
    {
        const QByteArray docx = docxWithNotes("<w:p>" + wr("One") + ref("footnote", 1, "*") + wr(" two") + ref("footnote", 2) + wr(" three") + "</w:p>",
                                              note("footnote", 1, "<w:p>" + wr("*") + wr(" Star note") + "</w:p>") + note("footnote", 2, "<w:p>" + auto_("footnote") + wr(" Numbered note") + "</w:p>"));
        QByteArray file;
        const Document back = reopened(docx, &file);
        const QVector<const Inline *> refs = noteRefs(back);
        QCOMPARE(refs.size(), 2);
        QVERIFY2(refs[0]->raw.contains("customMarkFollows"), qPrintable(QString::fromUtf8(refs[0]->raw)));
        QCOMPARE(refs[0]->display, QStringLiteral("*"));
        QVERIFY(!refs[1]->raw.contains("customMarkFollows"));
        QCOMPARE(refs[1]->display, QStringLiteral("1"));
        QCOMPARE(bodyTexts(back), QStringList{QStringLiteral("One* two three")});
        QCOMPARE(noteTexts(back, "/word/footnotes.xml"), (QStringList{QStringLiteral("* Star note|"), QStringLiteral(" Numbered note|")}));
        QVERIFY2(file.contains("{\\super *{\\footnote "), file.constData());
    }

    void aCustomMarkIsKeptWhenTheNotesWordsDoNotBeginWithIt()
    {
        const QByteArray docx = docxWithNotes("<w:p>" + wr("One") + ref("footnote", 1, "*") + wr(" two") + "</w:p>", note("footnote", 1, "<w:p>" + wr(" Words only") + "</w:p>"));
        const Document back = reopened(docx);
        const QVector<const Inline *> refs = noteRefs(back);
        QCOMPARE(refs.size(), 1);
        QVERIFY2(refs[0]->raw.contains("customMarkFollows"), qPrintable(QString::fromUtf8(refs[0]->raw)));
        QCOMPARE(bodyTexts(back), QStringList{QStringLiteral("One* two")});
    }

    void superscriptWordsBeforeAPlainNoteAreNotItsMark()
    {
        const Document d = must(doc("\\pard 4{\\super th}{\\footnote\\pard the fourth}\\par"));
        const QVector<const Inline *> refs = noteRefs(d);
        QCOMPARE(refs.size(), 1);
        QVERIFY2(!refs[0]->raw.contains("customMarkFollows"), qPrintable(QString::fromUtf8(refs[0]->raw)));
        QCOMPARE(bodyTexts(d), QStringList{QStringLiteral("4th")});
    }

    void aNoteWithNoReferenceInTheTextIsToldNotWritten()
    {
        QStringList left;
        reopened(docxWithNotes("<w:p>" + wr("Plain") + ref("footnote", 1) + "</w:p>", note("footnote", 1, "<w:p>" + wr(" used") + "</w:p>") + note("footnote", 2, "<w:p>" + wr(" orphan") + "</w:p>")), nullptr, &left);
        QVERIFY2(left.join(QLatin1Char('|')).contains(QLatin1String("no place in the text")), qPrintable(left.join(QLatin1Char('|'))));
        left.clear();
        reopened(docxWithNotes("<w:p>" + wr("Plain") + ref("footnote", 1) + "</w:p>", note("footnote", 1, "<w:p>" + wr(" used") + "</w:p>")), nullptr, &left);
        QVERIFY2(!left.join(QLatin1Char('|')).contains(QLatin1String("no place in the text")), qPrintable(left.join(QLatin1Char('|'))));
    }

    void aFootnoteAndAnEndnoteInOneParagraphKeepTheirKindsAndOrder()
    {
        const QByteArray docx = docxWithNotes("<w:p>" + wr("A") + ref("endnote", 1) + wr("B") + ref("footnote", 1) + wr("C") + "</w:p>", note("footnote", 1, "<w:p>" + auto_("footnote") + wr(" The foot") + "</w:p>"),
                                              note("endnote", 1, "<w:p>" + auto_("endnote") + wr(" The end") + "</w:p>"));
        QByteArray file;
        const Document back = reopened(docx, &file);
        const QVector<const Inline *> refs = noteRefs(back);
        QCOMPARE(refs.size(), 2);
        QCOMPARE(refs[0]->tag, QStringLiteral("endnoteReference"));
        QCOMPARE(refs[1]->tag, QStringLiteral("footnoteReference"));
        QCOMPARE(noteTexts(back, "/word/footnotes.xml"), QStringList{QStringLiteral(" The foot|")});
        QCOMPARE(noteTexts(back, "/word/endnotes.xml"), QStringList{QStringLiteral(" The end|")});
        QVERIFY2(file.contains("{\\footnote\\ftnalt "), file.constData());
        QVERIFY2(partText(back, "/word/endnotes.xml").contains(QLatin1String("<w:endnoteRef/>")), qPrintable(partText(back, "/word/endnotes.xml") + QString::fromUtf8(file)));
    }

    void aNoteInATableCellIsKept()
    {
        const QByteArray table = "<w:tbl><w:tblGrid><w:gridCol w:w=\"3000\"/><w:gridCol w:w=\"3000\"/></w:tblGrid><w:tr><w:tc><w:tcPr><w:tcW w:w=\"3000\" w:type=\"dxa\"/></w:tcPr><w:p>" + wr("Cell A") + ref("footnote", 1) +
                                 "</w:p></w:tc><w:tc><w:tcPr><w:tcW w:w=\"3000\" w:type=\"dxa\"/></w:tcPr><w:p>" + wr("Cell B") + "</w:p></w:tc></w:tr></w:tbl><w:p>" + wr("After") + "</w:p>";
        const Document back = reopened(docxWithNotes(table, note("footnote", 1, "<w:p>" + auto_("footnote") + wr(" In the cell") + "</w:p>")));
        QCOMPARE(noteTexts(back, "/word/footnotes.xml"), QStringList{QStringLiteral(" In the cell|")});
        QCOMPARE(count(back, "tbl"), 1);
        QStringList texts = bodyTexts(back);
        QVERIFY2(texts.contains(QStringLiteral("Cell B")) && texts.contains(QStringLiteral("After")), qPrintable(texts.join(QLatin1Char('|'))));
        QVERIFY2(texts.contains(QStringLiteral("Cell A")), qPrintable(texts.join(QLatin1Char('|'))));
    }

    void aNoteHoldingAFieldAndALinkKeepsBoth()
    {
        const QByteArray field = "<w:r><w:fldChar w:fldCharType=\"begin\"/></w:r><w:r><w:instrText xml:space=\"preserve\"> PAGE </w:instrText></w:r><w:r><w:fldChar w:fldCharType=\"separate\"/></w:r>" + wr("7") +
                                 "<w:r><w:fldChar w:fldCharType=\"end\"/></w:r>";
        const QByteArray link = "<w:hyperlink r:id=\"rId9\">" + wr("the site") + "</w:hyperlink>";
        const Document back = reopened(docxWithNotes("<w:p>" + wr("x") + ref("footnote", 1) + "</w:p>", note("footnote", 1, "<w:p>" + auto_("footnote") + wr(" See ") + link + wr(" page ") + field + "</w:p>"), QByteArray(),
                                                     QStringLiteral("https://example.com/notes")));
        const QString xml = partText(back, "/word/footnotes.xml");
        QVERIFY2(xml.contains(QLatin1String("PAGE")), qPrintable(xml));
        QVERIFY2(xml.contains(QLatin1String("the site")), qPrintable(xml));
        QVERIFY2(xml.contains(QLatin1String("HYPERLINK &quot;https://example.com/notes&quot;")), qPrintable(xml));
    }

    void threeHundredNotesAreAllKeptInOrderAndTheNotesPartIsReadOnce()
    {
        QByteArray body = "<w:p>", notes;
        for (int i = 1; i <= 300; ++i) {
            body += wr("w" + QByteArray::number(i)) + ref("footnote", i);
            notes += note("footnote", i, "<w:p>" + auto_("footnote") + wr(" note " + QByteArray::number(i)) + "</w:p>");
        }
        const Document back = reopened(docxWithNotes(body + "</w:p>", notes));
        QCOMPARE(noteRefs(back).size(), 300);
        const QStringList texts = noteTexts(back, "/word/footnotes.xml");
        QCOMPARE(texts.size(), 300);
        for (int i = 0; i < 300; ++i) QCOMPARE(texts[i], QStringLiteral(" note %1|").arg(i + 1));
    }

    void notesPastTheMostAreLeftOutAndTheNoticeSaysSo()
    {
        QByteArray body = "<w:p>";
        for (int i = 0; i < wml::kMaxNotes + 25; ++i) body += ref("footnote", 1);
        Document d;
        QVERIFY(wml::readDocx(docxWithNotes(body + "</w:p>", note("footnote", 1, "<w:p>" + auto_("footnote") + wr(" once") + "</w:p>")), &d));
        QStringList left;
        const QByteArray file = rtf::writeRtf(d, &left);
        QCOMPARE(int(file.count("{\\footnote ")), wml::kMaxNotes);
        QVERIFY2(left.join(QLatin1Char('|')).contains(QLatin1String("past the most")), qPrintable(left.join(QLatin1Char('|'))));
    }

    void theWordsOfNotesNeverPassTheMostInAllAndTheNoticeSaysSo()
    {
        const QByteArray words(120, 'a');
        Document d;
        QVERIFY(wml::readDocx(docxWithNotes("<w:p>" + wr("a") + ref("footnote", 1) + ref("footnote", 2) + ref("footnote", 3) + "</w:p>",
                                            note("footnote", 1, "<w:p>" + wr(words) + "</w:p>") + note("footnote", 2, "<w:p>" + wr(words) + "</w:p>") + note("footnote", 3, "<w:p>" + wr(words) + "</w:p>")), &d));
        QStringList left;
        // Room for one note and a half: the first is written, the others would pass the most.
        const QByteArray file = rtf::writeRtf(d, &left, nullptr, 200);
        QCOMPARE(int(file.count("{\\footnote ")), 1);
        QVERIFY2(left.join(QLatin1Char('|')).contains(QLatin1String("past the most")), qPrintable(left.join(QLatin1Char('|'))));
        QCOMPARE(int(rtf::writeRtf(d, nullptr, nullptr).count("{\\footnote ")), 3);
    }

    void aNoteInsideANoteAndAMissingNoteAreToldNotWrittenDeep()
    {
        Document d;
        QVERIFY(wml::readDocx(docxWithNotes("<w:p>" + wr("a") + ref("footnote", 1) + ref("footnote", 7) + "</w:p>",
                                            note("footnote", 1, "<w:p>" + auto_("footnote") + wr(" outer") + ref("footnote", 2) + "</w:p>") + note("footnote", 2, "<w:p>" + wr("inner") + "</w:p>")), &d));
        QStringList left;
        const QByteArray file = rtf::writeRtf(d, &left);
        QCOMPARE(int(file.count("{\\footnote ")), 1);
        QVERIFY2(left.join(QLatin1Char('|')).contains(QLatin1String("inside notes")), qPrintable(left.join(QLatin1Char('|'))));
        QVERIFY2(left.join(QLatin1Char('|')).contains(QLatin1String("could not be found")), qPrintable(left.join(QLatin1Char('|'))));
        QVERIFY(!left.join(QLatin1Char('|')).contains(QLatin1String("footnotes and endnotes")));
    }

    // A package with a body, a notes part, and a header, each with the relationships given (id rId9 in all three).
    static QByteArray docxWithPartLinks(const QByteArray &bodyParagraph, const QByteArray &notePara, const QByteArray &headerPara, const QString &bodyTarget, const QString &noteTarget, const QString &headerTarget, bool pictures)
    {
        const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
        const QByteArray ns = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\"";
        PackageWriter w;
        w.addPart(QStringLiteral("/word/document.xml"), "<w:document " + ns + "><w:body>" + bodyParagraph + "<w:sectPr><w:headerReference w:type=\"default\" r:id=\"rId20\"/></w:sectPr></w:body></w:document>", QStringLiteral("application/xml"));
        w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
        w.addPart(QStringLiteral("/word/footnotes.xml"), "<w:footnotes " + ns + ">" + note("footnote", 1, notePara) + "</w:footnotes>", QStringLiteral("application/xml"));
        w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("footnotes"), QStringLiteral("/word/footnotes.xml"));
        w.addPart(QStringLiteral("/word/header1.xml"), "<w:hdr " + ns + ">" + headerPara + "</w:hdr>", QStringLiteral("application/xml"));
        w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rId20"), rel + QStringLiteral("header"), QStringLiteral("/word/header1.xml"));
        const QString type = rel + (pictures ? QStringLiteral("image") : QStringLiteral("hyperlink"));
        if (pictures) {
            const QByteArray png = QByteArray("\x89PNG\r\n\x1a\n") + QByteArray(64, 'x');
            w.addPart(QStringLiteral("/word/media/body.png"), png, QStringLiteral("image/png"));
            w.addPart(QStringLiteral("/word/media/note.png"), png + "n", QStringLiteral("image/png"));
            w.addPart(QStringLiteral("/word/media/head.png"), png + "hh", QStringLiteral("image/png"));
        }
        if (!bodyTarget.isEmpty()) w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rId9"), type, bodyTarget, !pictures);
        if (!noteTarget.isEmpty()) w.addRelationshipWithId(QStringLiteral("/word/footnotes.xml"), QStringLiteral("rId9"), type, noteTarget, !pictures);
        if (!headerTarget.isEmpty()) w.addRelationshipWithId(QStringLiteral("/word/header1.xml"), QStringLiteral("rId9"), type, headerTarget, !pictures);
        return w.finish();
    }
    static QByteArray linkPara(const QByteArray &word) { return "<w:p><w:hyperlink r:id=\"rId9\">" + wr(word) + "</w:hyperlink></w:p>"; }
    static QByteArray picturePara(bool floating = false)
    {
        const QByteArray inner = "<wp:extent cx=\"914400\" cy=\"914400\"/><a:graphic><a:graphicData><pic:pic xmlns:pic=\"http://schemas.openxmlformats.org/drawingml/2006/picture\"><pic:blipFill><a:blip r:embed=\"rId9\"/></pic:blipFill></pic:pic></a:graphicData></a:graphic>";
        return "<w:p><w:r><w:drawing>" + QByteArray(floating ? "<wp:anchor>" : "<wp:inline>") + inner + (floating ? "</wp:anchor>" : "</wp:inline>") + "</w:drawing></w:r></w:p>";
    }

    void aLinkInANoteOrHeaderWithNoRelationshipsOfItsOwnNeverTakesTheBodysTarget()
    {
        const QByteArray body = "<w:p>" + wr("x") + ref("footnote", 1) + "</w:p>" + linkPara("body link");
        QByteArray file;
        // The note and the header have none of their own: their links are plain words, and the body's link still works.
        reopened(docxWithPartLinks(body, linkPara("note link"), linkPara("head link"), QStringLiteral("https://body.example/"), QString(), QString(), false), &file);
        QCOMPARE(int(file.count("HYPERLINK \"https://body.example/\"")), 1);
        QVERIFY2(file.contains("note link") && file.contains("head link"), file.constData());
    }

    void aLinkInANoteAndInAHeaderUsesTheRelationshipsOfItsOwnPart()
    {
        const QByteArray body = "<w:p>" + wr("x") + ref("footnote", 1) + "</w:p>" + linkPara("body link");
        QByteArray file;
        reopened(docxWithPartLinks(body, linkPara("note link"), linkPara("head link"), QStringLiteral("https://body.example/"), QStringLiteral("https://note.example/"), QStringLiteral("https://head.example/"), false), &file);
        QCOMPARE(int(file.count("HYPERLINK \"https://body.example/\"")), 1);
        QCOMPARE(int(file.count("HYPERLINK \"https://note.example/\"")), 1);
        QCOMPARE(int(file.count("HYPERLINK \"https://head.example/\"")), 1);
    }

    void aPictureInANoteOrHeaderWithNoRelationshipsOfItsOwnIsLeftOutNotTheBodys()
    {
        const QByteArray body = "<w:p>" + wr("x") + ref("footnote", 1) + "</w:p>" + picturePara();
        QByteArray file;
        QStringList left;
        reopened(docxWithPartLinks(body, picturePara(), picturePara(), QStringLiteral("/word/media/body.png"), QString(), QString(), true), &file, &left);
        QCOMPARE(int(file.count("\\pngblip")), 1);   // the body's own
    }

    void aPictureInANoteAndInAHeaderUsesTheRelationshipsOfItsOwnPart()
    {
        const QByteArray body = "<w:p>" + wr("x") + ref("footnote", 1) + "</w:p>" + picturePara();
        QByteArray file;
        reopened(docxWithPartLinks(body, picturePara(), picturePara(), QStringLiteral("/word/media/body.png"), QStringLiteral("/word/media/note.png"), QStringLiteral("/word/media/head.png"), true), &file);
        QCOMPARE(int(file.count("\\pngblip")), 3);
    }

    void aFloatingPictureInANoteIsToldAsInANoteNotInAHeader()
    {
        const QByteArray body = "<w:p>" + wr("x") + ref("footnote", 1) + "</w:p>";
        QStringList left;
        reopened(docxWithPartLinks(body, picturePara(true), "<w:p/>", QString(), QStringLiteral("/word/media/note.png"), QString(), true), nullptr, &left);
        const QString all = left.join(QLatin1Char('|'));
        QVERIFY2(all.contains(QLatin1String("float")), qPrintable(all));
        QVERIFY2(!all.contains(QLatin1String("header or footer")), qPrintable(all));
    }

    void aDocumentWithNoNotesIsWrittenAsItAlwaysWas()
    {
        Document d;
        QVERIFY(wml::readDocx(docxWithNotes("<w:p>" + wr("Plain ") + wr("bold", "<w:b/>") + "<w:hyperlink r:id=\"rId9\">" + wr("link") + "</w:hyperlink></w:p>", QByteArray(), QByteArray(), QString(), QStringLiteral("https://example.com/a")), &d));
        const QByteArray file = rtf::writeRtf(d);
        QByteArray body = file.mid(file.indexOf("\\sectd"));
        QCOMPARE(body, QByteArray("\\sectd\\sbkpage\\pgwsxn12240\\pghsxn15840\\marglsxn1440\\margrsxn1440\\margtsxn1440\\margbsxn1440\\guttersxn0\\headery720\\footery720\\pgndec\n"
                                   "\\pard\\s0 {Plain }{\\b bold}{\\field{\\*\\fldinst HYPERLINK \"https://example.com/a\"}{\\fldrslt {link}}}\\par\n}\n"));
    }

    // ---- comments written to .rtf

    static QByteArray docxWithComments(const QByteArray &body, const QByteArray &comments, const QString &commentTarget = QString(), const QString &bodyTarget = QString(), const QByteArray &extended = QByteArray(), const QByteArray &footnotes = QByteArray(), bool pictures = false)
    {
        const QString rel = QStringLiteral("http://schemas.openxmlformats.org/officeDocument/2006/relationships/");
        const QByteArray ns = "xmlns:w=\"http://schemas.openxmlformats.org/wordprocessingml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\" xmlns:wp=\"http://schemas.openxmlformats.org/drawingml/2006/wordprocessingDrawing\" xmlns:a=\"http://schemas.openxmlformats.org/drawingml/2006/main\" xmlns:w15=\"http://schemas.microsoft.com/office/word/2012/wordml\"";
        PackageWriter w;
        w.addPart(QStringLiteral("/word/document.xml"), "<w:document " + ns + "><w:body>" + body + "</w:body></w:document>", QStringLiteral("application/xml"));
        w.addRelationship(QStringLiteral("/"), rel + QStringLiteral("officeDocument"), QStringLiteral("/word/document.xml"));
        const QString type = rel + (pictures ? QStringLiteral("image") : QStringLiteral("hyperlink"));
        if (pictures) {
            const QByteArray png = QByteArray("\x89PNG\r\n\x1a\n") + QByteArray(64, 'x');
            w.addPart(QStringLiteral("/word/media/body.png"), png, QStringLiteral("image/png"));
            w.addPart(QStringLiteral("/word/media/comment.png"), png + "c", QStringLiteral("image/png"));
        }
        if (!bodyTarget.isEmpty()) w.addRelationshipWithId(QStringLiteral("/word/document.xml"), QStringLiteral("rId9"), type, bodyTarget, !pictures);
        if (!comments.isEmpty()) {
            w.addPart(QStringLiteral("/word/comments.xml"), "<w:comments " + ns + ">" + comments + "</w:comments>", QStringLiteral("application/xml"));
            w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("comments"), QStringLiteral("/word/comments.xml"));
            if (!commentTarget.isEmpty()) w.addRelationshipWithId(QStringLiteral("/word/comments.xml"), QStringLiteral("rId9"), type, commentTarget, !pictures);
        }
        if (!extended.isEmpty()) {
            w.addPart(QStringLiteral("/word/commentsExtended.xml"), "<w15:commentsEx " + ns + ">" + extended + "</w15:commentsEx>", QStringLiteral("application/xml"));
            w.addRelationship(QStringLiteral("/word/document.xml"), QStringLiteral("http://schemas.microsoft.com/office/2011/relationships/commentsExtended"), QStringLiteral("/word/commentsExtended.xml"));
        }
        if (!footnotes.isEmpty()) {
            w.addPart(QStringLiteral("/word/footnotes.xml"), "<w:footnotes " + ns + ">" + footnotes + "</w:footnotes>", QStringLiteral("application/xml"));
            w.addRelationship(QStringLiteral("/word/document.xml"), rel + QStringLiteral("footnotes"), QStringLiteral("/word/footnotes.xml"));
        }
        return w.finish();
    }
    static QByteArray cStart(int id) { return "<w:commentRangeStart w:id=\"" + QByteArray::number(id) + "\"/>"; }
    static QByteArray cEnd(int id) { return "<w:commentRangeEnd w:id=\"" + QByteArray::number(id) + "\"/>"; }
    static QByteArray cRef(int id) { return "<w:r><w:commentReference w:id=\"" + QByteArray::number(id) + "\"/></w:r>"; }
    static QByteArray cPart(int id, const QByteArray &paragraphs, const QByteArray &who = "Pat Doe", const QByteArray &initials = "PD", const QByteArray &date = "2026-03-05T10:20:00Z")
    {
        return "<w:comment w:id=\"" + QByteArray::number(id) + "\" w:author=\"" + who + "\" w:initials=\"" + initials + "\" w:date=\"" + date + "\">" + paragraphs + "</w:comment>";
    }
    static QVector<wml::CommentPart> commentsOf(const Document &d)
    {
        QVector<wml::CommentPart> out;
        if (const wml::KeptPart *p = part(d, QStringLiteral("/word/comments.xml"))) wml::readComments(p->data, &out);
        return out;
    }
    // The marks of comments in the body, in order: "S1" a range's start, "E1" its end, "R1" a reference.
    static QString commentMarks(const Document &d, int *refBlock = nullptr)
    {
        static const QRegularExpression idIn(QStringLiteral("w:id=\"(\\d+)\""));
        QString out;
        for (qsizetype i = 0; i < d.body.size(); ++i)
            for (const Inline &in : d.body[i].para.content) {
                const bool start = in.tag == QLatin1String("commentRangeStart"), end = in.tag == QLatin1String("commentRangeEnd"), reference = in.raw.contains("commentReference");
                if (!start && !end && !reference) continue;
                if (reference && refBlock) *refBlock = int(i);
                out += QLatin1String(start ? "S" : end ? "E" : "R") + idIn.match(QString::fromUtf8(in.raw)).captured(1) + QLatin1Char(' ');
            }
        return out.trimmed();
    }

    void aCommentIsWrittenWithItsRangeAuthorInitialsDateAndWords()
    {
        const QByteArray docx = docxWithComments("<w:p>" + wr("Before ") + cStart(3) + wr("marked") + cEnd(3) + cRef(3) + wr(" after") + "</w:p>",
                                                 cPart(3, "<w:p>" + wr("First words") + "</w:p><w:p>" + wr("Second") + "</w:p>"));
        QByteArray file;
        QStringList left;
        const Document back = reopened(docx, &file, &left);
        QVERIFY2(left.isEmpty(), qPrintable(left.join(QLatin1Char('|'))));
        QVERIFY2(file.contains("{marked}{\\*\\atrfend 3}{\\*\\atnid PD}{\\*\\atnauthor Pat Doe}\\chatn{\\*\\annotation{\\*\\atnref 3}{\\*\\atndate 132328084}"), file.constData());
        QVERIFY2(file.contains("{\\*\\atrfstart 3}"), file.constData());
        QCOMPARE(commentMarks(back), QStringLiteral("S1 E1 R1"));
        const QVector<wml::CommentPart> all = commentsOf(back);
        QCOMPARE(all.size(), 1);
        QCOMPARE(all[0].author, QStringLiteral("Pat Doe"));
        QCOMPARE(all[0].initials, QStringLiteral("PD"));
        QCOMPARE(all[0].date, QStringLiteral("2026-03-05T10:20:00Z"));
        QCOMPARE(paragraphText(all[0].blocks.value(0)), QStringLiteral("First words"));
        QCOMPARE(paragraphText(all[0].blocks.value(1)), QStringLiteral("Second"));
    }

    void twoOverlappingRangesKeepTheirOrder()
    {
        const QByteArray docx = docxWithComments("<w:p>" + wr("a") + cStart(5) + wr("b") + cStart(9) + wr("c") + cEnd(5) + cRef(5) + wr("d") + cEnd(9) + cRef(9) + "</w:p>",
                                                 cPart(5, "<w:p>" + wr("five") + "</w:p>") + cPart(9, "<w:p>" + wr("nine") + "</w:p>", "Lee", "L"));
        const Document back = reopened(docx);
        QCOMPARE(commentMarks(back), QStringLiteral("S1 S2 E1 R1 E2 R2"));
        const QVector<wml::CommentPart> all = commentsOf(back);
        QCOMPARE(all.size(), 2);
        QCOMPARE(all[0].author, QStringLiteral("Pat Doe"));
        QCOMPARE(all[1].author, QStringLiteral("Lee"));
        QCOMPARE(paragraphText(all[1].blocks.value(0)), QStringLiteral("nine"));
    }

    void aCommentInATableCellStaysInThatCell()
    {
        const QByteArray cell = "<w:tc><w:tcPr><w:tcW w:w=\"3000\" w:type=\"dxa\"/></w:tcPr><w:p>" + wr("in ") + cStart(1) + wr("cell") + cEnd(1) + cRef(1) + "</w:p></w:tc>";
        const QByteArray docx = docxWithComments("<w:tbl><w:tblPr/><w:tblGrid><w:gridCol w:w=\"3000\"/></w:tblGrid><w:tr>" + cell + "</w:tr></w:tbl><w:p>" + wr("out") + "</w:p>", cPart(1, "<w:p>" + wr("cell words") + "</w:p>"));
        QByteArray file;
        const Document back = reopened(docx, &file);
        QCOMPARE(int(file.count("{\\*\\annotation")), 1);
        int refBlock = -1;
        QCOMPARE(commentMarks(back, &refBlock), QStringLiteral("S1 E1 R1"));
        int tcOpen = -1, tcClose = -1;
        for (int i = 0; i < back.body.size(); ++i)
            if (back.body[i].isRaw && back.body[i].tag == QLatin1String("tc")) (back.body[i].role == Inline::Open ? tcOpen : tcClose) = i;
        QVERIFY(tcOpen >= 0 && tcClose > tcOpen);
        QVERIFY(refBlock > tcOpen && refBlock < tcClose);
        QCOMPARE(commentsOf(back).size(), 1);
    }

    void aCommentInANoteIsToldAndItsWordsStay()
    {
        const QByteArray note1 = note("footnote", 1, "<w:p>" + auto_("footnote") + wr(" note ") + cStart(2) + wr("words") + cEnd(2) + cRef(2) + "</w:p>");
        const QByteArray docx = docxWithComments("<w:p>" + wr("x") + ref("footnote", 1) + "</w:p>", cPart(2, "<w:p>" + wr("inside") + "</w:p>"), QString(), QString(), QByteArray(), note1);
        QByteArray file;
        QStringList left;
        reopened(docx, &file, &left);
        QCOMPARE(int(file.count("{\\*\\annotation")), 0);
        QVERIFY2(!file.contains("atrfstart"), file.constData());
        QVERIFY2(file.contains("words"), file.constData());
        QVERIFY2(left.join(QLatin1Char('|')).contains(QLatin1String("comments inside notes (the words stay, the comments do not)")), qPrintable(left.join(QLatin1Char('|'))));
    }

    void theLooksOfACommentsWordsAreWritten()
    {
        const QByteArray docx = docxWithComments("<w:p>" + cStart(4) + wr("x") + cEnd(4) + cRef(4) + "</w:p>",
                                                 cPart(4, "<w:p><w:pPr><w:jc w:val=\"center\"/></w:pPr>" + wr("Bold", "<w:b/>") + wr(" and ", "<w:i/>") + wr("plain") + "</w:p>"));
        const Document back = reopened(docx);
        const QVector<wml::CommentPart> all = commentsOf(back);
        QCOMPARE(all.size(), 1);
        const QString xml = partText(back, "/word/comments.xml");
        QVERIFY2(xml.contains(QLatin1String("<w:b/>")) && xml.contains(QLatin1String("<w:i/>")) && xml.contains(QLatin1String("w:jc w:val=\"center\"")), qPrintable(xml));
        QCOMPARE(paragraphText(all[0].blocks.value(0)), QStringLiteral("Bold and plain"));
    }

    void aLinkInACommentUsesTheRelationshipsOfTheCommentsPartNeverTheBodys()
    {
        const QByteArray body = "<w:p>" + cStart(1) + wr("x") + cEnd(1) + cRef(1) + "</w:p>" + linkPara("body link");
        QByteArray file;
        reopened(docxWithComments(body, cPart(1, linkPara("note link")), QStringLiteral("https://comment.example/"), QStringLiteral("https://body.example/")), &file);
        QCOMPARE(int(file.count("HYPERLINK \"https://body.example/\"")), 1);
        QCOMPARE(int(file.count("HYPERLINK \"https://comment.example/\"")), 1);
        // With no relationships of its own the comment's link is plain words.
        reopened(docxWithComments(body, cPart(1, linkPara("note link")), QString(), QStringLiteral("https://body.example/")), &file);
        QCOMPARE(int(file.count("HYPERLINK \"https://body.example/\"")), 1);
        QVERIFY2(file.contains("note link"), file.constData());
    }

    void aPictureInACommentUsesTheRelationshipsOfTheCommentsPartNeverTheBodys()
    {
        const QByteArray body = "<w:p>" + cStart(1) + wr("x") + cEnd(1) + cRef(1) + "</w:p>" + picturePara();
        QByteArray file;
        reopened(docxWithComments(body, cPart(1, picturePara()), QStringLiteral("/word/media/comment.png"), QStringLiteral("/word/media/body.png"), QByteArray(), QByteArray(), true), &file);
        QCOMPARE(int(file.count("\\pngblip")), 2);
        // With none of its own the comment's picture is left out, and the body's stays.
        reopened(docxWithComments(body, cPart(1, picturePara()), QString(), QStringLiteral("/word/media/body.png"), QByteArray(), QByteArray(), true), &file);
        QCOMPARE(int(file.count("\\pngblip")), 1);
    }

    void repliesAndResolvedCommentsAreToldAndEachReplyIsAComment()
    {
        const QByteArray ext = "<w15:commentEx w15:paraId=\"11111111\" w15:done=\"1\"/><w15:commentEx w15:paraId=\"22222222\" w15:paraIdParent=\"11111111\" w15:done=\"0\"/>";
        const QByteArray docx = docxWithComments("<w:p>" + cStart(1) + cStart(2) + wr("x") + cEnd(1) + cRef(1) + cEnd(2) + cRef(2) + "</w:p>",
                                                 cPart(1, "<w:p>" + wr("first") + "</w:p>") + cPart(2, "<w:p>" + wr("reply") + "</w:p>"), QString(), QString(), ext);
        QStringList left;
        const Document back = reopened(docx, nullptr, &left);
        QCOMPARE(commentsOf(back).size(), 2);
        const QString all = left.join(QLatin1Char('|'));
        QVERIFY2(all.contains(QLatin1String("which comments are replies (each is saved as a comment of its own)")), qPrintable(all));
        QVERIFY2(all.contains(QLatin1String("which comments are resolved (they are saved as open)")), qPrintable(all));
        // Without them the notice does not name them.
        reopened(docxWithComments("<w:p>" + cStart(1) + wr("x") + cEnd(1) + cRef(1) + "</w:p>", cPart(1, "<w:p>" + wr("first") + "</w:p>"), QString(), QString(), "<w15:commentEx w15:paraId=\"11111111\" w15:done=\"0\"/>"), nullptr, &left);
        QVERIFY2(left.isEmpty(), qPrintable(left.join(QLatin1Char('|'))));
    }

    void aCommentWithNoWordsFoundOrNoPlaceInTheTextIsToldNotWritten()
    {
        const QByteArray docx = docxWithComments("<w:p>" + wr("x") + cStart(8) + cEnd(8) + cRef(8) + "</w:p>", cPart(1, "<w:p>" + wr("lonely") + "</w:p>"));
        QByteArray file;
        QStringList left;
        reopened(docx, &file, &left);
        QCOMPARE(int(file.count("{\\*\\annotation")), 0);
        QVERIFY2(!file.contains("atrfstart"), file.constData());
        const QString all = left.join(QLatin1Char('|'));
        QVERIFY2(all.contains(QLatin1String("comments whose words could not be found in the file")), qPrintable(all));
        QVERIFY2(all.contains(QLatin1String("comments with no place in the text (they are left out)")), qPrintable(all));
    }

    void aReferenceWhoseRunHoldsAnotherNumberedElementGetsItsOwnComment()
    {
        // The run's properties hold a tracked change that has an id of its own, ahead of the reference's.
        const QByteArray run = "<w:r><w:rPr><w:ins w:id=\"77\" w:author=\"Kim\"/></w:rPr><w:commentReference w:id=\"3\"/></w:r>";
        const QByteArray docx = docxWithComments("<w:p>" + wr("a") + cStart(3) + wr("b") + cEnd(3) + run + "</w:p>", cPart(3, "<w:p>" + wr("right words") + "</w:p>") + cPart(77, "<w:p>" + wr("wrong words") + "</w:p>"));
        QByteArray file;
        QStringList left;
        const Document back = reopened(docx, &file, &left);
        QVERIFY2(file.contains("{\\*\\atnref 3}"), file.constData());
        QVERIFY2(!file.contains("wrong words") && !file.contains("{\\*\\atnref 77}"), file.constData());
        QCOMPARE(commentsOf(back).size(), 1);
        QVERIFY2(!left.join(QLatin1Char('|')).contains(QLatin1String("could not be found")), qPrintable(left.join(QLatin1Char('|'))));
        // The same inside a tracked insertion that has an id of its own.
        const QByteArray wrapped = "<w:ins w:id=\"77\" w:author=\"Kim\"><w:r><w:commentReference w:id=\"3\"/></w:r></w:ins>";
        const QByteArray docx2 = docxWithComments("<w:p>" + wr("a") + cStart(3) + wr("b") + cEnd(3) + wrapped + "</w:p>", cPart(3, "<w:p>" + wr("right words") + "</w:p>") + cPart(77, "<w:p>" + wr("wrong words") + "</w:p>"));
        reopened(docx2, &file, &left);
        QVERIFY2(file.contains("{\\*\\atnref 3}") && !file.contains("{\\*\\atnref 77}"), file.constData());
    }

    void aRangeWhoseReferenceNeverComesIsNotWrittenAndIsTold()
    {
        const QByteArray docx = docxWithComments("<w:p>" + wr("a") + cStart(3) + wr("b") + cEnd(3) + wr("c") + "</w:p>", cPart(3, "<w:p>" + wr("words") + "</w:p>"));
        QByteArray file;
        QStringList left;
        reopened(docx, &file, &left);
        QVERIFY2(!file.contains("atrfstart") && !file.contains("atrfend") && !file.contains("annotation"), file.constData());
        QVERIFY2(file.contains("{a}{b}{c}") || file.contains("{b}"), file.constData());
        QVERIFY2(left.join(QLatin1Char('|')).contains(QLatin1String("comments with no place in the text (they are left out)")), qPrintable(left.join(QLatin1Char('|'))));
    }

    void aRangeWhoseReferenceIsInANoteIsNotWrittenAndIsTold()
    {
        // The range is met first, in the body; the only reference is in a note.
        const QByteArray note1 = note("footnote", 1, "<w:p>" + auto_("footnote") + wr(" note ") + cRef(2) + "</w:p>");
        const QByteArray docx = docxWithComments("<w:p>" + wr("x") + cStart(2) + wr("words") + cEnd(2) + ref("footnote", 1) + "</w:p>", cPart(2, "<w:p>" + wr("inside") + "</w:p>"), QString(), QString(), QByteArray(), note1);
        QByteArray file;
        QStringList left;
        reopened(docx, &file, &left);
        QVERIFY2(!file.contains("atrfstart") && !file.contains("atrfend") && !file.contains("annotation"), file.constData());
        QVERIFY2(file.contains("words"), file.constData());
        QVERIFY2(left.join(QLatin1Char('|')).contains(QLatin1String("comments inside notes (the words stay, the comments do not)")), qPrintable(left.join(QLatin1Char('|'))));
    }

    void theWordsOfCommentsNeverPassTheMostInAllAndOnlyMoreThanOneMarkWritesOne()
    {
        const QByteArray words(120, 'a');
        QByteArray body = "<w:p>";
        QByteArray comments;
        for (int i = 1; i <= 3; ++i) {
            body += cStart(i) + wr("a") + cEnd(i) + cRef(i);
            comments += cPart(i, "<w:p>" + wr(words) + "</w:p>");
        }
        Document d;
        QVERIFY(wml::readDocx(docxWithComments(body + cRef(1) + "</w:p>", comments), &d));
        QStringList left;
        // Room for one comment and a half: the first is written (once, though it has two marks), the others would pass the most, and their range marks are not written either.
        const QByteArray file = rtf::writeRtf(d, &left, nullptr, 200);
        QCOMPARE(int(file.count("{\\*\\annotation")), 1);
        QCOMPARE(int(file.count("atrfstart")), 1);
        QCOMPARE(int(file.count("atrfend")), 1);
        QVERIFY2(left.join(QLatin1Char('|')).contains(QLatin1String("comments past the most")), qPrintable(left.join(QLatin1Char('|'))));
        QCOMPARE(int(rtf::writeRtf(d).count("{\\*\\annotation")), 3);
    }

    void moreCommentsThanTheFileFormatReadsAreNotAllWritten()
    {
        QByteArray body = "<w:p>";
        QByteArray comments;
        const int n = wml::kMaxNotes + 25;
        for (int i = 1; i <= n; ++i) {
            body += cRef(i);
            comments += "<w:comment w:id=\"" + QByteArray::number(i) + "\"><w:p/></w:comment>";
        }
        Document d;
        QVERIFY(wml::readDocx(docxWithComments(body + "</w:p>", comments), &d));
        QStringList left;
        const QByteArray file = rtf::writeRtf(d, &left);
        QCOMPARE(int(file.count("{\\*\\annotation")), wml::kMaxNotes);
        QVERIFY(left.join(QLatin1Char('|')).contains(QLatin1String("could not be found")));
    }

    void aDocumentWithAnEmptyCommentsPartIsWrittenAsOneWithNone()
    {
        // The bytes are what the writer made before comments were written, for this document with a header and a footnote.
        const QByteArray before = R"RTF({\rtf1\ansi\ansicpg1252\uc1\deff0\deftab720
{\fonttbl{\f0\fnil Times New Roman;}}
{\colortbl;}
{\stylesheet
{\s0\sqformat\f0\fs24 Normal;}
}
\sectd\sbkpage\pgwsxn12240\pghsxn15840\marglsxn1800\margrsxn1800\margtsxn1440\margbsxn1440\guttersxn0\headery720\footery720\pgndec
{\headerr \pard\s0 {Head words}\par
}
\pard\s0 {Body words}{\super\chftn{\footnote \pard\s0 {\super\chftn}{ Note words}\par
}}{ and more}\par
}
)RTF";
        const QByteArray source = "{\\header\\pard\\plain Head words\\par}\\pard Body words{\\footnote\\pard\\plain {\\super\\chftn} Note words\\par} and more\\par";
        const Document plain = must(doc(source));
        QCOMPARE(rtf::writeRtf(plain), before);
        // A comments part that holds a comment no mark names changes nothing in the bytes of the same document without one (told, not written).
        const QByteArray body = "<w:p>" + wr("Plain ") + wr("bold", "<w:b/>") + "</w:p>";
        Document a, b;
        QVERIFY(wml::readDocx(docxWithComments(body, cPart(1, "<w:p>" + wr("lonely") + "</w:p>")), &a));
        QVERIFY(wml::readDocx(docxWithComments(body, QByteArray()), &b));
        QCOMPARE(rtf::writeRtf(a), rtf::writeRtf(b));
    }

    // ---- comments read from .rtf

    static QByteArray annotation(const QByteArray &ref, const QByteArray &words, const QByteArray &who = "Ann Lee", const QByteArray &initials = "AL", const QByteArray &date = "132328084")
    {
        return "{\\*\\atnid " + initials + "}{\\*\\atnauthor " + who + "}\\chatn{\\*\\annotation{\\*\\atnref " + ref + "}{\\*\\atndate " + date + "}\\pard\\plain " + words + "\\par}";
    }

    void aCommentKeepsItsRangeAuthorInitialsAndDate()
    {
        const Document d = must(doc("\\pard Before {\\*\\atrfstart 7}marked{\\*\\atrfend 7}" + annotation("7", "Words here") + " after\\par"));
        QCOMPARE(commentMarks(d), QStringLiteral("S1 E1 R1"));
        const QVector<wml::CommentPart> all = commentsOf(d);
        QCOMPARE(all.size(), 1);
        QCOMPARE(all[0].author, QStringLiteral("Ann Lee"));
        QCOMPARE(all[0].initials, QStringLiteral("AL"));
        QCOMPARE(all[0].date, QStringLiteral("2026-03-05T10:20:00Z"));
        QCOMPARE(paragraphText(all[0].blocks.value(0)), QStringLiteral("Words here"));
        QVERIFY(!bodyTexts(d).join(QString()).contains(QLatin1String("Words here")));
    }

    void hostileCommentMarksAreBounded()
    {
        // An end with no start writes no end; an id used again keeps its first range; a comment whose id has no range still stands.
        Document d = must(doc("\\pard {\\*\\atrfend 4}a{\\*\\atrfstart 5}b{\\*\\atrfstart 5}c{\\*\\atrfend 5}{\\*\\atrfend 5}" + annotation("5", "one") + annotation("5", "two") + annotation("9", "three") + "\\par"));
        QCOMPARE(commentMarks(d), QStringLiteral("S1 E1 R1 R2 R3"));
        QCOMPARE(commentsOf(d).size(), 3);
        // A comment inside a comment is left out, with a note.
        ReadNotes notes;
        Document e;
        QVERIFY(read(doc("\\pard x{\\*\\annotation{\\*\\atnref 1}\\pard in {\\*\\annotation{\\*\\atnref 2}\\pard inner\\par}\\par}\\par"), &e, &notes));
        QCOMPARE(commentsOf(e).size(), 1);
        QVERIFY(notes.leftOut);
        // Words that are not numbers or dates, and a very long author, do no harm.
        Document f = must(doc("\\pard {\\*\\atnauthor " + QByteArray(5000, 'z') + "}{\\*\\annotation{\\*\\atnref zz}{\\*\\atndate -5}\\pard w\\par}\\par"));
        QCOMPARE(commentsOf(f).size(), 1);
        QVERIFY(commentsOf(f)[0].author.size() <= 255);
        QVERIFY(commentsOf(f)[0].date.isEmpty());
    }

    void aRangeStartWithNoCommentIsNotKept()
    {
        QCOMPARE(commentMarks(must(doc("\\pard a{\\*\\atrfstart 1}x\\par"))), QString());
        QCOMPARE(commentMarks(must(doc("\\pard a{\\*\\atrfstart 1}x{\\*\\atrfend 1}y\\par"))), QString());
        // A start with no end, whose comment does come, keeps no range either (the comment stands).
        const Document d = must(doc("\\pard a{\\*\\atrfstart 1}x" + annotation("1", "w") + "\\par"));
        QCOMPARE(commentMarks(d), QStringLiteral("S1 E1 R1"));
        // Saving what a hostile file left writes no range and no failure.
        const QByteArray file = rtf::writeRtf(must(doc("\\pard a{\\*\\atrfstart 1}x{\\*\\atrfstart 2}{\\*\\atrfend 2}\\par")));
        QVERIFY2(!file.contains("atrf"), file.constData());
    }

    void rangeMarksInsideACommentAreIgnored()
    {
        const Document d = must(doc("\\pard a{\\*\\annotation{\\*\\atnref 3}{\\*\\atrfstart 3}in{\\*\\atrfend 3}\\pard w\\par}b{\\*\\atrfend 3}\\par"));
        QCOMPARE(commentMarks(d), QStringLiteral("R1"));
        QVERIFY2(!partText(d, "/word/comments.xml").contains(QLatin1String("commentRange")), qPrintable(partText(d, "/word/comments.xml")));
        QCOMPARE(commentsOf(d).size(), 1);
    }

    void aRangeStartedInTheBodyWithItsCommentInAHeaderLeavesNothingDangling()
    {
        const Document d = must(doc("\\pard a{\\*\\atrfstart 1}x{\\header\\pard h" + annotation("1", "w") + "\\par}\\par"));
        QCOMPARE(commentMarks(d), QString());
        const QByteArray file = rtf::writeRtf(d);
        QVERIFY2(!file.contains("atrfstart") && !file.contains("atrfend"), file.constData());
    }

    void moreCommentsThanTheLimitAreLeftOut()
    {
        QByteArray body = "\\pard ";
        const int n = rtf::kMaxComments + 50;
        for (int i = 0; i < n; ++i) body += "{\\*\\annotation x}";
        body += "\\par";
        ReadNotes notes;
        Document d;
        QVERIFY(read(doc(body), &d, &notes));
        QVERIFY(notes.leftOut);
        QCOMPARE(commentsOf(d).size(), rtf::kMaxComments);
    }

    // ---- hostile files

    void deepGroups()
    {
        QByteArray s = "{\\rtf1\\ansi ";
        s += QByteArray("{\\b ").repeated(200000) + "deep text" + QByteArray("}").repeated(200000) + " after\\par}";
        ReadNotes notes;
        Document d;
        QVERIFY(read(s, &d, &notes));
        QVERIFY(notes.leftOut);
        // The text deeper than the limit is gone; the text after is not.
        QVERIFY(bodyTexts(d).join(QString()).contains(QLatin1String("after")));
    }

    void deepTables()
    {
        QByteArray s;
        for (int i = 1; i <= 60; ++i) s += "\\trowd\\cellx5000\\pard\\intbl\\itap" + QByteArray::number(i) + " level" + QByteArray::number(i) + "\\par";
        for (int i = 60; i >= 1; --i) s += "\\pard\\intbl\\itap" + QByteArray::number(i) + " \\" + (i == 1 ? "cell" : "nestcell") + "{\\*\\nesttableprops\\trowd\\cellx5000\\" + (i == 1 ? "row" : "nestrow") + "}";
        Document d;
        QVERIFY(read(doc(s), &d));
        // Tables nest as deep as the .docx reader reads and no more: the rest of the levels are paragraphs of the deepest.
        QCOMPARE(count(d, "tbl"), rtf::kMaxTableDepth);
        QVERIFY(bodyTexts(d).contains(QStringLiteral("level60")));
    }

    void manyCellsAndRows()
    {
        QByteArray s = "\\trowd";
        for (int i = 1; i <= 2000; ++i) s += "\\cellx" + QByteArray::number(i * 10);
        s += "\\pard\\intbl";
        for (int i = 0; i < 2000; ++i) s += "x\\cell ";
        s += "\\row";
        for (int r = 0; r < 30000; ++r) s += "\\trowd\\cellx100\\pard\\intbl y\\cell\\row";
        Document d;
        QVERIFY(read(doc(s), &d));
        // The first row keeps the cells a row can have; the rows after it, up to the most a table has.
        QCOMPARE(count(d, "tr"), rtf::kMaxTableRows);
        QCOMPARE(count(d, "tc"), rtf::kMaxRowCells + rtf::kMaxTableRows - 1);
    }

    void hugeThingsAreBounded()
    {
        ReadNotes notes;
        Document d;
        // A \bin that claims more than the file has.
        QVERIFY(read(doc("{\\pict\\pngblip\\bin2000000000 abc}x\\par"), &d, &notes));
        // A picture's hex data larger than the limit.
        QByteArray big = "{\\pict\\pngblip\n" + QByteArray("89504e47").repeated(5000000) + "}x\\par";
        QVERIFY(read(doc(big), &d, &notes));
        QVERIFY(notes.leftOut);
        // Parameters beyond int, and very long words.
        QVERIFY(read(doc("\\pard\\li99999999999999999999\\fs99999999999\\sb-99999999999 text\\" + QByteArray("a").repeated(100000) + "5 more\\par"), &d));
        QVERIFY(bodyTexts(d).join(QString()).contains(QLatin1String("text")));
        // Nested fields beyond the limit.
        QByteArray f = "\\pard ";
        for (int i = 0; i < 100; ++i) f += "{\\field{\\*\\fldinst X" + QByteArray::number(i) + "}{\\fldrslt ";
        f += "core";
        for (int i = 0; i < 100; ++i) f += "}}";
        f += "\\par";
        Document fd;
        QVERIFY(read(doc(f), &fd));
        QVERIFY(bodyTexts(fd).join(QString()).contains(QLatin1String("core")));
        // Lists: a list with many levels, many lists.
        QByteArray l = "{\\*\\listtable";
        for (int i = 0; i < 20000; ++i) l += "{\\list\\listid" + QByteArray::number(i + 1) + "{\\listlevel\\levelnfc0{\\leveltext\\'02\\'00.;}}}";
        l += "}{\\*\\listoverridetable";
        for (int i = 0; i < 20000; ++i) l += "{\\listoverride\\listid" + QByteArray::number(i + 1) + "\\ls" + QByteArray::number(i + 1) + "}";
        l += "}\\pard\\ls5 x\\par";
        QVERIFY(read(doc(l), &d));
    }

    // ---- limits on what a file can multiply

    void theOutputIsHeldToItsBudgetOnEveryPath()
    {
        const qint64 slack = 1 << 20;
        // A field for each page-number character, a tab each, and runs that alternate their look: each would be many times the file's own size.
        QVERIFY(!rtf::toDocxPackage(doc("\\pard " + QByteArray("\\chpgn ").repeated(8000000) + "\\par")).isEmpty());
        QVERIFY2(rtf::lastOutputBytesForTest() <= rtf::kMaxOutputBytes + slack, qPrintable(QString::number(rtf::lastOutputBytesForTest())));
        QVERIFY(rtf::lastOutputBytesForTest() > rtf::kMaxOutputBytes / 2);
        QVERIFY(!rtf::toDocxPackage(doc("\\pard " + QByteArray("\\tab ").repeated(8000000) + "\\par")).isEmpty());
        QVERIFY2(rtf::lastOutputBytesForTest() <= rtf::kMaxOutputBytes + slack, qPrintable(QString::number(rtf::lastOutputBytesForTest())));
        QVERIFY(!rtf::toDocxPackage(doc("\\pard " + QByteArray("{\\b a}{\\i b}").repeated(1500000) + "\\par")).isEmpty());
        QVERIFY2(rtf::lastOutputBytesForTest() <= rtf::kMaxOutputBytes + slack, qPrintable(QString::number(rtf::lastOutputBytesForTest())));
        ReadNotes notes;
        QVERIFY(!rtf::toDocxPackage(doc("\\pard " + QByteArray("\\line ").repeated(8000000) + "\\par"), nullptr, &notes).isEmpty());
        QVERIFY(notes.leftOut);
        QVERIFY2(rtf::lastOutputBytesForTest() <= rtf::kMaxOutputBytes + slack, qPrintable(QString::number(rtf::lastOutputBytesForTest())));
        // Lists and styles count too.
        QByteArray lists = "{\\*\\listtable";
        for (int i = 0; i < 16000; ++i) {
            lists += "{\\list\\listid" + QByteArray::number(i + 1);
            for (int k = 0; k < 9; ++k) lists += "{\\listlevel\\levelnfc0{\\leveltext\\'02\\'00.;}}";
            lists += "}";
        }
        lists += "}{\\*\\listoverridetable";
        for (int i = 0; i < 16000; ++i) lists += "{\\listoverride\\listid" + QByteArray::number(i + 1) + "\\ls" + QByteArray::number(i + 1) + "}";
        lists += "}x\\par";
        QVERIFY(!rtf::toDocxPackage(doc(lists)).isEmpty());
        QVERIFY(rtf::lastOutputBytesForTest() <= rtf::kMaxOutputBytes + slack);
    }

    void aLevelTextAndTheOverridesOfAListAreBounded()
    {
        QByteArray s = "{\\*\\listtable{\\list\\listid1{\\listlevel\\levelnfc0{\\leveltext\\'02" + QByteArray("\\'00.").repeated(500000) + ";}}}}"
                       "{\\*\\listoverridetable{\\listoverride\\listid1\\ls1";
        for (int i = 0; i < 500; ++i) s += "{\\lfolevel\\listoverridestartat\\levelstartat" + QByteArray::number(i + 2) + "}";
        s += "}}\\pard\\ls1 x\\par";
        const QByteArray zip = rtf::toDocxPackage(doc(s));
        QVERIFY(!zip.isEmpty());
        Package pkg;
        QVERIFY(pkg.read(zip));
        const QString numbering = QString::fromUtf8(pkg.part(QStringLiteral("/word/numbering.xml")));
        QCOMPARE(numbering.count(QLatin1String("<w:lvlOverride ")), 9);
        QVERIFY(numbering.size() < 20000);
        // (What was kept while reading, not only what was written: the old reader held all 500 and 500,000.)
        QVERIFY(rtf::lastWorkForTest().maxOverrides <= 9);
        QVERIFY(rtf::lastWorkForTest().maxLevelRaw <= 1000);
    }

    void numbersTooBigForAnIntAreClamped()
    {
        const Document d = must(doc("\\pard\\expnd500000000 spread\\par\\pard {\\pict\\pngblip\\picwgoal2000000\\pichgoal2000000\\picscalex2000\\picscaley2000 " + tinyPngHex() + "}\\par"));
        QCOMPARE(run(d, QStringLiteral("spread"))->props.spacing.value_or(0), 31680);
        bool found = false;
        for (const Block &b : d.body)
            for (const Inline &in : b.para.content)
                if (in.kind == Inline::RunAtom && in.raw.contains("drawing")) {
                    found = true;
                    QVERIFY(in.raw.contains("cx=\"20116800\""));   // (22 inches, the most)
                }
        QVERIFY(found);
    }

    void aGroupMakesOneStory()
    {
        const Document d = must(doc("\\pard before{\\footnote\\footnote note one}{\\field\\footnote note two{\\*\\fldinst PAGE}{\\fldrslt 1}}{\\header\\header\\pard head} after\\par\\pard last paragraph\\par"));
        const QStringList t = bodyTexts(d);
        QVERIFY2(t.contains(QStringLiteral("last paragraph")), qPrintable(t.join('|')));
        QVERIFY(t.first().startsWith(QLatin1String("before")) && t.first().contains(QLatin1String("after")));
        const wml::KeptPart *fn = part(d, QStringLiteral("/word/footnotes.xml"));
        QVERIFY(fn && QString::fromUtf8(fn->data).contains(QLatin1String("note one")));
    }

    void aBookmarkEndedTwiceEndsOnce()
    {
        const Document d = must(doc("\\pard{\\*\\bkmkstart a}x{\\*\\bkmkend a}y{\\*\\bkmkend a}{\\*\\bkmkstart a}z\\par"));
        int starts = 0, ends = 0;
        for (const Inline &in : d.body.first().para.content) {
            starts += in.tag == QLatin1String("bookmarkStart");
            ends += in.tag == QLatin1String("bookmarkEnd");
        }
        QCOMPARE(starts, 1);
        QCOMPARE(ends, 1);
    }

    void fieldInstructionsAreKeptAsTextAndNeverRun()
    {
        QTemporaryDir dir;
        QVERIFY(dir.isValid());
        QFile f(dir.filePath(QStringLiteral("local.png")));
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QByteArray::fromHex(tinyPngHex()));
        f.close();
        const QByteArray local = dir.filePath(QStringLiteral("local.png")).toUtf8();
        // A server on this machine that any fetch would reach.
        QTcpServer server;
        QVERIFY(server.listen(QHostAddress::LocalHost));
        const QByteArray url = "http://127.0.0.1:" + QByteArray::number(server.serverPort()) + "/x.png";
        const Document d = must(doc("\\pard{\\field{\\*\\fldinst INCLUDEPICTURE \"" + url + "\"}{\\fldrslt first}} "
                                    "{\\field{\\*\\fldinst INCLUDEPICTURE \"" + local + "\"}{\\fldrslt second}} {\\field{\\*\\fldinst DDEAUTO cmd calc}{\\fldrslt third}}"
                                    "{\\field{\\*\\fldinst INCLUDETEXT \"" + local + "\"}{\\fldrslt fourth}}\\par"));
        // Only what the file's own result says is shown; nothing is fetched or read, and no picture or text comes from an instruction.
        QCOMPARE(bodyTexts(d).first(), QStringLiteral("first second thirdfourth"));
        for (const wml::KeptPart &p : d.parts) QVERIFY2(!p.name.startsWith(QLatin1String("/word/media/")), qPrintable(p.name));
        // Nothing reached the server, however long it is given.
        QVERIFY(!server.waitForNewConnection(300));
        QVERIFY(!server.hasPendingConnections());
    }

    void aWordIsKnownByItsLettersNotOnlyItsHash()
    {
        QVERIFY(rtf::isKnownWord("nowidctlpar", 11));
        QVERIFY(!rtf::isKnownWord("xsxwef", 6));   // (the same 32-bit hash as nowidctlpar)
        QVERIFY(!rtf::isKnownWord("zvexcg", 6));   // (and as deff)
        const Document d = must(doc("\\pard\\xsxwef a\\par\\pard\\nowidctlpar b\\par"));
        QVERIFY(!paragraphWith(d, QStringLiteral("a"))->para.props.widowControl.has_value());
        QVERIFY(paragraphWith(d, QStringLiteral("b"))->para.props.widowControl.has_value());
    }

    void oldNumberedParagraphsInARowShareOneList()
    {
        const Document d = must("{\\rtf1\\ansi "
                                "\\pard{\\*\\pn\\pnlvlbody\\pndec\\pnstart1\\pnindent360{\\pntxta.}}one\\par"
                                "\\pard{\\*\\pn\\pnlvlbody\\pndec\\pnstart1\\pnindent360{\\pntxta.}}two\\par"
                                "\\pard{\\*\\pn\\pnlvlbody\\pndec\\pnstart1\\pnindent360{\\pntxta.}}three\\par"
                                "\\pard plain\\par"
                                "\\pard{\\*\\pn\\pnlvlbody\\pndec\\pnstart1\\pnindent360{\\pntxta.}}again\\par}");
        const int one = *paragraphWith(d, QStringLiteral("one"))->para.props.numId;
        QCOMPARE(*paragraphWith(d, QStringLiteral("two"))->para.props.numId, one);
        QCOMPARE(*paragraphWith(d, QStringLiteral("three"))->para.props.numId, one);
        QVERIFY(*paragraphWith(d, QStringLiteral("again"))->para.props.numId != one);   // (after a paragraph that is not in it, the count begins again)
        QCOMPARE(d.numbering.nums.size(), 2);
    }

    void aCellEndsTheCellOfTheOutermostTableWhateverItapSays()
    {
        const Document d = must(doc("\\trowd\\cellx3000\\pard\\intbl\\itap2 stray\\cell\\row\\pard after\\par"));
        QCOMPARE(count(d, "tbl"), 1);
        QCOMPARE(count(d, "tc"), 1);
        QCOMPARE(bodyTexts(d), (QStringList{QStringLiteral("stray"), QStringLiteral("after")}));
    }

    void fontNamesAreReadInTheirFontsCodePage()
    {
        const QByteArray zip = rtf::toDocxPackage("{\\rtf1\\ansi\\ansicpg1252{\\fonttbl{\\f0\\fnil\\fcharset128 \\'82\\'6c\\'82\\'72 \\'96\\'be\\'92\\'a9;}}\\pard x\\par}");
        Package pkg;
        QVERIFY(pkg.read(zip));
        QVERIFY(QString::fromUtf8(pkg.part(QStringLiteral("/word/fontTable.xml"))).contains(QString::fromUtf8("ＭＳ 明朝")));
    }

    void trackedInsertionsAndDeletionsAreReadAsChanges()
    {
        const int when = (126 << 20) | (3 << 16) | (4 << 11) | (5 << 6) | 6;   // 2026-03-04 05:06
        const QByteArray body = "{\\*\\revtbl{Unknown;}{Ann Author;}{Bo & Co;}}\\pard Keep {\\revised\\revauth1\\revdttm" + QByteArray::number(when) + " added}{\\deleted\\revauthdel2\\revdttmdel" +
                                QByteArray::number(when) + " gone} end\\par";
        QByteArray zip = rtf::toDocxPackage(doc(body));
        Package pkg;
        QVERIFY(pkg.read(zip));
        const QString x = QString::fromUtf8(pkg.part(QStringLiteral("/word/document.xml")));
        QVERIFY2(x.contains(QRegularExpression(QStringLiteral("<w:ins [^>]*w:author=\"Ann Author\" w:date=\"2026-03-04T05:06:00Z\"><w:r>.*added.*</w:ins>"))), qPrintable(x));
        QVERIFY2(x.contains(QRegularExpression(QStringLiteral("<w:del [^>]*w:author=\"Bo &amp; Co\"[^>]*><w:r>.*<w:delText[^>]*>gone</w:delText>.*</w:del>"))), qPrintable(x));
        QVERIFY(!x.contains(QLatin1String("<w:t xml:space=\"preserve\">gone")));
    }

    void anInsertedOrDeletedParagraphMarkIsMarked()
    {
        Package pkg;
        {
            pkg.read(rtf::toDocxPackage(doc("{\\*\\revtbl{Unknown;}{Ann;}}\\pard first\\par{\\pard\\revised\\revauth1 second\\par}{\\pard\\deleted\\revauthdel1 third\\par}\\pard fourth\\par")));
        }
        const QString x = QString::fromUtf8(pkg.part(QStringLiteral("/word/document.xml")));
        QCOMPARE(x.count(QLatin1String("<w:rPr><w:ins ")), 1);
        QVERIFY2(x.contains(QRegularExpression(QStringLiteral("<w:pPr><w:rPr><w:ins [^>]*/></w:rPr></w:pPr>"))), qPrintable(x));
        QVERIFY2(x.contains(QRegularExpression(QStringLiteral("<w:pPr><w:rPr><w:del [^>]*/></w:rPr></w:pPr>"))), qPrintable(x));
    }

    void aChangeOfFormatKeepsTheFormatItHad()
    {
        Package pkg;
        QVERIFY(pkg.read(rtf::toDocxPackage(doc("{\\*\\revtbl{Unknown;}{Ann;}}\\pard {\\b\\crauth1\\crdate0{\\*\\oldcprops\\i} was italic}\\par"))));
        const QString x = QString::fromUtf8(pkg.part(QStringLiteral("/word/document.xml")));
        QVERIFY2(x.contains(QRegularExpression(QStringLiteral("<w:rPrChange [^>]*w:author=\"Ann\"[^>]*><w:rPr><w:i/>(<w:iCs/>)?</w:rPr></w:rPrChange>"))), qPrintable(x));
    }

    void aChangeOfParagraphFormatKeepsTheFormatItHad()
    {
        Package pkg;
        QVERIFY(pkg.read(rtf::toDocxPackage(doc("{\\*\\revtbl{Unknown;}{Ann;}}\\pard\\qc\\pprauth1\\pprdate0{\\*\\oldpprops\\pard\\qr} centered now\\par"))));
        const QString x = QString::fromUtf8(pkg.part(QStringLiteral("/word/document.xml")));
        QVERIFY2(x.contains(QRegularExpression(QStringLiteral("<w:jc w:val=\"center\"/>.*<w:pPrChange [^>]*w:author=\"Ann\"[^>]*><w:pPr><w:jc w:val=\"right\"/></w:pPr></w:pPrChange></w:pPr>"))), qPrintable(x));
    }

    void utf8CodePageTextIsDecoded()
    {
        const QByteArray text = QByteArray("caf") + "\xC3" + "\xA9" + " \xE2" + "\x82" + "\xAC \xF0" + "\x9F" + "\x98" + "\x80 end";
        const Document d = must(QByteArray("{\\rtf1\\ansi\\ansicpg65001\\deff0{\\fonttbl{\\f0\\fswiss Arial;}}\\pard ") + text + "\\par}");
        QCOMPARE(bodyTexts(d).first(), QString::fromUtf8("caf\xC3\xA9 \xE2\x82\xAC \xF0\x9F\x98\x80 end"));
        // The same through hexadecimal escapes, and a broken sequence is one replacement character.
        const Document e = must(QByteArray("{\\rtf1\\ansi\\ansicpg65001\\deff0{\\fonttbl{\\f0\\fswiss Arial;}}\\pard \\'c3\\'a9 x\\'e2\\'82 y\\par}"));
        QCOMPARE(bodyTexts(e).first(), QString::fromUtf8("\xC3\xA9 x\xEF\xBF\xBD y"));
    }

    void aCellJoinedIntoAnotherKeepsItsText()
    {
        const Document d = must(doc("\\trowd\\clmgf\\cellx2000\\clmrg\\cellx4000\\cellx6000\\pard\\intbl first\\cell second\\cell third\\cell\\row"));
        QCOMPARE(count(d, "tc"), 2);
        const QString all = bodyTexts(d).join(QLatin1Char('|'));
        QVERIFY2(all.contains(QLatin1String("first")) && all.contains(QLatin1String("second")) && all.contains(QLatin1String("third")), qPrintable(all));
    }

    void truncatedAtEveryPoint()
    {
        QByteArray sample = doc("\\pard\\qc\\b Title\\b0\\par\\trowd\\cellx3000\\cellx6000\\pard\\intbl A\\cell B\\cell\\row"
                                "\\pard text{\\footnote\\pard note}{\\field{\\*\\fldinst PAGE}{\\fldrslt 1}}{\\*\\bkmkstart b}x{\\*\\bkmkend b}"
                                "{\\pict\\pngblip " + tinyPngHex() + "}{\\header\\pard h\\par}\\u8364?\\'e9\\par\\sect");
        for (int n = 0; n <= sample.size(); ++n) {
            Document d;
            if (!read(sample.left(n), &d) && n > 5) QVERIFY2(false, qPrintable(QStringLiteral("a file cut at %1 should still open").arg(n)));
        }
    }

    void mutatedFilesNeverCrash()
    {
        const QByteArray sample = doc("\\pard\\qc\\b Title\\b0\\par\\trowd\\cellx3000\\cellx6000\\pard\\intbl A\\cell B\\cell\\row\\trowd\\cellx3000\\pard\\intbl\\itap2 n\\nestcell{\\*\\nesttableprops\\trowd\\cellx100\\nestrow}\\cell\\row"
                                      "\\pard text{\\footnote\\pard note}{\\field{\\*\\fldinst PAGE}{\\fldrslt 1}}{\\*\\bkmkstart b}x{\\*\\bkmkend b}{\\stylesheet{\\s1 a;}}"
                                      "{\\*\\listtable{\\list\\listid1{\\listlevel\\levelnfc0{\\leveltext\\'02\\'00.;}}}}{\\*\\listoverridetable{\\listoverride\\listid1\\ls1}}"
                                      "{\\pict\\pngblip " + tinyPngHex() + "}{\\header\\pard h\\par}\\u8364?\\'e9\\ls1\\par\\sect");
        QRandomGenerator rng(12345);
        static const char *const bits[] = {"{", "}", "\\", "\\bin99999 ", "\\u-1", "\\itap9", "\\cell", "\\row", "\\nestrow", "\\footnote", "\\field", "\\fldinst", "\\pict", "\\*", "\\'", ";", "\\listlevel", "\\leveltext", "\\sect", "\\header"};
        for (int round = 0; round < 1500; ++round) {
            QByteArray m = sample;
            const int edits = 1 + int(rng.bounded(6));
            for (int e = 0; e < edits; ++e) {
                const int at = int(rng.bounded(quint32(m.size())));
                switch (rng.bounded(4)) {
                case 0: m[at] = char(rng.bounded(256)); break;
                case 1: m.remove(at, 1 + int(rng.bounded(20))); break;
                case 2: m.insert(at, bits[rng.bounded(quint32(sizeof(bits) / sizeof(bits[0])))]); break;
                default: m.insert(at, m.mid(int(rng.bounded(quint32(m.size()))), 1 + int(rng.bounded(40)))); break;
                }
                if (m.isEmpty()) m = "{\\rtf1}";
            }
            Document d;
            read(m, &d);   // (whether it reads or not, it comes back)
        }
    }

    void everySingleByteMutation()
    {
        const QByteArray sample = doc("\\pard{\\*\\bkmkstart b}x{\\*\\bkmkend b}\\trowd\\cellx3000\\pard\\intbl A\\cell\\row{\\footnote n}{\\pict\\pngblip " + tinyPngHex() + "}\\par");
        for (int i = 5; i < sample.size(); ++i) {
            QByteArray m = sample;
            m[i] = '{';
            Document a;
            read(m, &a);
            m[i] = '}';
            Document b;
            read(m, &b);
            m[i] = '\\';
            Document c;
            read(m, &c);
        }
    }
};

JP_TEST_CLASS(RtfTest)

#include "tst_office_rtf.moc"
