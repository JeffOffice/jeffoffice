#pragma once
// The files that a download hold must never let through as plain text: every app's test of its own open path uses these the same way. A file named .csv, .tsv, or .txt that is something else is held for
// reading whatever its name says, and each of these is such a file (a case from the security review of the plain text exemption). `plainTexts` are the files that are text, which open for changes.

#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QList>
#include <QString>
#include <QStringList>
#include <QStringConverter>

namespace heldtext {

struct Case {
    QString what;
    QByteArray bytes;
    bool readerOnly = false;   // only the app's reader can tell: the bytes begin as text, and nothing but what the reader itself sees (a package or a flat spreadsheet after them) makes them another kind
    bool textToWrite = false;   // JeffWrite reads a .txt of these bytes as plain text (a line of text, then markup that only Crunch reads as a spreadsheet): shown as text, so it may open for changes there
};

inline quint32 get32(const QByteArray &b, qsizetype at) { return quint32(quint8(b[at])) | quint32(quint8(b[at + 1])) << 8 | quint32(quint8(b[at + 2])) << 16 | quint32(quint8(b[at + 3])) << 24; }
inline void put32(QByteArray &b, qsizetype at, quint32 v)
{
    for (int i = 0; i < 4; ++i) b[at + i] = char((v >> (8 * i)) & 0xFF);
}

// Text in front of a package, with every offset in the package moved by it (the entries' places in the directory, and the directory's place), so a reader that looks for a package after some text finds a whole one.
inline QByteArray shiftedPackage(const QByteArray &prefix, const QByteArray &zip)
{
    QByteArray z = zip;
    const qsizetype end = z.lastIndexOf(QByteArray("PK\x05\x06", 4));
    if (end < 0) return prefix + zip;
    qsizetype at = qsizetype(get32(z, end + 16));
    const int entries = quint8(z[end + 10]) | quint8(z[end + 11]) << 8;
    for (int i = 0; i < entries && at + 46 <= z.size() && z.mid(at, 4) == QByteArray("PK\x01\x02", 4); ++i) {
        put32(z, at + 42, get32(z, at + 42) + quint32(prefix.size()));
        at += 46 + (quint8(z[at + 28]) | quint8(z[at + 29]) << 8) + (quint8(z[at + 30]) | quint8(z[at + 31]) << 8) + (quint8(z[at + 32]) | quint8(z[at + 33]) << 8);
    }
    put32(z, end + 16, get32(z, end + 16) + quint32(prefix.size()));
    return prefix + z;
}

inline QByteArray utf16(const QString &text, bool bigEndian = false)
{
    QStringEncoder encode(bigEndian ? QStringConverter::Utf16BE : QStringConverter::Utf16LE, QStringConverter::Flag::Stateless);
    const QByteArray body = encode(text);
    return (bigEndian ? QByteArray("\xFE\xFF", 2) : QByteArray("\xFF\xFE", 2)) + body;
}

// What is flat OpenDocument spreadsheet text.
inline QByteArray flatSpreadsheet()
{
    return "<?xml version=\"1.0\"?>\n<office:document xmlns:office=\"urn:oasis:names:tc:opendocument:xmlns:office:1.0\" office:mimetype=\"application/vnd.oasis.opendocument.spreadsheet\" office:version=\"1.2\">"
           "<office:body><office:spreadsheet><table:table xmlns:table=\"urn:oasis:names:tc:opendocument:xmlns:table:1.0\" table:name=\"A\"/></office:spreadsheet></office:body></office:document>";
}

// Files that are not plain text, each with what is special about it. `package` is a whole file of an app's own package kind (a workbook, a document, a presentation, a publication).
inline QList<Case> notPlainText(const QByteArray &package)
{
    const QByteArray bom = "\xEF\xBB\xBF";
    const QByteArray flat = flatSpreadsheet();
    const QByteArray rtf = "{\\rtf1\\ansi hello}";
    const QByteArray html = "<html><body>hi</body></html>";
    // (a bare old workbook stream starts with its record of the start; no zero byte: the length of a long record)
    auto stream = [](char second) { return QByteArray("\x09") + QByteArray(1, second) + QByteArray("\x06\x06\x01\x02\x03\x04 and more"); };
    return {
        {QStringLiteral("a package"), package},
        {QStringLiteral("an old binary file"), QByteArray("\xD0\xCF\x11\xE0\xA1\xB1\x1A\xE1 and more")},
        {QStringLiteral("a PDF"), "%PDF-1.7\n1 0 obj"},
        {QStringLiteral("rich text"), rtf},
        {QStringLiteral("a web page"), html},
        {QStringLiteral("a web page after blank lines"), "  \r\n\t" + html},
        {QStringLiteral("flat XML"), flat},
        {QStringLiteral("flat XML after a mark"), bom + flat},
        {QStringLiteral("a line of text, then a flat spreadsheet"), "a,b\n" + flat, true, true},
        {QStringLiteral("8,200 spaces, then a flat spreadsheet"), QByteArray(8200, ' ') + flat},
        {QStringLiteral("8,200 spaces, then a web page"), QByteArray(8200, ' ') + html},
        {QStringLiteral("an old workbook stream, 09 02"), stream('\x02')},
        {QStringLiteral("an old workbook stream, 09 04"), stream('\x04')},
        {QStringLiteral("an old workbook stream, 09 08"), stream('\x08')},
        {QStringLiteral("rich text after a mark"), bom + rtf},
        {QStringLiteral("rich text after a space"), " " + rtf},
        {QStringLiteral("rich text after a line end"), "\n" + rtf},
        {QStringLiteral("a web page after a vertical tab"), "\v" + html},
        {QStringLiteral("a web page after a form feed"), "\f" + html},
        {QStringLiteral("a package after a mark"), bom + package},
        {QStringLiteral("a package after a space"), " " + package},
        {QStringLiteral("a line of text, then a package"), shiftedPackage("hello\n", package), true},
        {QStringLiteral("a mark, then a package"), shiftedPackage(bom + "hello\n", package), true},
        {QStringLiteral("UTF-16 text, then a package"), shiftedPackage(utf16(QStringLiteral("hello\n")), package), true},
        {QStringLiteral("UTF-16 mark, then a web page"), utf16(QStringLiteral("<html><body>hi</body></html>"))},
        {QStringLiteral("UTF-16 mark, then a package signature"), utf16(QStringLiteral("PK\x03\x04 and more"))},
        {QStringLiteral("UTF-16 mark, then flat XML"), utf16(QString::fromLatin1(flat))},
        {QStringLiteral("UTF-16 mark, then rich text"), utf16(QString::fromLatin1(rtf), true)},
    };
}

// Files that are text of values or words: they open for changes (a name ending .csv, .tsv, or .txt).
inline QList<Case> plainTexts()
{
    const QString text = QStringLiteral("name,value\n=1+1,2\nx,3\n");
    return {
        {QStringLiteral("UTF-8"), text.toUtf8()},
        {QStringLiteral("UTF-8 with a mark"), QByteArray("\xEF\xBB\xBF") + text.toUtf8()},
        {QStringLiteral("UTF-16"), utf16(text)},
        {QStringLiteral("UTF-16, big end first"), utf16(text, true)},
    };
}

inline QStringList names() { return {QStringLiteral("a.csv"), QStringLiteral("b.tsv"), QStringLiteral("c.txt")}; }

inline QString write(const QString &dir, const QString &name, const QByteArray &bytes)
{
    QFile f(QDir(dir).filePath(name));
    if (f.open(QIODevice::WriteOnly)) f.write(bytes);
    return QDir(dir).filePath(name);
}

} // namespace heldtext
