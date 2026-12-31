// Tests of the copies of a workbook in the old binary form (.xls) and in OpenDocument (.ods): a workbook of the XML form is built in memory, written as the copy, and read back
// by this program's own readers; what the copy holds is what the original held (values, formulas, formats, sizes, merged cells, names, panes), and what a copy cannot hold or a
// damaged model would make too large is cut and named. Nothing here reads a file made by another program.
#include "odshelpers.h"

#include "io/cfb.h"
#include "io/zip.h"
#include "xlsvalidate.h"
#include "sheet/oldsave.h"
#include "sheet/notes.h"
#include "sheet/oldsavecommon.h"
#include "sheet/xlscompile.h"
#include "sheet/xlsrecord.h"
#include "sheet/xlsxbase.h"
#include "sheet/xlsxsave.h"
#include "sheet/externalbooks.h"

#include <QRegularExpression>
#include <QSet>

namespace {

const QString kS = QStringLiteral("xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"");

QByteArray stylesWith(const QString &numFmts, const QString &fonts, const QString &fills, const QString &borders, const QString &xfs)
{
    return ("<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?>\n<styleSheet " + kS + ">" + (numFmts.isEmpty() ? QString() : "<numFmts>" + numFmts + "</numFmts>")
            + "<fonts>" + fonts + "</fonts><fills>" + fills + "</fills><borders>" + borders + "</borders><cellStyleXfs count=\"1\"><xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/></cellStyleXfs>"
            + "<cellXfs>" + xfs + "</cellXfs></styleSheet>").toUtf8();
}

QString num(const QString &ref, double v, int style = 0) { return QStringLiteral("<c r=\"%1\" s=\"%3\"><v>%2</v></c>").arg(ref, QString::number(v, 'g', 17)).arg(style); }
QString str(const QString &ref, const QString &s, int style = 0)
{
    return QStringLiteral("<c r=\"%1\" s=\"%3\" t=\"inlineStr\"><is><t>%2</t></is></c>").arg(ref, s.toHtmlEscaped()).arg(style);
}
QString boolean(const QString &ref, bool v) { return QStringLiteral("<c r=\"%1\" t=\"b\"><v>%2</v></c>").arg(ref).arg(v ? 1 : 0); }
QString err(const QString &ref, const QString &e) { return QStringLiteral("<c r=\"%1\" t=\"e\"><v>%2</v></c>").arg(ref, e); }
QString fnum(const QString &ref, const QString &f, double v, int style = 0)
{
    return QStringLiteral("<c r=\"%1\" s=\"%4\"><f>%2</f><v>%3</v></c>").arg(ref, f.toHtmlEscaped(), QString::number(v, 'g', 17)).arg(style);
}
QString fstr(const QString &ref, const QString &f, const QString &v) { return QStringLiteral("<c r=\"%1\" t=\"str\"><f>%2</f><v>%3</v></c>").arg(ref, f.toHtmlEscaped(), v.toHtmlEscaped()); }
QString row(int n, const QString &cells, const QString &attrs = QString()) { return QStringLiteral("<row r=\"%1\"%3>%2</row>").arg(n).arg(cells, attrs.isEmpty() ? QString() : QLatin1Char(' ') + attrs); }

bool openXlsx(const QByteArray &bytes, Workbook *wb, QString *why)
{
    Package p;
    if (!p.readLazy(bytes, why)) return false;
    return wb->open(p, why);
}

// The cell as the original and the copy are compared: a text is a text whichever way it is kept.
QString val(const Workbook &wb, const Sheet &sheet, const QString &ref)
{
    QString s = show(sheet, wb.sharedStrings(), ref);
    if (s.startsWith(QLatin1String("i:"))) s.replace(0, 1, QLatin1String("s"));
    return s;
}

QString formula(const Sheet &sheet, const QString &ref)
{
    const std::optional<Cell> c = at(sheet, ref);
    return c && c->hasFormula() ? sheet.formulaText(*c) : QString();
}

// A sheet of the OpenDocument form with the cells given (rows of cells), as the notes tests make them.
QString annotated(const QString &inside, const QString &attrs = QString())
{
    return cell(QString(), QStringLiteral("<office:annotation %1>%2</office:annotation>").arg(attrs, inside));
}

QByteArray zipOf(const QMap<QString, QByteArray> &parts)
{
    jp::ZipWriter z;
    for (auto it = parts.begin(); it != parts.end(); ++it) z.add(it.key(), it.value(), true);
    return z.finish();
}

QByteArray notedOds(const QString &rows, int cols = 12) { return buildOds(contentXml(table(QStringLiteral("S"), columns(cols) + rows))); }

// The atoms of the drawing format in the bytes: (kind, instance, bytes it holds); a container is an atom of its own whose contents follow it.
struct Atom {
    int kind = 0, instance = 0;
    QByteArray data;
    quint32 length = 0;
};
QList<Atom> atomsOf(const QByteArray &bytes)
{
    QList<Atom> out;
    qsizetype at = 0;
    while (at + 8 <= bytes.size()) {
        const quint16 verInst = quint8(bytes[at]) | (quint8(bytes[at + 1]) << 8), kind = quint8(bytes[at + 2]) | (quint8(bytes[at + 3]) << 8);
        const quint32 length = quint8(bytes[at + 4]) | (quint8(bytes[at + 5]) << 8) | (quint8(bytes[at + 6]) << 16) | (quint32(quint8(bytes[at + 7])) << 24);
        Atom a;
        a.kind = kind;
        a.instance = verInst >> 4;
        a.length = length;
        at += 8;
        if ((verInst & 0xF) != 0xF) {
            a.data = bytes.mid(at, int(length));
            at += qsizetype(length);
        }
        out.append(a);
    }
    return out;
}

struct Copies {
    Workbook original, xls, ods;
    CopyReport xlsReport, odsReport;
    QByteArray xlsBytes, odsBytes;
    QString why;
    bool make(const QByteArray &xlsx, bool wantOds = true)
    {
        if (!openXlsx(xlsx, &original, &why)) return false;
        if (!saveXls(original, &xlsBytes, &xlsReport, &why)) return false;
        // (every copy any test makes is checked for the structure the format wants, apart from what the tests look for in it)
        const QString broken = xlstest::validateXls(xlsBytes);
        if (!broken.isEmpty()) {
            why = QStringLiteral("the .xls copy is malformed: ") + broken;
            return false;
        }
        if (!xls.openBinary(xlsBytes, &why)) return false;
        if (!wantOds) return true;
        if (!saveOds(original, &odsBytes, &odsReport, &why)) return false;
        return openBytes(odsBytes, QStringLiteral("copy.ods"), &ods, &why);
    }
    Sheet sheet(const Workbook &wb, int i) const
    {
        Sheet s;
        wb.readSheet(i, &s);
        return s;
    }
};

QByteArray simple(const QString &rows, const QString &after = QString(), const QString &head = QString(), const QByteArray &styles = QByteArray(), const QString &names = QString())
{
    return buildXlsx({worksheet(rows, after, head)}, QByteArray(), QString(), QString(), styles, QStringList(), names);
}

// The records of a copy's Workbook stream as they lie in the file: the id and the bytes of each (a CONTINUE record is a record of its own here).
struct RawRecord {
    quint16 id;
    QByteArray data;
};

QList<RawRecord> rawRecords(const QByteArray &xls, bool *wellFormed = nullptr)
{
    QList<RawRecord> out;
    jp::cfb::File f;
    QString why;
    if (!jp::cfb::read(xls, &f, &why)) {
        if (wellFormed) *wellFormed = false;
        return out;
    }
    const QByteArray d = f.stream(QStringLiteral("Workbook"));
    qsizetype at = 0;
    bool ok = true;
    while (at + 4 <= d.size()) {
        const quint16 id = quint8(d[at]) | (quint8(d[at + 1]) << 8), len = quint8(d[at + 2]) | (quint8(d[at + 3]) << 8);
        if (id == 0 && len == 0 && d.mid(at).count('\0') == d.size() - at) {   // (the zeros that fill the stream out to its smallest size)
            at = d.size();
            break;
        }
        if (len > 8224 || at + 4 + len > d.size()) {
            ok = false;
            break;
        }
        out.append({id, d.mid(at + 4, len)});
        at += 4 + len;
    }
    if (at != d.size()) ok = false;
    if (wellFormed) *wellFormed = ok;
    return out;
}

// The records as the stream has them with the CONTINUE records that follow each joined to it; `ends` says where each piece ends, since a string cut between two pieces has the byte of flags first in the next.
struct LogicalRecord {
    quint16 id;
    QByteArray data;
    QList<qsizetype> ends;
    int pieces() const { return int(ends.size()); }
};

QList<LogicalRecord> logicalRecords(const QByteArray &xls)
{
    QList<LogicalRecord> out;
    for (const RawRecord &r : rawRecords(xls)) {
        if (r.id == 0x003C && !out.isEmpty()) {
            out.last().data += r.data;
            out.last().ends << out.last().data.size();
        } else {
            out.append({r.id, r.data, {r.data.size()}});
        }
    }
    return out;
}

// Strings as the format has them: a count of 2 bytes, a byte whose lowest bit says one or two bytes for each character, and the characters, which may go on in the next piece after a byte of flags.
struct StringReader {
    const LogicalRecord &r;
    qsizetype pos = 0;
    bool lastWide = false;
    quint8 u8() { return quint8(r.data.at(pos++)); }
    int u16()
    {
        const int a = u8();
        return a | (u8() << 8);
    }
    QString string()
    {
        const int n = u16();
        bool wide = u8() & 1;
        lastWide = wide;
        QString s;
        while (s.size() < n) {
            int piece = 0;
            while (piece < r.ends.size() && pos >= r.ends[piece]) ++piece;
            if (piece > 0 && pos == r.ends[piece - 1]) {
                wide = u8() & 1;
                continue;
            }
            const qsizetype room = (r.ends[piece] - pos) / (wide ? 2 : 1);
            const qsizetype take = std::min<qsizetype>(room, n - s.size());
            for (qsizetype i = 0; i < take; ++i) {
                const int lo = u8();
                s += QChar(wide ? lo | (u8() << 8) : lo);
            }
        }
        return s;
    }
};

// What a copy's list of books and external sheets says: each book record (internal, the add-in's, or a link's with its address and sheet names), the entries of the list of external sheets, and the names of the add-in.
struct BookRecord {
    int sheets = 0;
    int cch = 0;
    QString address;
    bool wideAddress = false;
    QStringList names;
    int pieces = 1;
    bool isLink() const { return cch != 0x0401 && cch != 0x3A01; }
};
struct XtiEntry {
    int book, first, last;
};
struct ExternalPart {
    QList<BookRecord> books;
    QList<XtiEntry> xtis;
    QStringList addInNames;
    int externSheetPieces = 0;
};

ExternalPart externalPart(const QByteArray &xls)
{
    ExternalPart out;
    for (const LogicalRecord &r : logicalRecords(xls)) {
        if (r.id == 0x01AE) {
            StringReader in{r};
            BookRecord b;
            b.sheets = in.u16();
            b.cch = r.data.size() >= 4 ? quint8(r.data[2]) | (quint8(r.data[3]) << 8) : 0;
            b.pieces = r.pieces();
            if (b.isLink()) {
                in.pos = 2;
                b.address = in.string();
                b.wideAddress = in.lastWide;
                for (int i = 0; i < b.sheets; ++i) b.names << in.string();
            }
            out.books << b;
        } else if (r.id == 0x0017) {
            const int n = quint8(r.data[0]) | (quint8(r.data[1]) << 8);
            out.externSheetPieces = r.pieces();
            for (int i = 0; i < n; ++i) {
                const char *p = r.data.constData() + 2 + 6 * i;
                out.xtis << XtiEntry{quint8(p[0]) | (quint8(p[1]) << 8), quint8(p[2]) | (quint8(p[3]) << 8), quint8(p[4]) | (quint8(p[5]) << 8)};
            }
        } else if (r.id == 0x0023) {
            const int cch = quint8(r.data[6]);
            const bool wide = quint8(r.data[7]) & 1;
            QString name;
            for (int i = 0; i < cch; ++i) name += QChar(wide ? quint8(r.data[8 + 2 * i]) | (quint8(r.data[9 + 2 * i]) << 8) : quint8(r.data[8 + i]));
            out.addInNames << name;
        }
    }
    return out;
}

// The tokens of the formula in the first row at column `col` (A is 0) of the first sheet, as the file has them.
QByteArray formulaTokens(const QByteArray &xls, int col)
{
    for (const RawRecord &r : rawRecords(xls)) {
        if (r.id != 0x0006 || r.data.size() < 22) continue;
        const int row = quint8(r.data[0]) | (quint8(r.data[1]) << 8), c = quint8(r.data[2]) | (quint8(r.data[3]) << 8);
        if (row != 0 || c != col) continue;
        const int cce = quint8(r.data[20]) | (quint8(r.data[21]) << 8);
        return r.data.mid(22, cce);
    }
    return QByteArray();
}

// The tokens of the first array formula's record (the formula of the cell itself is a pointer to it).
QByteArray arrayFormulaTokens(const QByteArray &xls)
{
    for (const RawRecord &r : rawRecords(xls))
        if (r.id == 0x0221 && r.data.size() >= 14) return r.data.mid(14, quint8(r.data[12]) | (quint8(r.data[13]) << 8));
    return QByteArray();
}

// The notation of the codes in an address: "<1>" is the character with that number.
QString withCodes(QString text)
{
    static const QRegularExpression tag(QStringLiteral("<(\\d+)>"));
    for (QRegularExpressionMatch m = tag.match(text); m.hasMatch(); m = tag.match(text)) text.replace(m.capturedStart(), m.capturedLength(), QChar(m.captured(1).toInt()));
    return text;
}

QString slashes(QString path) { return path.replace(QLatin1Char('\\'), QLatin1Char('/')); }

// A workbook with links to other workbooks: link n (from 1) points at targets[n - 1], and its part names the sheets of sheetLists[n - 1].
QByteArray withLinks(const QString &rows, const QStringList &targets, const QList<QStringList> &sheetLists)
{
    QByteArray zip = buildXlsx({worksheet(rows)});
    QMap<QString, QByteArray> parts;
    jp::readZip(zip, parts);
    QString refs, overrides, relationships;
    for (int i = 0; i < targets.size(); ++i) {
        QString names;
        for (const QString &n : sheetLists.value(i)) names += QStringLiteral("<sheetName val=\"%1\"/>").arg(n.toHtmlEscaped());
        const QString part = QStringLiteral("xl/externalLinks/externalLink%1.xml").arg(i + 1);
        parts[part] = ("<externalLink xmlns=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\" xmlns:r=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships\"><externalBook r:id=\"rId1\"><sheetNames>"
                       + names + "</sheetNames></externalBook></externalLink>").toUtf8();
        parts[QStringLiteral("xl/externalLinks/_rels/externalLink%1.xml.rels").arg(i + 1)] =
            ("<Relationships xmlns=\"http://schemas.openxmlformats.org/package/2006/relationships\"><Relationship Id=\"rId1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/externalLinkPath\" Target=\""
             + targets[i].toHtmlEscaped() + "\" TargetMode=\"External\"/></Relationships>").toUtf8();
        overrides += QStringLiteral("<Override PartName=\"/%1\" ContentType=\"application/vnd.openxmlformats-officedocument.spreadsheetml.externalLink+xml\"/>").arg(part);
        relationships += QStringLiteral("<Relationship Id=\"rIdEx%1\" Type=\"http://schemas.openxmlformats.org/officeDocument/2006/relationships/externalLink\" Target=\"externalLinks/externalLink%1.xml\"/>").arg(i + 1);
        refs += QStringLiteral("<externalReference r:id=\"rIdEx%1\"/>").arg(i + 1);
    }
    parts[QStringLiteral("[Content_Types].xml")].replace("</Types>", (overrides + QStringLiteral("</Types>")).toUtf8());
    parts[QStringLiteral("xl/_rels/workbook.xml.rels")].replace("</Relationships>", (relationships + QStringLiteral("</Relationships>")).toUtf8());
    parts[QStringLiteral("xl/workbook.xml")].replace("</sheets>", ("</sheets><externalReferences>" + refs + "</externalReferences>").toUtf8());
    jp::ZipWriter z;
    for (auto it = parts.begin(); it != parts.end(); ++it) z.add(it.key(), it.value(), true);
    return z.finish();
}

// A workbook with one link to another workbook (its part names the sheets given), the link pointing at `target`.
QByteArray withOneLink(const QString &rows, const QString &target, const QStringList &sheets) { return withLinks(rows, {target}, {sheets}); }

QString manyOnes(int n)
{
    QStringList parts;
    for (int i = 0; i < n; ++i) parts << QStringLiteral("1");
    return QStringLiteral("{") + parts.join(QLatin1Char(',')) + QStringLiteral("}");
}

} // namespace

class SheetOldSaveTests : public QObject {
    Q_OBJECT

private Q_SLOTS:
    // ---- .xls

    void anXlsCopyHoldsValuesOfEveryKind()
    {
        Copies c;
        const QByteArray x = simple(row(1, num(QStringLiteral("A1"), 1.5) + str(QStringLiteral("B1"), QStringLiteral("héllo wörld")) + boolean(QStringLiteral("C1"), true)
                                              + err(QStringLiteral("D1"), QStringLiteral("#DIV/0!")) + num(QStringLiteral("E1"), -0.0001234) + num(QStringLiteral("F1"), 1e300))
                                    + row(2, num(QStringLiteral("A2"), 100) + num(QStringLiteral("B2"), 70000) + num(QStringLiteral("C2"), 1234567.25) + str(QStringLiteral("D2"), QStringLiteral("日本語"))
                                                 + num(QStringLiteral("E2"), 0.1)));
        QVERIFY2(c.make(x), qPrintable(c.why));
        QVERIFY(c.xls.isBinary());
        const Sheet a = c.sheet(c.original, 0), b = c.sheet(c.xls, 0);
        for (const char *ref : {"A1", "B1", "C1", "D1", "E1", "F1", "A2", "B2", "C2", "D2", "E2", "F2"})
            QCOMPARE(val(c.xls, b, QString::fromLatin1(ref)), val(c.original, a, QString::fromLatin1(ref)));
        QCOMPARE(c.xls.info().sheets[0].name, QStringLiteral("Sheet1"));
    }

    void anXlsCopyHoldsFormulasAndTheirResults()
    {
        Copies c;
        const QStringList formulas = {QStringLiteral("A1+B1*2"), QStringLiteral("SUM(A1:B2,C3)"), QStringLiteral("IF(A1>1,\"yes\",\"no\")"), QStringLiteral("-A1^2"),
                                      QStringLiteral("A1&\"x\"&B1"), QStringLiteral("AVERAGE(A:A)"), QStringLiteral("SUM(1:2)"), QStringLiteral("ROUND(A1,2)"),
                                      QStringLiteral("COUNTIF(A1:A9,\">1\")"), QStringLiteral("PI()"), QStringLiteral("A1%"), QStringLiteral("(A1+B1)*C1"),
                                      QStringLiteral("SUM({1,2;3,4})"), QStringLiteral("IF(A1,,2)"), QStringLiteral("$A$1+B$2+$C3"), QStringLiteral("Sheet2!A1+1"),
                                      QStringLiteral("'My Sheet'!$B$2*2"), QStringLiteral("TRUE"), QStringLiteral("#N/A"), QStringLiteral("MyName*2"), QStringLiteral("LEN(\"say \"\"hi\"\"\")"),
                                      QStringLiteral("EOMONTH(A1,1)"), QStringLiteral("NETWORKDAYS(A1,A1+10)+WEEKNUM(A1)"), QStringLiteral("YEARFRAC(A1,A1+365,1)")};
        QString rows;
        for (int i = 0; i < formulas.size(); ++i) rows += row(i + 1, num(QStringLiteral("A%1").arg(i + 1), 1) + fnum(QStringLiteral("B%1").arg(i + 1), formulas[i], 7.5));
        const QByteArray x = buildXlsx({worksheet(rows), worksheet(row(1, num(QStringLiteral("A1"), 2))), worksheet(row(2, num(QStringLiteral("B2"), 3)))}, QByteArray(), QString(), QString(),
                                       QByteArray(), QStringList{QStringLiteral("Sheet1"), QStringLiteral("Sheet2"), QStringLiteral("My Sheet")},
                                       QStringLiteral("<definedName name=\"MyName\">Sheet1!$A$1</definedName>"));
        QVERIFY2(c.make(x, false), qPrintable(c.why));
        const Sheet a = c.sheet(c.original, 0), b = c.sheet(c.xls, 0);
        for (int i = 0; i < formulas.size(); ++i) {
            const QString ref = QStringLiteral("B%1").arg(i + 1);
            QCOMPARE(formula(b, ref), formula(a, ref));
            QCOMPARE(val(c.xls, b, ref), val(c.original, a, ref));
        }
        QCOMPARE(c.xlsReport.formulasAsValues, qint64(0));
        QCOMPARE(c.xlsReport.formulas, qint64(formulas.size()));
    }

    // A range that runs to the last row or column of the new form runs to the last of the old; a reference that is gone keeps the sheet it was on.
    void aRangeToTheLastRowOrColumnIsCutAtTheOldFormsLast()
    {
        Copies c;
        const QStringList in = {QStringLiteral("SUM(Sheet2!$A:$XFD)"), QStringLiteral("SUM(A1:XFD1048576)"), QStringLiteral("INDEX(Sheet2!$1:$1048576,2,3)"), QStringLiteral("COUNT(B2:B1048576)"),
                                QStringLiteral("Sheet2!#REF!+1"), QStringLiteral("SUM(Sheet2!#REF!:Sheet2!#REF!)")};
        const QStringList out = {QStringLiteral("SUM(Sheet2!$A:$IV)"), QStringLiteral("SUM(A:IV)"), QStringLiteral("INDEX(Sheet2!A:IV,2,3)"), QStringLiteral("COUNT(B2:B65536)"),
                                 QStringLiteral("Sheet2!#REF!+1"), QString()};
        QString rows;
        for (int i = 0; i < in.size(); ++i) rows += row(i + 1, num(QStringLiteral("A%1").arg(i + 1), 1) + fnum(QStringLiteral("B%1").arg(i + 1), in[i], 5));
        const QByteArray x = buildXlsx({worksheet(rows), worksheet(row(1, num(QStringLiteral("A1"), 2)))});
        QVERIFY2(c.make(x, false), qPrintable(c.why));
        const Sheet b = c.sheet(c.xls, 0);
        for (int i = 0; i < in.size() - 1; ++i) QCOMPARE(formula(b, QStringLiteral("B%1").arg(i + 1)), out[i]);
        QVERIFY(c.xlsReport.formulasAsValues <= 1);
    }

    void aFormulaTheOldFormCannotHoldKeepsItsValue()
    {
        Copies c;
        const QString longText(300, QLatin1Char('x'));
        QStringList many;
        for (int i = 0; i < 31; ++i) many << QStringLiteral("A1");
        const QByteArray x = simple(row(1, num(QStringLiteral("A1"), 3) + fnum(QStringLiteral("B1"), QStringLiteral("LEN(\"%1\")").arg(longText), 33) + fnum(QStringLiteral("C1"), QStringLiteral("A1+XFD1"), 3)
                                              + fstr(QStringLiteral("D1"), QStringLiteral("SUM(%1)").arg(many.join(QLatin1Char(','))), QStringLiteral("3"))));
        QVERIFY2(c.make(x, false), qPrintable(c.why));
        const Sheet b = c.sheet(c.xls, 0);
        QCOMPARE(val(c.xls, b, QStringLiteral("B1")), QStringLiteral("n:33"));
        QCOMPARE(val(c.xls, b, QStringLiteral("C1")), QStringLiteral("n:3"));
        QCOMPARE(val(c.xls, b, QStringLiteral("D1")), QStringLiteral("s:3"));
        QVERIFY(!b.cells.find(0, 1)->hasFormula());
        QCOMPARE(c.xlsReport.formulasAsValues, qint64(3));
        QVERIFY(c.xlsReport.notKept.join(QLatin1Char(' ')).contains(QLatin1String("formula")));
    }

    // The old format has no code for #UNKNOWN!, so it is written as #N/A and Check Compatibility says how many cells that is, one line; the errors it has a code for are not listed.
    void anUnknownErrorIsListedAsOneLineAndWrittenAsNA()
    {
        Copies c;
        const QByteArray x = simple(row(1, err(QStringLiteral("A1"), QStringLiteral("#UNKNOWN!")) + err(QStringLiteral("B1"), QStringLiteral("#UNKNOWN!")) + err(QStringLiteral("C1"), QStringLiteral("#DIV/0!"))
                                              + num(QStringLiteral("D1"), 1)));
        QVERIFY2(c.make(x, false), qPrintable(c.why));
        const Sheet b = c.sheet(c.xls, 0);
        QCOMPARE(val(c.xls, b, QStringLiteral("A1")), QStringLiteral("e:#N/A"));
        QCOMPARE(val(c.xls, b, QStringLiteral("C1")), QStringLiteral("e:#DIV/0!"));
        QStringList lines;
        for (const QString &line : c.xlsReport.notKept)
            if (line.contains(QLatin1String("#UNKNOWN!"))) lines << line;
        QCOMPARE(lines.size(), 1);
        QVERIFY2(lines[0].contains(QLatin1String("(2)")), qPrintable(lines[0]));
        // (none of them: nothing is listed)
        Copies fine;
        QVERIFY2(fine.make(simple(row(1, err(QStringLiteral("A1"), QStringLiteral("#DIV/0!")))), false), qPrintable(fine.why));
        for (const QString &line : fine.xlsReport.notKept) QVERIFY2(!line.contains(QLatin1String("#UNKNOWN!")), qPrintable(line));
    }

    // A function the format has no number for (a newer one, an add-in's, a person's own) is called through its name, as the real files do, and comes back as it was written.
    void aFunctionWithNoNumberIsSavedByItsNameAndReadBack()
    {
        Copies c;
        const QStringList formulas = {QStringLiteral("_xlfn.CONCAT(A1,A1)"), QStringLiteral("MyCost(A1,2)+1"), QStringLiteral("_xll.HPVAL(A1)"), QStringLiteral("MyCost(1)*MyCost(2)"),
                                      QStringLiteral("_xlfn.TEXTJOIN(\",\",TRUE,A1)")};
        QString rows = num(QStringLiteral("A1"), 3);
        for (int i = 0; i < formulas.size(); ++i) rows += fnum(QStringLiteral("%1%2").arg(QChar('B' + i)).arg(1), formulas[i], 33);
        QVERIFY2(c.make(simple(row(1, rows)), false), qPrintable(c.why));
        const Sheet a = c.sheet(c.original, 0), b = c.sheet(c.xls, 0);
        for (int i = 0; i < formulas.size(); ++i) {
            const QString ref = QStringLiteral("%1%2").arg(QChar('B' + i)).arg(1);
            QCOMPARE(formula(a, ref), formulas[i]);
            QCOMPARE(formula(b, ref), formulas[i]);
            QCOMPARE(val(c.xls, b, ref), QStringLiteral("n:33"));
        }
        QCOMPARE(c.xlsReport.formulasAsValues, qint64(0));
    }

    // A formula that reads another workbook ("[1]Sheet1!A1") is written with the link as a book of the list of external sheets, with its address and its sheets, and reads back the same; a link
    // the workbook does not have is not guessed at, and the formula keeps its value.
    void aLinkToAnotherWorkbookIsSavedAndReadBack()
    {
        Copies c;
        const QStringList formulas = {QStringLiteral("[1]Sheet1!A1+1"), QStringLiteral("SUM('[1]Q 2'!$B$2:C3)"), QStringLiteral("[1]Sheet1!$A:$A"), QStringLiteral("'[1]Q 2'!B2*2"),
                                      QStringLiteral("SUM('[1]Sheet1:Q 2'!A1)")};
        QString rows = num(QStringLiteral("A1"), 3);
        for (int i = 0; i < formulas.size(); ++i) rows += fnum(QStringLiteral("%1%2").arg(QChar('B' + i)).arg(1), formulas[i], 33);
        rows += fnum(QStringLiteral("H1"), QStringLiteral("[2]Sheet1!A1"), 44);
        QVERIFY2(c.make(withOneLink(row(1, rows), QStringLiteral("C:\\data\\Costs.xlsx"), {QStringLiteral("Sheet1"), QStringLiteral("Q 2")}), false), qPrintable(c.why));
        const Sheet a = c.sheet(c.original, 0), b = c.sheet(c.xls, 0);
        for (int i = 0; i < formulas.size(); ++i) {
            const QString ref = QStringLiteral("%1%2").arg(QChar('B' + i)).arg(1);
            QCOMPARE(formula(a, ref), formulas[i]);
            QVERIFY2(formula(b, ref) == formulas[i], qPrintable(ref + QLatin1Char(' ') + formula(b, ref)));
            QCOMPARE(val(c.xls, b, ref), QStringLiteral("n:33"));
        }
        QVERIFY(formula(b, QStringLiteral("H1")).isEmpty());
        QCOMPARE(val(c.xls, b, QStringLiteral("H1")), QStringLiteral("n:44"));
        QCOMPARE(c.xlsReport.formulasAsValues, qint64(1));
        int books = 0;
        bool named = false;
        for (const RawRecord &r : rawRecords(c.xlsBytes))
            if (r.id == 0x01AE) {
                ++books;
                if (r.data.contains("Costs.xlsx")) named = true;
            }
        QCOMPARE(books, 3);   // this workbook's, the add-in's, and the link
        QVERIFY(named);
    }

    // The address of a link is written with the format's own codes (1 and a drive letter, or 1 and "@" for a network path, 3 between folders, 4 for a folder up, 5 and a length for a web address; no
    // brackets) after the code 1 that says it is a file's address, and is read back as the path it stands for. Bytes are checked against the codes, as real files and the other open-source suite write them.
    void aLinksAddressIsWrittenInTheFormatsPathCodesAndReadBack()
    {
        struct Case {
            QString target, written, back;
            bool wide;
        };
        const QList<Case> cases = {
            {QStringLiteral("C:\\data\\Costs.xlsx"), QStringLiteral("<1><1>Cdata<3>Costs.xlsx"), QStringLiteral("C:\\data\\Costs.xlsx"), false},
            {QStringLiteral("\\\\srv\\share\\a.xlsx"), QStringLiteral("<1><1>@srv<3>share<3>a.xlsx"), QStringLiteral("\\\\srv\\share\\a.xlsx"), false},
            {QStringLiteral("..\\a.xlsx"), QStringLiteral("<1><4>a.xlsx"), QStringLiteral("..\\a.xlsx"), false},
            {QStringLiteral("..\\..\\up\\a.xlsx"), QStringLiteral("<1><4><4>up<3>a.xlsx"), QStringLiteral("..\\..\\up\\a.xlsx"), false},
            {QStringLiteral("a.xlsx"), QStringLiteral("<1>a.xlsx"), QStringLiteral("a.xlsx"), false},
            {QStringLiteral("sub/a.xlsx"), QStringLiteral("<1>sub<3>a.xlsx"), QStringLiteral("sub\\a.xlsx"), false},
            {QStringLiteral("http://h/x.xlsx"), QStringLiteral("<1><5><15>http://h/x.xlsx"), QStringLiteral("http://h/x.xlsx"), false},
            {QStringLiteral("file:///C:/My%20Docs/a.xlsx"), QStringLiteral("<1><1>CMy Docs<3>a.xlsx"), QStringLiteral("C:\\My Docs\\a.xlsx"), false},
            {QString::fromUtf8("C:\\\xE3\x83\x87\xE3\x83\xBC\xE3\x82\xBF\\\xE5\xA3\xB2\xE4\xB8\x8A.xlsx"), withCodes(QStringLiteral("<1><1>C")) + QString::fromUtf8("\xE3\x83\x87\xE3\x83\xBC\xE3\x82\xBF") + QChar(3) + QString::fromUtf8("\xE5\xA3\xB2\xE4\xB8\x8A.xlsx"),
             QString::fromUtf8("C:\\\xE3\x83\x87\xE3\x83\xBC\xE3\x82\xBF\\\xE5\xA3\xB2\xE4\xB8\x8A.xlsx"), true},
        };
        for (const Case &k : cases) {
            Copies c;
            QVERIFY2(c.make(withOneLink(row(1, num(QStringLiteral("A1"), 3) + fnum(QStringLiteral("B1"), QStringLiteral("[1]Sheet1!A1+1"), 33)), k.target, {QStringLiteral("Sheet1")}), false), qPrintable(c.why));
            const ExternalPart part = externalPart(c.xlsBytes);
            QCOMPARE(part.books.size(), 3);   // this workbook's, the add-in's, and the link
            const BookRecord &b = part.books[2];
            QVERIFY(b.isLink());
            QCOMPARE(b.address, withCodes(k.written));
            QCOMPARE(b.wideAddress, k.wide);
            QCOMPARE(b.sheets, 1);
            QCOMPARE(b.names, QStringList{QStringLiteral("Sheet1")});
            const auto links = ExternalBooks::read(c.xls, QString());
            QVERIFY2(links, qPrintable(k.target));
            QCOMPARE(links->count(), 1);
            QCOMPARE(links->target(1), k.back);
            QCOMPARE(links->sheetNames(1), QStringList{QStringLiteral("Sheet1")});
            // (the same file the original named)
            const auto original = ExternalBooks::read(c.original, QString());
            QVERIFY(original);
            QCOMPARE(slashes(links->filePath(1)), slashes(original->filePath(1)));
            QCOMPARE(links->isNetwork(1), original->isNetwork(1));
        }
    }

    // The sheet of the other workbook a reference names is its place in the book record's list of sheets, through the list of external sheets, whose entry names the book (the third: this workbook's,
    // the add-in's, then the links'); a sheet of a span names the first and the last.
    void aReferenceToAnotherWorkbookNamesTheBookAndTheSheetByPlace()
    {
        Copies c;
        const QString rows = num(QStringLiteral("A1"), 3) + fnum(QStringLiteral("B1"), QStringLiteral("[1]Sheet1!A1+1"), 33) + fnum(QStringLiteral("C1"), QStringLiteral("'[1]Q 2'!B2*2"), 33)
                             + fnum(QStringLiteral("D1"), QStringLiteral("SUM('[1]Sheet1:Q 2'!A1)"), 33);
        QVERIFY2(c.make(withOneLink(row(1, rows), QStringLiteral("C:\\data\\Costs.xlsx"), {QStringLiteral("Sheet1"), QStringLiteral("Q 2")}), false), qPrintable(c.why));
        const ExternalPart part = externalPart(c.xlsBytes);
        QCOMPARE(part.books.value(2).names, (QStringList{QStringLiteral("Sheet1"), QStringLiteral("Q 2")}));
        const int expectFirst[] = {0, 1, 0}, expectLast[] = {0, 1, 1};
        for (int i = 0; i < 3; ++i) {
            const QByteArray t = formulaTokens(c.xlsBytes, 1 + i);
            // (a value operand of + and *, and the argument of SUM, which is a reference: the tokens that read a cell of another sheet, with the class of their place)
            const int token = quint8(t[0]);
            QVERIFY2((token & 0x1F) == 0x1A, qPrintable(QString::number(token, 16)));
            QCOMPARE(token, i == 2 ? 0x3A : 0x5A);
            const int ixti = quint8(t[1]) | (quint8(t[2]) << 8);
            QVERIFY(ixti < part.xtis.size());
            QCOMPARE(part.xtis[ixti].book, 2);
            QCOMPARE(part.xtis[ixti].first, expectFirst[i]);
            QCOMPARE(part.xtis[ixti].last, expectLast[i]);
        }
    }

    // A formula that reads another workbook keeps its link through saving to the old form, opening that, and saving again to the old form, to the XML form, and to the OpenDocument form: the formula, the
    // address, and the sheets stay (and where the form cannot hold the link, the value is what is written, never a "[1]" that means nothing).
    void aLinkSurvivesSavingAndOpeningAgainInEveryForm()
    {
        Copies c;
        const QStringList formulas = {QStringLiteral("[1]Sheet1!A1+1"), QStringLiteral("SUM('[1]Q 2'!$B$2:C3)"), QStringLiteral("SUM('[1]Sheet1:Q 2'!A1)")};
        QString rows = num(QStringLiteral("A1"), 3);
        for (int i = 0; i < formulas.size(); ++i) rows += fnum(QStringLiteral("%1%2").arg(QChar('B' + i)).arg(1), formulas[i], 33);
        const QStringList sheets = {QStringLiteral("Sheet1"), QStringLiteral("Q 2")};
        const QString target = QStringLiteral("C:\\data\\Costs.xlsx");
        QVERIFY2(c.make(withOneLink(row(1, rows), target, sheets), false), qPrintable(c.why));
        auto checkFormulas = [&](const Workbook &wb, const char *what) {
            const Sheet s = c.sheet(wb, 0);
            for (int i = 0; i < formulas.size(); ++i) QVERIFY2(formula(s, QStringLiteral("%1%2").arg(QChar('B' + i)).arg(1)) == formulas[i], what);
        };
        auto checkLink = [&](const Workbook &wb, const char *what) {
            const auto links = ExternalBooks::read(wb, QString());
            QVERIFY2(links && links->count() == 1, what);
            QCOMPARE(links->target(1), target);
            QCOMPARE(links->sheetNames(1), sheets);
        };
        checkFormulas(c.xls, "xls");
        checkLink(c.xls, "xls");
        // to the old form again
        QByteArray again;
        CopyReport report;
        QVERIFY2(saveXls(c.xls, &again, &report, &c.why), qPrintable(c.why));
        QCOMPARE(report.formulasAsValues, qint64(0));
        Workbook second;
        QVERIFY2(second.openBinary(again, &c.why), qPrintable(c.why));
        checkFormulas(second, "xls twice");
        checkLink(second, "xls twice");
        // to the XML form: the link has its part, its address in the relationships, and its place in the workbook's list, and the formulas are formulas
        QByteArray xml;
        QVERIFY2(saveXlsx(c.xls, SaveChanges(), &xml, &c.why, nullptr), qPrintable(c.why));
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(xml, parts));
        QVERIFY(parts.contains(QStringLiteral("xl/externalLinks/externalLink1.xml")));
        QVERIFY(parts.value(QStringLiteral("xl/workbook.xml")).contains("<externalReference r:id="));
        QVERIFY(parts.value(QStringLiteral("xl/externalLinks/externalLink1.xml")).contains("<sheetName val=\"Q 2\"/>"));
        QVERIFY(parts.value(QStringLiteral("xl/externalLinks/_rels/externalLink1.xml.rels")).contains("Target=\"C:\\data\\Costs.xlsx\""));
        Workbook third;
        QVERIFY2(openXlsx(xml, &third, &c.why), qPrintable(c.why));
        checkFormulas(third, "xlsx");
        checkLink(third, "xlsx");
        QByteArray fromXml;
        QVERIFY2(saveXls(third, &fromXml, &report, &c.why), qPrintable(c.why));
        Workbook fourth;
        QVERIFY2(fourth.openBinary(fromXml, &c.why), qPrintable(c.why));
        checkFormulas(fourth, "xlsx to xls");
        checkLink(fourth, "xlsx to xls");
        // to OpenDocument: the formulas and the link's address stay (it too keeps links)
        QByteArray ods;
        QVERIFY2(saveOds(c.xls, &ods, &report, &c.why), qPrintable(c.why));
        Workbook opened;
        QVERIFY2(openBytes(ods, QStringLiteral("copy.ods"), &opened, &c.why), qPrintable(c.why));
        const Sheet o = c.sheet(opened, 0);
        for (int i = 0; i < formulas.size(); ++i) {
            const QString ref = QStringLiteral("%1%2").arg(QChar('B' + i)).arg(1);
            QVERIFY2(formula(o, ref) == formulas[i], qPrintable(ref));
        }
    }

    // One link through every pair of forms (the XML form, the old binary form, OpenDocument), and a third save in each: the formula text (which has the link's number and the sheet's name), the address, and
    // the sheets a form lists stay the same, and no formula is ever written with a number that means nothing.
    void aLinkSurvivesEveryPairOfFormsAndASecondSaveInEach()
    {
        Copies c;
        const QStringList formulas = {QStringLiteral("[1]Sheet1!A1+1"), QStringLiteral("SUM('[1]Q 2'!$B$2:C3)"), QStringLiteral("SUM('[1]Sheet1:Q 2'!A1)")};
        QString rows = num(QStringLiteral("A1"), 3);
        for (int i = 0; i < formulas.size(); ++i) rows += fnum(QStringLiteral("%1%2").arg(QChar('B' + i)).arg(1), formulas[i], 33);
        const QStringList sheets = {QStringLiteral("Sheet1"), QStringLiteral("Q 2")};
        QVERIFY2(c.make(withOneLink(row(1, rows), QStringLiteral("C:\\data\\Costs.xlsx"), sheets), false), qPrintable(c.why));
        const QStringList names = {QStringLiteral("xlsx"), QStringLiteral("xls"), QStringLiteral("ods")};
        auto save = [&](const Workbook &wb, int form, Workbook *out) {
            QByteArray bytes;
            CopyReport report;
            if (form == 0) {
                if (!saveXlsx(wb, SaveChanges(), &bytes, &c.why, nullptr)) return false;
                return openXlsx(bytes, out, &c.why);
            }
            if (form == 1) {
                if (!saveXls(wb, &bytes, &report, &c.why)) return false;
                return out->openBinary(bytes, &c.why) && report.formulasAsValues == 0;
            }
            if (!saveOds(wb, &bytes, &report, &c.why)) return false;
            return openBytes(bytes, QStringLiteral("copy.ods"), out, &c.why) && report.formulasAsValues == 0;
        };
        // (the address as the form has it: a file's path, or the same as an address)
        auto samePlace = [](QString a) { return a.replace(QLatin1Char('\\'), QLatin1Char('/')).remove(QStringLiteral("file:///")).toLower(); };
        int checked = 0;
        for (int first = 0; first < 3; ++first)
            for (int second = 0; second < 3; ++second)
                for (int third = 0; third < 3; ++third) {
                    Workbook a, b, d;
                    const QByteArray what = (names[first] + " " + names[second] + " " + names[third]).toUtf8();
                    QVERIFY2(save(c.xls, first, &a), what.constData());
                    QVERIFY2(save(a, second, &b), what.constData());
                    QVERIFY2(save(b, third, &d), what.constData());
                    for (const Workbook *wb : {&a, &b, &d}) {
                        const Sheet s = c.sheet(*wb, 0);
                        for (int i = 0; i < formulas.size(); ++i) {
                            const QString ref = QStringLiteral("%1%2").arg(QChar('B' + i)).arg(1);
                            QVERIFY2(formula(s, ref) == formulas[i], what.constData());
                            QVERIFY2(!formula(s, ref).isEmpty(), what.constData());
                        }
                        const auto links = ExternalBooks::read(*wb, QString());
                        QVERIFY2(links && links->count() == 1, what.constData());
                        QVERIFY2(samePlace(links->target(1)) == QLatin1String("c:/data/costs.xlsx"), what.constData());
                        // (the sheets are listed by the old and XML forms; OpenDocument names them only in the formulas)
                        QVERIFY2(links->sheetNames(1) == sheets || links->sheetNames(1).isEmpty(), what.constData());
                    }
                    if (first != 2 && second != 2) QVERIFY2(ExternalBooks::read(b, QString())->sheetNames(1) == sheets, what.constData());
                    ++checked;
                }
        QCOMPARE(checked, 27);
    }

    // A formula whose link is not in the workbook for any reason (here the link's address is not a file's, so the reader keeps no address) is written as its value by every writer: the old form, and the XML form.
    void aFormulaWhoseLinkHasNoAddressIsNeverWrittenWithADanglingNumber()
    {
        Copies c;
        QVERIFY2(c.make(withOneLink(row(1, num(QStringLiteral("A1"), 3) + fnum(QStringLiteral("B1"), QStringLiteral("[1]Sheet1!A1+1"), 33)), QStringLiteral("C:\\data\\Costs.xlsx"), {QStringLiteral("Sheet1")}), false), qPrintable(c.why));
        // the first character of the book record's address says what kind of address it is: 1 for a file, and anything else is not one the reader keeps
        jp::cfb::File file;
        QVERIFY(jp::cfb::read(c.xlsBytes, &file, &c.why));
        QByteArray stream = file.stream(QStringLiteral("Workbook"));
        int books = 0;
        for (qsizetype at = 0; at + 4 <= stream.size();) {
            const int id = quint8(stream[at]) | (quint8(stream[at + 1]) << 8), len = quint8(stream[at + 2]) | (quint8(stream[at + 3]) << 8);
            if (id == 0x01AE && ++books == 3) stream[at + 4 + 5] = char(0x7E);
            at += 4 + len;
        }
        QCOMPARE(books, 3);
        QVERIFY(file.setStream(QStringLiteral("Workbook"), stream));
        Workbook broken;
        QVERIFY2(broken.openBinary(jp::cfb::write(file), &c.why), qPrintable(c.why));
        // (the formula is read with its number, and the link has no address)
        const Sheet read = c.sheet(broken, 0);
        QCOMPARE(formula(read, QStringLiteral("B1")), QStringLiteral("[1]Sheet1!A1+1"));
        const auto links = ExternalBooks::read(broken, QString());
        QVERIFY(links && links->count() == 1);
        QVERIFY(links->target(1).isEmpty());
        QByteArray xml;
        CopyReport report;
        QVERIFY2(saveXlsx(broken, SaveChanges(), &xml, &c.why, nullptr), qPrintable(c.why));
        Workbook reopened;
        QVERIFY2(openXlsx(xml, &reopened, &c.why), qPrintable(c.why));
        QVERIFY(formula(c.sheet(reopened, 0), QStringLiteral("B1")).isEmpty());
        QCOMPARE(val(reopened, c.sheet(reopened, 0), QStringLiteral("B1")), QStringLiteral("n:33"));
        QByteArray old;
        QVERIFY2(saveXls(broken, &old, &report, &c.why), qPrintable(c.why));
        QCOMPARE(report.formulasAsValues, qint64(1));
        QVERIFY(report.formulaReasons.join(QLatin1Char(' ')).contains(QLatin1String("no link with an address")));
    }

    // Links made in the session, and one whose address was changed there, are in the file the copy is made from (the save puts them in): the copy has them in the order the formulas number them.
    void linksMadeOrChangedInTheSessionAreWrittenToo()
    {
        QString why;
        const QString rows = num(QStringLiteral("A1"), 3) + fnum(QStringLiteral("B1"), QStringLiteral("[1]Sheet1!A1"), 5) + fnum(QStringLiteral("C1"), QStringLiteral("[2]Sheet1!A1+1"), 6);
        Workbook book;
        QVERIFY2(openXlsx(withOneLink(row(1, rows), QStringLiteral("C:\\data\\Costs.xlsx"), {QStringLiteral("Sheet1")}), &book, &why), qPrintable(why));
        SaveChanges changes;
        const QString part = book.package().relationshipsOfType(book.mainPart(), QStringLiteral("/externalLink")).value(0).target;
        QVERIFY(!part.isEmpty());
        changes.externalTargets[part] = QStringLiteral("E:\\moved\\Costs.xlsx");
        SaveChanges::NewExternalLink added;
        added.target = QStringLiteral("D:\\new\\Book.xlsx");
        added.sheetNames = {QStringLiteral("Sheet1")};
        changes.newExternalLinks.push_back(added);
        QByteArray xml;
        QVERIFY2(saveXlsx(book, changes, &xml, &why, nullptr), qPrintable(why));
        Workbook made;
        QVERIFY2(openXlsx(xml, &made, &why), qPrintable(why));
        QByteArray old;
        CopyReport report;
        QVERIFY2(saveXls(made, &old, &report, &why), qPrintable(why));
        QCOMPARE(report.formulasAsValues, qint64(0));
        const ExternalPart part2 = externalPart(old);
        QCOMPARE(part2.books.size(), 4);   // this workbook's, the add-in's, and the two links
        QCOMPARE(part2.books[2].address, withCodes(QStringLiteral("<1><1>Emoved<3>Costs.xlsx")));
        QCOMPARE(part2.books[3].address, withCodes(QStringLiteral("<1><1>Dnew<3>Book.xlsx")));
        Workbook reopened;
        QVERIFY2(reopened.openBinary(old, &why), qPrintable(why));
        Sheet s;
        QVERIFY(reopened.readSheet(0, &s));
        QCOMPARE(formula(s, QStringLiteral("B1")), QStringLiteral("[1]Sheet1!A1"));
        QCOMPARE(formula(s, QStringLiteral("C1")), QStringLiteral("[2]Sheet1!A1+1"));
        // and a workbook read from the old form takes a link made in the session after the ones it has
        SaveChanges more;
        more.newExternalLinks.push_back(added);
        QByteArray again;
        QVERIFY2(saveXlsx(reopened, more, &again, &why, nullptr), qPrintable(why));
        Workbook third;
        QVERIFY2(openXlsx(again, &third, &why), qPrintable(why));
        const auto links = ExternalBooks::read(third, QString());
        QVERIFY(links && links->count() == 3);
        QCOMPARE(links->target(1), QStringLiteral("E:\\moved\\Costs.xlsx"));
        QCOMPARE(links->target(2), QStringLiteral("D:\\new\\Book.xlsx"));
        QCOMPARE(links->target(3), QStringLiteral("D:\\new\\Book.xlsx"));
    }

    // A book record that does not fit one record (many or long sheet names) goes on in CONTINUE records with the byte of flags put first when a string is cut, and the list of external sheets goes
    // on only between its entries of 6 bytes; each is read back whole.
    void recordsOverTheSizeAreContinuedAsTheFormatRequires()
    {
        QStringList names;
        for (int i = 0; i < 255; ++i) names << QStringLiteral("Name %1 ").arg(i).leftJustified(30, QLatin1Char('x')) + QString(QChar(0x754C));   // (255 names of 31 wide characters: three pieces)
        Copies c;
        const QString rows = num(QStringLiteral("A1"), 3) + fnum(QStringLiteral("B1"), QStringLiteral("'[1]%1'!A1+1").arg(names.first()), 33) + fnum(QStringLiteral("C1"), QStringLiteral("'[1]%1'!A1*2").arg(names.last()), 44);
        QVERIFY2(c.make(withOneLink(row(1, rows), QStringLiteral("C:\\data\\Costs.xlsx"), names), false), qPrintable(c.why));
        QCOMPARE(c.xlsReport.formulasAsValues, qint64(0));
        const ExternalPart part = externalPart(c.xlsBytes);
        QCOMPARE(part.books.value(2).names, names);
        QVERIFY(part.books.value(2).pieces >= 3);
        bool well = false;
        const QList<RawRecord> raw = rawRecords(c.xlsBytes, &well);
        QVERIFY(well);
        for (int i = 0; i < raw.size(); ++i) {
            QVERIFY(raw[i].data.size() <= 8224);
        }
        const auto links = ExternalBooks::read(c.xls, QString());
        QVERIFY(links);
        QCOMPARE(links->sheetNames(1), names);
        const Sheet s = c.sheet(c.xls, 0);
        QCOMPARE(formula(s, QStringLiteral("B1")), QStringLiteral("'[1]%1'!A1+1").arg(names.first()));
        QCOMPARE(formula(s, QStringLiteral("C1")), QStringLiteral("'[1]%1'!A1*2").arg(names.last()));
    }

    void theListOfExternalSheetsIsContinuedOnlyBetweenItsEntries()
    {
        QStringList names;
        for (int i = 1; i <= 70; ++i) names << QStringLiteral("Tab %1").arg(i);
        QStringList formulas;
        for (int a = 1; a <= 70 && formulas.size() < 1500; ++a)
            for (int b = a + 1; b <= 70 && formulas.size() < 1500; ++b) formulas << QStringLiteral("SUM('[1]Tab %1:Tab %2'!A1)").arg(a).arg(b);
        QString rows;
        for (int i = 0; i < formulas.size(); ++i) rows += row(i + 1, fnum(QStringLiteral("A%1").arg(i + 1), formulas[i], 7));
        Copies c;
        QVERIFY2(c.make(withOneLink(rows, QStringLiteral("C:\\data\\Costs.xlsx"), names), false), qPrintable(c.why));
        QCOMPARE(c.xlsReport.formulas, qint64(1500));
        QCOMPARE(c.xlsReport.formulasAsValues, qint64(0));
        const ExternalPart part = externalPart(c.xlsBytes);
        QVERIFY(part.xtis.size() >= 1500);
        QVERIFY(part.externSheetPieces >= 2);
        // the pieces of the record, as they lie: the first holds the count and whole entries, every one holds whole entries, and none is over the most
        int seen = 0, pieces = 0;
        const QList<RawRecord> raw = rawRecords(c.xlsBytes);
        for (int i = 0; i < raw.size(); ++i) {
            if (raw[i].id != 0x0017) continue;
            for (int k = i; k < raw.size() && (k == i || raw[k].id == 0x003C); ++k, ++pieces) {
                QVERIFY(raw[k].data.size() <= 8224);
                const qsizetype entries = raw[k].data.size() - (k == i ? 2 : 0);
                QCOMPARE(entries % 6, qsizetype(0));
                seen += int(entries / 6);
            }
            break;
        }
        QCOMPARE(pieces, part.externSheetPieces);
        QCOMPARE(seen, int(part.xtis.size()));
        const Sheet s = c.sheet(c.xls, 0);
        for (int i : {0, 1, 69, 700, 1499}) QCOMPARE(formula(s, QStringLiteral("A%1").arg(i + 1)), formulas[i]);
    }

    // A reference that is gone ("Sheet2!#REF!") is the token for it with the class of the place it stands in, as the tokens for a cell or a name have: 0x5C in a value, 0x7C in an array formula, 0x3C
    // where a reference is meant (an argument of SUM); the sheet is the sheet's place in the list of external sheets.
    void aReferenceThatIsGoneHasTheClassOfItsPlace()
    {
        Copies c;
        const QByteArray x = buildXlsx({worksheet(row(1, num(QStringLiteral("A1"), 1) + fnum(QStringLiteral("B1"), QStringLiteral("Sheet2!#REF!+1"), 5)
                                                       + QStringLiteral("<c r=\"C1\"><f t=\"array\" ref=\"C1\">Sheet2!#REF!+1</f><v>2</v></c>")
                                                       + fnum(QStringLiteral("D1"), QStringLiteral("SUM(Sheet2!#REF!)"), 5))),
                                        worksheet(row(1, num(QStringLiteral("A1"), 2)))});
        QVERIFY2(c.make(x, false), qPrintable(c.why));
        const ExternalPart part = externalPart(c.xlsBytes);
        const struct {
            int col, token;
        } expected[] = {{1, 0x5C}, {2, 0x7C}, {3, 0x3C}};
        for (const auto &e : expected) {
            const QByteArray t = e.col == 2 ? arrayFormulaTokens(c.xlsBytes) : formulaTokens(c.xlsBytes, e.col);
            QVERIFY(t.size() >= 7);
            QCOMPARE(quint8(t[0]), quint8(e.token));
            const int ixti = quint8(t[1]) | (quint8(t[2]) << 8);
            QVERIFY(ixti < part.xtis.size());
            QCOMPARE(part.xtis[ixti].book, 0);
            QCOMPARE(part.xtis[ixti].first, 1);
            QCOMPARE(part.xtis[ixti].last, 1);
            QCOMPARE(t.mid(3, 4), QByteArray(4, '\0'));
        }
        const Sheet s = c.sheet(c.xls, 0);
        QCOMPARE(formula(s, QStringLiteral("B1")), QStringLiteral("Sheet2!#REF!+1"));
        QCOMPARE(formula(s, QStringLiteral("C1")), QStringLiteral("Sheet2!#REF!+1"));
    }

    // The names of functions are the same whatever their case: one record for the name in the add-in's list, and the same place in each call.
    void functionNamesCompareWithoutRegardToCase()
    {
        Copies c;
        QString rows = num(QStringLiteral("A1"), 3) + fnum(QStringLiteral("B1"), QStringLiteral("MyCost(A1,2)"), 33) + fnum(QStringLiteral("C1"), QStringLiteral("MYCOST(A1)"), 33) + fnum(QStringLiteral("D1"), QStringLiteral("mycost(1)+1"), 33)
                       + fnum(QStringLiteral("E1"), QStringLiteral("Other(1)"), 33);
        QVERIFY2(c.make(simple(row(1, rows)), false), qPrintable(c.why));
        QCOMPARE(c.xlsReport.formulasAsValues, qint64(0));
        const ExternalPart part = externalPart(c.xlsBytes);
        QCOMPARE(part.addInNames, (QStringList{QStringLiteral("MyCost"), QStringLiteral("Other")}));
        // the name comes first among a call's tokens: the token for a name of the add-in's book, then its place in that book's list of names
        const int expectPlace[] = {1, 1, 1, 2};
        for (int i = 0; i < 4; ++i) {
            const QByteArray t = formulaTokens(c.xlsBytes, 1 + i);
            QCOMPARE(quint8(t[0]), quint8(0x39));
            const int ixti = quint8(t[1]) | (quint8(t[2]) << 8);
            QCOMPARE(part.xtis.value(ixti).book, 1);
            QCOMPARE(quint8(t[3]) | (quint8(t[4]) << 8), expectPlace[i]);
        }
    }

    // What the format cannot hold of calls by name, links, and sheets of links is not guessed at: each formula keeps its value, and the message says which limit it was. The count of what is kept is checked,
    // so a limit that is not there would show.
    void theLimitsOfNamedCallsAndLinksKeepTheValueAndSayWhich()
    {
        auto joined = [](const Copies &c) { return c.xlsReport.formulaReasons.join(QLatin1Char('\n')); };
        {   // more than 255 different functions called by name
            QString rows;
            for (int i = 1; i <= 256; ++i) rows += row(i, fnum(QStringLiteral("A%1").arg(i), QStringLiteral("Cost%1x(1)").arg(i), 9));
            Copies c;
            QVERIFY2(c.make(simple(rows), false), qPrintable(c.why));
            QCOMPARE(c.xlsReport.formulas, qint64(255));
            QCOMPARE(c.xlsReport.formulasAsValues, qint64(1));
            QVERIFY2(joined(c).contains(QLatin1String("255 different functions")), qPrintable(joined(c)));
            QCOMPARE(val(c.xls, c.sheet(c.xls, 0), QStringLiteral("A256")), QStringLiteral("n:9"));
        }
        {   // a call by name takes 29 arguments, and a function of the format 30
            QStringList many29, many30;
            for (int i = 0; i < 30; ++i) (i < 29 ? many29 : many30) << QStringLiteral("1");
            many30 = many29 + QStringList{QStringLiteral("1")};
            Copies c;
            QVERIFY2(c.make(simple(row(1, fnum(QStringLiteral("A1"), QStringLiteral("MyCost(%1)").arg(many29.join(QLatin1Char(','))), 9) + fnum(QStringLiteral("B1"), QStringLiteral("MyCost(%1)").arg(many30.join(QLatin1Char(','))), 9)
                                               + fnum(QStringLiteral("C1"), QStringLiteral("SUM(%1)").arg(many30.join(QLatin1Char(','))), 9) + fnum(QStringLiteral("D1"), QStringLiteral("SUM(%1,1)").arg(many30.join(QLatin1Char(','))), 9))), false),
                     qPrintable(c.why));
            QCOMPARE(c.xlsReport.formulas, qint64(2));
            QCOMPARE(c.xlsReport.formulasAsValues, qint64(2));
            QVERIFY2(joined(c).contains(QLatin1String("29 arguments")), qPrintable(joined(c)));
            QVERIFY2(joined(c).contains(QLatin1String("30 arguments")), qPrintable(joined(c)));
        }
        {   // a name of 255 characters is called, one of 256 is not (the format cannot call it)
            const QString ok = QStringLiteral("F") + QString(254, QLatin1Char('x')), tooLong = QStringLiteral("F") + QString(255, QLatin1Char('x'));
            Copies c;
            QVERIFY2(c.make(simple(row(1, fnum(QStringLiteral("A1"), ok + QStringLiteral("(1)"), 9) + fnum(QStringLiteral("B1"), tooLong + QStringLiteral("(1)"), 9))), false), qPrintable(c.why));
            QCOMPARE(c.xlsReport.formulas, qint64(1));
            QCOMPARE(c.xlsReport.formulasAsValues, qint64(1));
            QVERIFY2(joined(c).contains(QLatin1String("255 characters")), qPrintable(joined(c)));
            QCOMPARE(formula(c.sheet(c.xls, 0), QStringLiteral("A1")), ok + QStringLiteral("(1)"));
        }
        {   // 250 links, not 251
            QStringList targets;
            for (int i = 1; i <= 251; ++i) targets << QStringLiteral("C:\\data\\Book%1.xlsx").arg(i);
            QList<QStringList> sheets;
            for (int i = 0; i < 251; ++i) sheets << QStringList{QStringLiteral("Sheet1")};
            Copies c;
            QVERIFY2(c.make(withLinks(row(1, fnum(QStringLiteral("A1"), QStringLiteral("[250]Sheet1!A1"), 9) + fnum(QStringLiteral("B1"), QStringLiteral("[251]Sheet1!A1"), 9)), targets, sheets), false), qPrintable(c.why));
            QCOMPARE(c.xlsReport.formulas, qint64(1));
            QCOMPARE(c.xlsReport.formulasAsValues, qint64(1));
            QVERIFY2(joined(c).contains(QLatin1String("250 links")), qPrintable(joined(c)));
            const auto links = ExternalBooks::read(c.xls, QString());
            QVERIFY(links);
            QCOMPARE(links->count(), 250);
            QCOMPARE(links->target(250), QStringLiteral("C:\\data\\Book250.xlsx"));
        }
        {   // an address of 255 characters once written, not 256 (the book record's count of them is 1 to 255)
            const QString shorter = QStringLiteral("C:\\") + QString(255 - 3 - 5, QLatin1Char('d')) + QStringLiteral(".xlsx"), longer = shorter + QLatin1Char('d');
            QCOMPARE(shorter.size(), 255);
            Copies c;
            QVERIFY2(c.make(withLinks(row(1, fnum(QStringLiteral("A1"), QStringLiteral("[1]Sheet1!A1"), 9) + fnum(QStringLiteral("B1"), QStringLiteral("[2]Sheet1!A1"), 9)), {shorter, longer},
                                      {QStringList{QStringLiteral("Sheet1")}, QStringList{QStringLiteral("Sheet1")}}), false), qPrintable(c.why));
            QCOMPARE(c.xlsReport.formulas, qint64(1));
            QCOMPARE(c.xlsReport.formulasAsValues, qint64(1));
            QVERIFY2(joined(c).contains(QLatin1String("255 characters")), qPrintable(joined(c)));
            const auto links = ExternalBooks::read(c.xls, QString());
            QVERIFY(links && links->count() >= 1);
            QCOMPARE(links->target(1), shorter);
            for (const RawRecord &r : rawRecords(c.xlsBytes))   // (no book record has a count the format does not have: 1 to 255, or the two marks)
                if (r.id == 0x01AE) {
                    const int cch = quint8(r.data[2]) | (quint8(r.data[3]) << 8);
                    QVERIFY2(cch == 0x0401 || cch == 0x3A01 || (cch >= 1 && cch <= 255), qPrintable(QString::number(cch)));
                }
        }
        {   // a web address: its count is one byte, and the two codes and the count come first in the 255 characters the record may have, so an address of 252 is written and one of 253 is not
            const QString shorter = QStringLiteral("http://h.example/") + QString(252 - 17 - 5, QLatin1Char('d')) + QStringLiteral(".xlsx"), longer = shorter + QLatin1Char('d');
            QCOMPARE(shorter.size(), 252);
            Copies c;
            QVERIFY2(c.make(withLinks(row(1, fnum(QStringLiteral("A1"), QStringLiteral("[1]Sheet1!A1"), 9) + fnum(QStringLiteral("B1"), QStringLiteral("[2]Sheet1!A1"), 9)), {shorter, longer},
                                      {QStringList{QStringLiteral("Sheet1")}, QStringList{QStringLiteral("Sheet1")}}), false), qPrintable(c.why));
            QCOMPARE(c.xlsReport.formulas, qint64(1));
            QCOMPARE(c.xlsReport.formulasAsValues, qint64(1));
            const auto links = ExternalBooks::read(c.xls, QString());
            QVERIFY(links && links->count() >= 1);
            QCOMPARE(links->target(1), shorter);
        }
        {   // the names of another workbook's sheets: 31 characters are written, 32 are not; the names the workbook lists are cut to 31 and never written empty
            const QString ok = QString(31, QLatin1Char('n')), tooLong = QString(32, QLatin1Char('n'));
            Copies c;
            QVERIFY2(c.make(withOneLink(row(1, fnum(QStringLiteral("A1"), QStringLiteral("[1]%1!A1").arg(ok), 9) + fnum(QStringLiteral("B1"), QStringLiteral("[1]%1!A1").arg(tooLong), 9)),
                                        QStringLiteral("C:\\data\\Costs.xlsx"), {QString(40, QLatin1Char('L')), QString()}), false), qPrintable(c.why));
            QCOMPARE(c.xlsReport.formulas, qint64(1));
            QCOMPARE(c.xlsReport.formulasAsValues, qint64(1));
            QVERIFY2(joined(c).contains(QLatin1String("31 characters")), qPrintable(joined(c)));
            const auto links = ExternalBooks::read(c.xls, QString());
            QVERIFY(links && links->count() == 1);
            const QStringList names = links->sheetNames(1);
            QVERIFY2(names.contains(ok), qPrintable(names.join(QLatin1Char('|'))));
            for (const QString &n : names) QVERIFY2(n.size() >= 1 && n.size() <= 31, qPrintable(n));
        }
        {   // 255 sheets of one other workbook, not 256
            QString rows;
            for (int i = 1; i <= 256; ++i) rows += row(i, fnum(QStringLiteral("A%1").arg(i), QStringLiteral("'[1]Tab %1'!A1").arg(i), 9));
            Copies c;
            QVERIFY2(c.make(withOneLink(rows, QStringLiteral("C:\\data\\Costs.xlsx"), QStringList()), false), qPrintable(c.why));
            QCOMPARE(c.xlsReport.formulas, qint64(255));
            QCOMPARE(c.xlsReport.formulasAsValues, qint64(1));
            QVERIFY2(joined(c).contains(QLatin1String("255 sheets")), qPrintable(joined(c)));
        }
        {   // a workbook the formula names that is not linked at all
            Copies c;
            QVERIFY2(c.make(withOneLink(row(1, fnum(QStringLiteral("A1"), QStringLiteral("[3]Sheet1!A1"), 9)), QStringLiteral("C:\\data\\Costs.xlsx"), {QStringLiteral("Sheet1")}), false), qPrintable(c.why));
            QCOMPARE(c.xlsReport.formulasAsValues, qint64(1));
            QVERIFY2(joined(c).contains(QLatin1String("no link with an address")), qPrintable(joined(c)));
        }
        // a function that is not in the format is refused where there is no way to call it by name (a context without the add-in's list)
        XlsCompileContext cx;
        cx.sheetNames = {QStringLiteral("Sheet1")};
        cx.xti = [](int, int) { return 0; };
        QByteArray rgce, extra;
        QString why;
        QVERIFY(!xlsCompileFormula(QStringLiteral("NoSuchFunction(1)"), cx, &rgce, &extra, &why));
        QVERIFY2(why.contains(QLatin1String("NOSUCHFUNCTION")), qPrintable(why));
    }

    // The message about links says what the copy has and what it does not: the formulas and the addresses stay in the old form; only the values they last read are not kept. For OpenDocument it is
    // as before. (No counted message here: nothing in these lines depends on a plural.)
    void theMessageAboutLinksSaysWhatTheCopyKeeps()
    {
        Workbook book;
        QString why;
        QVERIFY2(openXlsx(withOneLink(row(1, fnum(QStringLiteral("A1"), QStringLiteral("[1]Sheet1!A1"), 9)), QStringLiteral("C:\\data\\Costs.xlsx"), {QStringLiteral("Sheet1")}), &book, &why), qPrintable(why));
        const QString xls = featuresNotInCopy(book, CopyKind::Xls).join(QLatin1Char('\n')), ods = featuresNotInCopy(book, CopyKind::Ods).join(QLatin1Char('\n'));
        QVERIFY2(xls.contains(QLatin1String("links to other workbooks (the formulas and the addresses stay, but the copy does not keep the values they last read from the linked files)")), qPrintable(xls));
        QVERIFY2(ods.contains(QLatin1String("links to other workbooks (their formulas keep the values they had)")), qPrintable(ods));
    }

    // Functions added for the first release and 1.0 are saved with the prefix a file gives them (_xlfn.) and come back the same from the .xlsx, the .xls copy, and the .ods copy.
    void theNewerFunctionsAreSavedAndReadBackInEveryForm()
    {
        const QStringList formulas = {QStringLiteral("_xlfn.NORM.DIST(1,0,1,TRUE)"),     QStringLiteral("_xlfn.T.DIST.2T(1.5,10)"),       QStringLiteral("_xlfn.BINOM.DIST(3,10,0.5,FALSE)"),
                                      QStringLiteral("CONVERT(1,\"mi\",\"m\")"),          QStringLiteral("BESSELJ(1.9,2)"),                 QStringLiteral("IMSUM(\"3+4i\",\"5-3i\")"),
                                      QStringLiteral("ROMAN(499)"),                       QStringLiteral("_xlfn.CEILING.PRECISE(4.3)"),    QStringLiteral("_xlfn.BITAND(13,25)"),
                                      QStringLiteral("_xlfn.NUMBERVALUE(\"1.5\")"),        QStringLiteral("_xlfn.WORKDAY.INTL(40909,5,11)"), QStringLiteral("COUPNUM(40909,41640,2,1)"),
                                      QStringLiteral("DB(1000,100,6,1,7)"),               QStringLiteral("_xlfn.SEQUENCE(2)"),             QStringLiteral("_xlfn.XLOOKUP(1,A1:A2,A1:A2)"),
                                      QStringLiteral("_xlfn.SORT(A1:A2)"),                QStringLiteral("_xlfn.SHEET(A1)"),               QStringLiteral("SUMX2MY2(A1:A2,A1:A2)")};
        Copies c;
        QString rows;
        for (int i = 0; i < formulas.size(); ++i) rows += row(i + 1, num(QStringLiteral("A%1").arg(i + 1), 1) + fnum(QStringLiteral("B%1").arg(i + 1), formulas[i], 7.5));
        QVERIFY2(c.make(simple(rows), true), qPrintable(c.why));
        const Sheet a = c.sheet(c.original, 0), b = c.sheet(c.xls, 0), o = c.sheet(c.ods, 0);
        qint64 keptInXls = 0;
        for (int i = 0; i < formulas.size(); ++i) {
            const QString ref = QStringLiteral("B%1").arg(i + 1);
            QVERIFY2(formula(a, ref) == formulas[i], qPrintable(ref + QLatin1Char(' ') + formula(a, ref)));
            // (the .ods form writes TRUE as TRUE() and reads a newer function's prefix in capitals, and SORT with its second prefix)
            const QString back = formula(o, ref).toUpper().replace(QLatin1String("TRUE()"), QLatin1String("TRUE")).replace(QLatin1String("FALSE()"), QLatin1String("FALSE")).replace(QLatin1String("_XLFN._XLWS."), QLatin1String("_XLFN."));   // (SORT is read with the form the engine writes it in)
            QVERIFY2(back == formulas[i].toUpper(), qPrintable(QStringLiteral("ods %1: %2").arg(ref, formula(o, ref))));
            // the old form holds the functions it has a number for; the others keep the value they came to (and are counted)
            const std::optional<Cell> cell = b.cells.find(quint32(i), 1);
            if (cell && cell->hasFormula()) {
                ++keptInXls;
                QVERIFY2(formula(b, ref) == formulas[i], qPrintable(QStringLiteral("xls %1: %2").arg(ref, formula(b, ref))));
            } else {
                QCOMPARE(val(c.xls, b, ref), QStringLiteral("n:7.5"));
            }
        }
        QVERIFY2(keptInXls >= 6, qPrintable(QString::number(keptInXls)));
        QCOMPARE(c.xlsReport.formulasAsValues, qint64(formulas.size()) - keptInXls);
    }

    void anXlsCopyHoldsArrayFormulas()
    {
        Copies c;
        const QByteArray x = simple(row(1, num(QStringLiteral("A1"), 1) + num(QStringLiteral("B1"), 2) + QStringLiteral("<c r=\"C1\"><f t=\"array\" ref=\"C1:C2\">A1:A2*B1:B2</f><v>2</v></c>"))
                                    + row(2, num(QStringLiteral("A2"), 3) + num(QStringLiteral("B2"), 4) + QStringLiteral("<c r=\"C2\"><v>12</v></c>")));
        QVERIFY2(c.make(x, false), qPrintable(c.why));
        const Sheet a = c.sheet(c.original, 0), b = c.sheet(c.xls, 0);
        QVERIFY(at(b, QStringLiteral("C1"))->flags & ArrayFormula);
        QCOMPARE(formula(b, QStringLiteral("C1")), formula(a, QStringLiteral("C1")));
        QCOMPARE(val(c.xls, b, QStringLiteral("C1")), QStringLiteral("n:2"));
        QCOMPARE(val(c.xls, b, QStringLiteral("C2")), QStringLiteral("n:12"));
    }

    void anXlsCopyHoldsFormats()
    {
        Copies c;
        const QByteArray styles = stylesWith(
            QStringLiteral("<numFmt numFmtId=\"164\" formatCode=\"0.000\"/><numFmt numFmtId=\"165\" formatCode=\"#,##0 &quot;units&quot;\"/>"),
            QStringLiteral("<font><sz val=\"11\"/><name val=\"Calibri\"/></font><font><b/><i/><sz val=\"14\"/><color rgb=\"FFFF0000\"/><name val=\"Courier New\"/></font>"),
            QStringLiteral("<fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill><fill><patternFill patternType=\"solid\"><fgColor rgb=\"FF3366CC\"/></patternFill></fill>"),
            QStringLiteral("<border><left/><right/><top/><bottom/><diagonal/></border><border><left style=\"thin\"><color rgb=\"FF000000\"/></left><right/><top/><bottom style=\"double\"><color rgb=\"FF00AA00\"/></bottom><diagonal/></border>"),
            QStringLiteral("<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/>"
                           "<xf numFmtId=\"164\" fontId=\"1\" fillId=\"2\" borderId=\"1\" applyNumberFormat=\"1\" applyFont=\"1\" applyFill=\"1\" applyBorder=\"1\"><alignment horizontal=\"center\" vertical=\"top\" wrapText=\"1\" indent=\"1\"/></xf>"
                           "<xf numFmtId=\"165\" fontId=\"0\" fillId=\"0\" borderId=\"0\" applyNumberFormat=\"1\"/><xf numFmtId=\"14\" fontId=\"0\" fillId=\"0\" borderId=\"0\" applyNumberFormat=\"1\"/>"
                           "<xf numFmtId=\"9\" fontId=\"0\" fillId=\"0\" borderId=\"0\" applyNumberFormat=\"1\"><protection locked=\"0\"/></xf>"
                           "<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"><protection locked=\"1\" hidden=\"1\"/></xf>"));
        const QByteArray x = simple(row(1, num(QStringLiteral("A1"), 1.23456, 1) + num(QStringLiteral("B1"), 5, 2) + num(QStringLiteral("C1"), 45000, 3) + num(QStringLiteral("D1"), 0.25, 4)
                                              + num(QStringLiteral("E1"), 9, 0) + num(QStringLiteral("F1"), 3, 5)),
                                    QString(), QString(), styles);
        QVERIFY2(c.make(x), qPrintable(c.why));
        const Sheet a = c.sheet(c.original, 0);
        for (const Workbook *wb : {&c.xls, &c.ods}) {
            const Sheet b = c.sheet(*wb, 0);
            for (const char *r : {"A1", "B1", "C1", "D1", "E1", "F1"}) {
                const QString ref = QString::fromLatin1(r);
                const CellFormat &fa = c.original.styles().format(at(a, ref)->style), &fb = wb->styles().format(at(b, ref)->style);
                QCOMPARE(wb->styles().formatCode(at(b, ref)->style, QLocale::c()), c.original.styles().formatCode(at(a, ref)->style, QLocale::c()));
                const FontSpec &ga = c.original.styles().font(fa.font), &gb = wb->styles().font(fb.font);
                QCOMPARE(gb.bold, ga.bold);
                QCOMPARE(gb.italic, ga.italic);
                QCOMPARE(gb.size, ga.size);
                QCOMPARE(wb->styles().fontNameOf(gb), c.original.styles().fontNameOf(ga));
                QCOMPARE(wb->styles().resolve(gb.color, 0), c.original.styles().resolve(ga.color, 0));
                QCOMPARE(fb.horizontal, fa.horizontal);
                QCOMPARE(fb.vertical, fa.vertical);
                QCOMPARE(fb.wrap, fa.wrap);
                QCOMPARE(fb.locked, fa.locked);
                const FillSpec &ha = c.original.styles().fill(fa.fill), &hb = wb->styles().fill(fb.fill);
                QCOMPARE(hb.pattern, ha.pattern);
                if (ha.pattern != PatternKind::None) QCOMPARE(wb->styles().resolve(hb.fg, 0), c.original.styles().resolve(ha.fg, 0));
                const BorderSpec &ia = c.original.styles().border(fa.border), &ib = wb->styles().border(fb.border);
                QCOMPARE(ib.left.style, ia.left.style);
                QCOMPARE(ib.bottom.style, ia.bottom.style);
                if (ia.bottom.style != BorderStyle::None) QCOMPARE(wb->styles().resolve(ib.bottom.color, 0), c.original.styles().resolve(ia.bottom.color, 0));
            }
        }
    }

    // A format with a literal among its digits (a ZIP+4 code, a telephone number) keeps the literal in an .ods copy: the text is embedded in the number, at a position.
    void aFormatWithTextAmongItsDigitsKeepsTheText()
    {
        Copies c;
        const QStringList codes = {QStringLiteral("00000\\-0000"), QStringLiteral("#####\\-####"), QStringLiteral("(000) 000\\-0000"), QStringLiteral("000\\-00\\-0000")};
        QString fmts, xfs = QStringLiteral("<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/>"), cells;
        for (int i = 0; i < codes.size(); ++i) {
            fmts += QStringLiteral("<numFmt numFmtId=\"%1\" formatCode=\"%2\"/>").arg(164 + i).arg(QString(codes[i]).replace(QLatin1Char('"'), QLatin1String("&quot;")));
            xfs += QStringLiteral("<xf numFmtId=\"%1\" fontId=\"0\" fillId=\"0\" borderId=\"0\" applyNumberFormat=\"1\"/>").arg(164 + i);
            cells += num(QStringLiteral("A%1").arg(i + 1), 123456789, i + 1);
        }
        const QByteArray styles = stylesWith(fmts, QStringLiteral("<font><sz val=\"11\"/><name val=\"Calibri\"/></font>"), QStringLiteral("<fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill>"),
                                             QStringLiteral("<border><left/><right/><top/><bottom/><diagonal/></border>"), xfs);
        QString rows;
        for (int i = 0; i < codes.size(); ++i) rows += row(i + 1, num(QStringLiteral("A%1").arg(i + 1), 123456789, i + 1));
        QVERIFY2(c.make(simple(rows, QString(), QString(), styles)), qPrintable(c.why));
        const Sheet a = c.sheet(c.original, 0), b = c.sheet(c.ods, 0);
        for (int i = 0; i < codes.size(); ++i) {
            const QString ref = QStringLiteral("A%1").arg(i + 1);
            QString want = c.original.styles().formatCode(at(a, ref)->style, QLocale::c()), got = c.ods.styles().formatCode(at(b, ref)->style, QLocale::c());
            // (a run of # before the text stands for one place: the places left of the farthest text are not counted in the file)
            got.remove(QLatin1Char(0x5C)).remove(QLatin1Char(0x22));
            want.remove(QLatin1Char(0x5C)).remove(QLatin1Char(0x22));
            QCOMPARE(got.replace(QRegularExpression(QStringLiteral("#+")), QStringLiteral("#")), want.replace(QRegularExpression(QStringLiteral("#+")), QStringLiteral("#")));
        }
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(c.odsBytes, parts));
        QVERIFY2(QString::fromUtf8(parts.value(QStringLiteral("content.xml"))).contains(QLatin1String("<number:embedded-text number:position=\"4\">-</number:embedded-text>")),
                 qPrintable(QString::fromUtf8(parts.value(QStringLiteral("content.xml"))).left(3000)));
    }

    void anXlsCopyHoldsTheShapeOfTheSheet()
    {
        Copies c;
        const QString head = QStringLiteral("<sheetViews><sheetView workbookViewId=\"0\" zoomScale=\"150\"><pane xSplit=\"1\" ySplit=\"2\" topLeftCell=\"B3\" activePane=\"bottomRight\" state=\"frozen\"/></sheetView></sheetViews>"
                                            "<sheetFormatPr defaultRowHeight=\"15\"/><cols><col min=\"1\" max=\"2\" width=\"20.5\" customWidth=\"1\"/><col min=\"4\" max=\"4\" width=\"9\" hidden=\"1\" customWidth=\"1\"/></cols>");
        const QByteArray x = simple(row(1, num(QStringLiteral("A1"), 1) + num(QStringLiteral("C1"), 2), QStringLiteral("ht=\"30\" customHeight=\"1\""))
                                    + row(2, num(QStringLiteral("A2"), 3), QStringLiteral("hidden=\"1\"")) + row(4, num(QStringLiteral("A4"), 4)),
                                    QStringLiteral("<mergeCells count=\"1\"><mergeCell ref=\"A4:C5\"/></mergeCells>"), head);
        QVERIFY2(c.make(x), qPrintable(c.why));
        const Sheet a = c.sheet(c.original, 0);
        for (const Workbook *wb : {&c.xls, &c.ods}) {
            const Sheet b = c.sheet(*wb, 0);
            QCOMPARE(b.merges.size(), qsizetype(1));
            QCOMPARE(rangeName(b.merges[0]), QStringLiteral("A4:C5"));
            QVERIFY(b.view.frozen);
            QCOMPARE(b.view.frozenCols, quint32(1));
            QCOMPARE(b.view.frozenRows, quint32(2));
            double w = -1;
            // (a width most columns have is the sheet's: the width of a column is its own, or the sheet's)
            for (const ColumnSpan &s : b.columns)
                if (s.first <= 0 && s.last >= 0) w = s.width;
            if (w < 0) w = b.format.defaultColWidth;
            QVERIFY2(std::abs(w - 20.5) < 0.3, qPrintable(QString::number(w)));
            bool hiddenD = false;
            for (const ColumnSpan &s : b.columns)
                if (s.first <= 3 && s.last >= 3 && s.hidden) hiddenD = true;
            QVERIFY(hiddenD);
            double h1 = -1;
            bool hidden2 = false;
            for (const RowSpec &s : b.rowSpecs) {
                if (s.row == 0) h1 = s.height;
                if (s.row == 1 && s.hidden) hidden2 = true;
            }
            QVERIFY2(std::abs(h1 - 30) < 0.2, qPrintable(QString::number(h1)));
            QVERIFY(hidden2);
            QCOMPARE(val(*wb, b, QStringLiteral("A4")), val(c.original, a, QStringLiteral("A4")));
        }
    }

    void anXlsCopyHoldsThePageSetup()
    {
        Copies c;
        const QByteArray x = simple(row(1, num(QStringLiteral("A1"), 1)),
                                    QStringLiteral("<printOptions horizontalCentered=\"1\" gridLines=\"1\"/><pageMargins left=\"0.5\" right=\"0.6\" top=\"0.8\" bottom=\"0.9\" header=\"0.2\" footer=\"0.25\"/>"
                                                   "<pageSetup paperSize=\"9\" scale=\"80\" orientation=\"landscape\" firstPageNumber=\"3\" useFirstPageNumber=\"1\" horizontalDpi=\"300\" verticalDpi=\"1200\"/>"
                                                   "<headerFooter differentFirst=\"1\"><oddHeader>&amp;LLeft&amp;CPage &amp;P&amp;RRight</oddHeader><oddFooter>&amp;F</oddFooter><firstHeader>&amp;CFirst</firstHeader></headerFooter>"
                                                   "<rowBreaks count=\"1\" manualBreakCount=\"1\"><brk id=\"10\" max=\"16383\" man=\"1\"/></rowBreaks>"));
        QVERIFY2(c.make(x, false), qPrintable(c.why));
        const PageSetup a = c.sheet(c.original, 0).page, b = c.sheet(c.xls, 0).page;
        QCOMPARE(b.paperSize, 9);
        QCOMPARE(b.scale, 80);
        QVERIFY(b.orientation == PageOrientation::Landscape);
        QCOMPARE(b.firstPageNumber, 3);
        QVERIFY(b.useFirstPageNumber);
        QCOMPARE(b.horizontalDpi, 300);   // the print quality
        QCOMPARE(b.verticalDpi, 1200);
        QVERIFY(b.centerHorizontally && b.gridLines && !b.centerVertically);
        QCOMPARE(b.margins.left, a.margins.left);
        QCOMPARE(b.margins.right, a.margins.right);
        QCOMPARE(b.margins.top, a.margins.top);
        QCOMPARE(b.margins.bottom, a.margins.bottom);
        QCOMPARE(b.margins.header, a.margins.header);
        QCOMPARE(b.margins.footer, a.margins.footer);
        QCOMPARE(b.headerFooter.oddHeader, QStringLiteral("&LLeft&CPage &P&RRight"));
        QCOMPARE(b.headerFooter.oddFooter, QStringLiteral("&F"));
        QCOMPARE(b.headerFooter.firstHeader, QStringLiteral("&CFirst"));
        QVERIFY(b.headerFooter.differentFirst);
        QCOMPARE(b.rowBreaks.size(), qsizetype(1));
        QCOMPARE(b.rowBreaks[0].before, quint32(10));
        QVERIFY(!c.xlsReport.notKept.join(QLatin1Char('|')).contains(QLatin1String("page setup")));
    }

    // A workbook saved as .xls with a password opens with that password and gives the same sheets, cells, and formulas as the copy with none; a wrong password is refused, and no password is asked of the copy with none.
    void anXlsCopyWithAPasswordOpensWithItAndNoOther()
    {
        const QByteArray x = buildXlsx({worksheet(row(1, num(QStringLiteral("A1"), 3) + str(QStringLiteral("B1"), QStringLiteral("héllo")) + fnum(QStringLiteral("C1"), QStringLiteral("A1*2+Sheet2!A1"), 8))
                                                  + row(2, fnum(QStringLiteral("A2"), QStringLiteral("SUM(A1:C1)"), 14))),
                                        worksheet(row(1, num(QStringLiteral("A1"), 2)))},
                                       QByteArray(), QString(), QString(), QByteArray(), QStringList{QStringLiteral("First"), QStringLiteral("Sheet2")});
        Workbook original;
        QString why;
        QVERIFY2(openXlsx(x, &original, &why), qPrintable(why));
        QByteArray plain, locked;
        QVERIFY2(saveXls(original, &plain, nullptr, &why), qPrintable(why));
        const QString password = QStringLiteral("päss w0rd");
        QVERIFY2(saveXls(original, &locked, nullptr, &why, nullptr, password), qPrintable(why));
        QVERIFY(locked != plain);
        // (no password asked of the plain copy)
        Workbook open;
        QVERIFY2(open.openBinary(plain, &why), qPrintable(why));
        QCOMPARE(open.passwordNeed(), PasswordNeed::None);
        // (the locked copy asks, refuses a wrong password, and opens with the right one)
        Workbook asks;
        QVERIFY(!asks.openBinary(locked, &why));
        QCOMPARE(asks.passwordNeed(), PasswordNeed::Needed);
        Limits wrong;
        wrong.password = QStringLiteral("wrong");
        Workbook refused;
        QVERIFY(!refused.openBinary(locked, &why, wrong));
        QCOMPARE(refused.passwordNeed(), PasswordNeed::Wrong);
        Limits right;
        right.password = password;
        Workbook back;
        QVERIFY2(back.openBinary(locked, &why, right), qPrintable(why));
        QCOMPARE(back.passwordNeed(), PasswordNeed::None);
        QCOMPARE(back.info().sheets.size(), 2);
        QCOMPARE(back.info().sheets[1].name, QStringLiteral("Sheet2"));
        Copies c;
        for (int i = 0; i < 2; ++i) {
            const Sheet a = c.sheet(open, i), b = c.sheet(back, i);
            for (const char *ref : {"A1", "B1", "C1", "A2"}) {
                const QString r = QString::fromLatin1(ref);
                QCOMPARE(val(back, b, r), val(open, a, r));
                QCOMPARE(formula(b, r), formula(a, r));
            }
        }
        QVERIFY(formula(c.sheet(back, 0), QStringLiteral("C1")).contains(QLatin1String("Sheet2!A1")));
    }

    void anXlsCopyHoldsSheetsAndNames()
    {
        Copies c;
        const QByteArray x = buildXlsx({worksheet(row(1, num(QStringLiteral("A1"), 1))), worksheet(row(1, str(QStringLiteral("A1"), QStringLiteral("two")))), worksheet(row(1, num(QStringLiteral("A1"), 3)))},
                                       QByteArray(), QStringLiteral("date1904=\"1\""), QString(), QByteArray(), QStringList{QStringLiteral("First"), QStringLiteral("Second sheet"), QStringLiteral("Hidden")},
                                       QStringLiteral("<definedName name=\"Total\">First!$A$1:$A$3</definedName><definedName name=\"Local\" localSheetId=\"1\">'Second sheet'!$A$1</definedName>"
                                                      "<definedName name=\"_xlnm.Print_Area\" localSheetId=\"0\">First!$A$1:$C$9</definedName><definedName name=\"_xlnm._FilterDatabase\" localSheetId=\"0\" hidden=\"1\">First!$A$1:$C$9</definedName>"),
                                       QByteArray(), QString(), QList<int>{2});
        QVERIFY2(c.make(x), qPrintable(c.why));
        for (const Workbook *wb : {&c.xls, &c.ods}) {
            QCOMPARE(wb->info().sheets.size(), 3);
            QCOMPARE(wb->info().sheets[1].name, QStringLiteral("Second sheet"));
            QVERIFY(wb->info().sheets[2].state == SheetState::Hidden);
            QCOMPARE(val(*wb, c.sheet(*wb, 1), QStringLiteral("A1")), QStringLiteral("s:two"));
            QSet<QString> names;
            for (const DefinedName &d : wb->info().definedNames) names.insert(d.name + QLatin1Char('=') + QString(d.ref).remove(QLatin1Char('\'')) + QLatin1Char('@') + QString::number(d.localSheet));
            QVERIFY2(names.contains(QStringLiteral("Total=First!$A$1:$A$3@-1")), qPrintable(QStringList(names.values()).join(QLatin1Char(' '))));
            QVERIFY2(names.contains(QStringLiteral("Local=Second sheet!$A$1@1")), qPrintable(QStringList(names.values()).join(QLatin1Char(' '))));
        }
        // (the names the form numbers keep their numbers: the print area and the filter's range come back as themselves)
        QSet<QString> old;
        for (const DefinedName &d : c.xls.info().definedNames) old.insert(d.name);
        QVERIFY2(old.contains(QStringLiteral("_xlnm.Print_Area")) && old.contains(QStringLiteral("_xlnm._FilterDatabase")), qPrintable(QStringList(old.values()).join(QLatin1Char(' '))));
        QVERIFY(c.xls.info().dateSystem == jp::calc::DateSystem::Date1904);
        QVERIFY(c.ods.info().dateSystem == jp::calc::DateSystem::Date1904);
    }

    // An old file can hold a name with a space and page breaks out of order or with their ends crossed (EUSES sapdiscfd.xls): an .xlsx with them is refused whole.
    void anXlsxCopyHoldsOnlyNamesAndPageBreaksTheFormAllows()
    {
        const QByteArray x = simple(row(1, num(QStringLiteral("A1"), 1)),
                                    QStringLiteral("<rowBreaks count=\"4\" manualBreakCount=\"4\"><brk id=\"30\" min=\"636\" max=\"138\" man=\"1\"/><brk id=\"7\" max=\"20000\" man=\"1\"/>"
                                                   "<brk id=\"21\" min=\"5\" max=\"9\" man=\"1\"/><brk id=\"12\" max=\"16383\" man=\"1\"/></rowBreaks>"),
                                    QString(), QByteArray(),
                                    QStringLiteral("<definedName name=\"SMW 14\">#REF!</definedName><definedName name=\"SMW_14\">Sheet1!$A$1</definedName><definedName name=\"Good.one\">Sheet1!$A$1</definedName>"));
        Copies c;
        QVERIFY2(c.make(x, false), qPrintable(c.why));
        QString why;
        QByteArray xlsx;
        QVERIFY2(writeBaseXlsx(c.xls, &xlsx, &why), qPrintable(why));
        Package p;
        QVERIFY2(p.readLazy(xlsx, &why), qPrintable(why));
        const QByteArray book = p.part(QStringLiteral("xl/workbook.xml")), sheet = p.part(QStringLiteral("xl/worksheets/sheet1.xml"));
        QVERIFY2(!book.contains("name=\"SMW 14\"") && book.contains("name=\"SMW_14\"") && book.contains("name=\"Good.one\""), book.constData());
        QCOMPARE(book.count("<definedName "), qsizetype(3));
        QVERIFY2(book.contains("name=\"SMW_14_2\""), book.constData());   // (the space's stand-in would repeat a name already there)
        const QRegularExpression brk(QStringLiteral("<brk id=\"(\\d+)\"(?: min=\"(\\d+)\")? max=\"(\\d+)\""));
        QList<int> ids;
        for (auto m = brk.globalMatch(QString::fromUtf8(sheet)); m.hasNext();) {
            const auto one = m.next();
            ids << one.captured(1).toInt();
            const int lo = one.captured(2).toInt(), hi = one.captured(3).toInt();
            QVERIFY2(lo <= hi && hi <= 16383, sheet.constData());
        }
        QCOMPARE(ids, (QList<int>{7, 12, 21, 30}));
        Workbook back;
        QVERIFY2(openXlsx(xlsx, &back, &why), qPrintable(why));
    }

    void aLongTextIsWrittenWholeAcrossContinuedRecords()
    {
        Copies c;
        QString rows;
        QStringList texts;
        for (int i = 0; i < 40; ++i) {
            QString t = QString(3000 + i * 111, QLatin1Char('a' + i % 26));
            if (i % 3 == 0) t += QString(5, QChar(0x4E2D));
            texts << t;
            rows += row(i + 1, str(QStringLiteral("A%1").arg(i + 1), t));
        }
        QVERIFY2(c.make(simple(rows), false), qPrintable(c.why));
        const Sheet b = c.sheet(c.xls, 0);
        for (int i = 0; i < texts.size(); ++i) QCOMPARE(val(c.xls, b, QStringLiteral("A%1").arg(i + 1)), QStringLiteral("s:") + texts[i]);
    }

    // The notes of a sheet are written to an .xls copy in the records the format has for them (a shape, an object, the words, and a note record each, with a drawing group in the globals
    // that counts the shapes), whichever form the workbook was read from, and read back the same. Checked from the layout of the format, and not by this program's reader alone.
    void notesAreWrittenToAnXlsCopyAndReadBack()
    {
        const QString wide = QString::fromUtf8("w\xC3\xA9\xE2\x98\x83\xE4\xB8\xAD ") + QString(6000, QChar(0x4E2D));
        const QString rows = row(annotated(QStringLiteral("<dc:creator>Ann</dc:creator><text:p>first</text:p>"), QStringLiteral("office:display=\"true\" svg:x=\"2.5cm\" svg:y=\"1.25cm\" svg:width=\"3cm\" svg:height=\"1.5cm\""))
                                 + stringCell(QStringLiteral("x")))
                             + row(emptyCell() + emptyCell() + annotated(QStringLiteral("<dc:creator>Zo\xC3\xAB</dc:creator><text:p>%1</text:p>").arg(wide.toHtmlEscaped())))
                             + row(emptyCell(QStringLiteral("table:number-columns-repeated=\"4\"")) + annotated(QStringLiteral("<text:p>%1</text:p>").arg(QString(9000, QLatin1Char('k')))));
        for (const bool viaXlsx : {false, true}) {
            Workbook ods;
            QString why;
            QVERIFY(openBytes(notedOds(rows), QStringLiteral("n.ods"), &ods, &why));
            Workbook source;
            if (viaXlsx) {
                // (the package form: the notes are read from its parts, not from the model of the sheet)
                QByteArray xlsx;
                QVERIFY2(saveXlsx(ods, SaveChanges(), &xlsx, &why, nullptr), qPrintable(why));
                QVERIFY2(openXlsx(xlsx, &source, &why), qPrintable(why));
            } else {
                QVERIFY(openBytes(notedOds(rows), QStringLiteral("n.ods"), &source, &why));
            }
            QByteArray xls;
            CopyReport report;
            QVERIFY2(saveXls(source, &xls, &report, &why), qPrintable(why));
            QVERIFY2(!report.notKept.contains(QStringLiteral("notes")), qPrintable(report.notKept.join(QLatin1Char('|'))));
            const QString broken = xlstest::validateXls(xls);
            QVERIFY2(broken.isEmpty(), qPrintable(broken));
            Workbook back;
            QVERIFY2(back.openBinary(xls, &why), qPrintable(why));
            const auto was = readSheetNoteInfos(source, 0), now = readSheetNoteInfos(back, 0);
            QCOMPARE(now.size(), size_t(3));
            QCOMPARE(was.size(), size_t(3));
            for (const auto &n : was) {
                const auto at = now.find(n.first);
                QVERIFY(at != now.end());
                QCOMPARE(at->second.text, n.second.text);
                QCOMPARE(at->second.author, n.second.author);
                QCOMPARE(at->second.shown, n.second.shown);
                QVERIFY(at->second.box.set);
            }
            QCOMPARE(now.at(noteKey(2, 4)).text.size(), 9000);
            QCOMPARE(now.at(noteKey(1, 2)).text, wide);
            QVERIFY(now.at(noteKey(0, 0)).shown && !now.at(noteKey(1, 2)).shown);
            // the box the first note had (in the first row, two columns on, a distance down and across): the same cells and offsets
            QVERIFY(was.at(noteKey(0, 0)).box.set);
            QCOMPARE(now.at(noteKey(0, 0)).box.col1, was.at(noteKey(0, 0)).box.col1);
            QCOMPARE(now.at(noteKey(0, 0)).box.row1, was.at(noteKey(0, 0)).box.row1);
            QCOMPARE(now.at(noteKey(0, 0)).box.col2, was.at(noteKey(0, 0)).box.col2);
            QCOMPARE(now.at(noteKey(0, 0)).box.row2, was.at(noteKey(0, 0)).box.row2);
            // the records: in each sheet's stream a shape, an object (of the kind a note is), a text box, the words, the runs, and after all of them a note record for each
            bool wellFormed = false;
            const QList<RawRecord> records = rawRecords(xls, &wellFormed);
            QVERIFY(wellFormed);
            QList<quint16> kinds;
            int groups = -1, firstText = -1, sst = -1;
            for (int i = 0; i < records.size(); ++i) {
                const quint16 id = records[i].id;
                if (id == 0x00EB) groups = i;
                if (id == 0x00FC) sst = i;
                if (id == 0x01B6 && firstText < 0) firstText = i;
                if (id == 0x00EC || id == 0x005D || id == 0x01B6 || id == 0x001C) kinds << id;
            }
            QVERIFY2(groups >= 0 && sst > groups, "the drawing group is in the globals, before the strings");
            QList<quint16> shape{0x00EC, 0x005D, 0x00EC, 0x01B6};
            QList<quint16> expected;
            for (int i = 0; i < 3; ++i) expected << shape;
            expected << 0x001C << 0x001C << 0x001C;
            QCOMPARE(kinds, expected);
            // the objects are notes, numbered 1 to 3; the note records name them, and carry the cell, whether it is shown, and the author
            QList<int> ids, shownFlags;
            QList<QPair<int, int>> cells;
            for (const RawRecord &r : records) {
                if (r.id == 0x005D) {
                    QCOMPARE(int(quint8(r.data[0]) | (quint8(r.data[1]) << 8)), 0x15);       // (the common data)
                    QCOMPARE(int(quint8(r.data[4]) | (quint8(r.data[5]) << 8)), 0x19);       // (of the kind a note is)
                    ids << (quint8(r.data[6]) | (quint8(r.data[7]) << 8));
                    QCOMPARE(int(quint8(r.data[22]) | (quint8(r.data[23]) << 8)), 0x0D);     // (the note's own data)
                }
                if (r.id == 0x001C) {
                    QCOMPARE(int(quint8(r.data[r.data.size() - 1])), 0);   // (the byte the record ends with)
                    cells.append({quint8(r.data[0]) | (quint8(r.data[1]) << 8), quint8(r.data[2]) | (quint8(r.data[3]) << 8)});
                    shownFlags << ((quint8(r.data[4]) | (quint8(r.data[5]) << 8)) & 2);
                    QVERIFY(ids.contains(quint8(r.data[6]) | (quint8(r.data[7]) << 8)));
                }
            }
            QCOMPARE(ids, (QList<int>{1, 2, 3}));
            QCOMPARE(cells, (QList<QPair<int, int>>{{0, 0}, {1, 2}, {2, 4}}));
            QCOMPARE(shownFlags, (QList<int>{2, 0, 0}));
            // the drawing of the sheet: one container that the records (the text boxes' too) are inside of, as long as all of them, one shape of the group and three text boxes with numbers that differ
            QByteArray drawing;
            for (const RawRecord &r : records)
                if (r.id == 0x00EC) drawing += r.data;
            const QList<Atom> atoms = atomsOf(drawing);
            QVERIFY(!atoms.isEmpty() && atoms.first().kind == 0xF002);
            QCOMPARE(qint64(atoms.first().length) + 8, qint64(drawing.size()));
            QSet<quint32> spids;
            int boxes = 0;
            for (const Atom &a : atoms) {
                if (a.kind != 0xF00A) continue;
                spids.insert(quint32(quint8(a.data[0]) | (quint8(a.data[1]) << 8) | (quint8(a.data[2]) << 16) | (quint32(quint8(a.data[3])) << 24)));
                if (a.instance == 0xCA) ++boxes;
            }
            QCOMPARE(spids.size(), 4);
            QCOMPARE(boxes, 3);
            // the group of drawings in the globals: four shapes saved in one drawing, whose numbers are all below the highest it says
            const QList<Atom> group = atomsOf(records[groups].data);
            QVERIFY(group.size() >= 2 && group[1].kind == 0xF006);
            auto word = [&](int at) { return quint32(quint8(group[1].data[at]) | (quint8(group[1].data[at + 1]) << 8) | (quint8(group[1].data[at + 2]) << 16) | (quint32(quint8(group[1].data[at + 3])) << 24)); };
            QCOMPARE(word(8), 4u);   // (shapes saved)
            QCOMPARE(word(12), 1u);  // (drawings saved)
            for (const quint32 id : spids) QVERIFY(id < word(0));
        }
    }

    // More notes than a block of shape numbers holds (1,024) are written in more than one block, each shape with a number of its own, and all of them are read back.
    void manyNotesAreWrittenWithShapeNumbersThatDoNotRepeat()
    {
        QString rows;
        for (int r = 0; r < 30; ++r) {
            QString cells;
            for (int c = 0; c < 50; ++c) cells += annotated(QStringLiteral("<text:p>note %1</text:p>").arg(r * 50 + c));
            rows += row(cells);
        }
        Workbook source;
        QString why;
        QVERIFY(openBytes(notedOds(rows, 50), QStringLiteral("n.ods"), &source, &why));
        QByteArray xls;
        CopyReport report;
        QVERIFY2(saveXls(source, &xls, &report, &why), qPrintable(why));
        Workbook back;
        QVERIFY2(back.openBinary(xls, &why), qPrintable(why));
        const auto now = readSheetNoteInfos(back, 0);
        QCOMPARE(now.size(), size_t(1500));
        QCOMPARE(now.at(noteKey(29, 49)).text, QStringLiteral("note 1499"));
        QCOMPARE(now.at(noteKey(0, 0)).text, QStringLiteral("note 0"));
        QByteArray drawing;
        QByteArray groupBytes;
        for (const RawRecord &r : rawRecords(xls)) {
            if (r.id == 0x00EC) drawing += r.data;
            if (r.id == 0x00EB) groupBytes = r.data;
        }
        QSet<quint32> spids;
        for (const Atom &a : atomsOf(drawing))
            if (a.kind == 0xF00A) spids.insert(quint32(quint8(a.data[0]) | (quint8(a.data[1]) << 8) | (quint8(a.data[2]) << 16) | (quint32(quint8(a.data[3])) << 24)));
        QCOMPARE(spids.size(), 1501);   // (1,500 notes and the group's own: no number twice)
        const QList<Atom> group = atomsOf(groupBytes);
        QVERIFY(group.size() >= 2 && group[1].kind == 0xF006);
        const QByteArray &d = group[1].data;
        auto word = [&](int at) { return quint32(quint8(d[at]) | (quint8(d[at + 1]) << 8) | (quint8(d[at + 2]) << 16) | (quint32(quint8(d[at + 3])) << 24)); };
        QCOMPARE(word(4), 3u);        // (two blocks, and the one the format keeps for itself)
        QCOMPARE(word(8), 1501u);
        QCOMPARE(word(16), 1u);       // (the first block: drawing 1, 1,024 numbers in use)
        QCOMPARE(word(20), 1024u);
        QCOMPARE(word(28), 477u);
        for (const quint32 id : spids) QVERIFY(id < word(0));
    }

    // A workbook read from the old form is saved straight to the open-document form with its notes (the model of its sheet is where they are), and to the package form too.
    void theNotesOfAnXlsWorkbookAreSavedToTheOtherForms()
    {
        const QString rows = row(annotated(QStringLiteral("<dc:creator>Ann</dc:creator><text:p>first</text:p>"), QStringLiteral("office:display=\"true\"")) + annotated(QStringLiteral("<text:p>second</text:p>")));
        Workbook ods;
        QString why;
        QVERIFY(openBytes(notedOds(rows), QStringLiteral("n.ods"), &ods, &why));
        QByteArray xls;
        CopyReport report;
        QVERIFY2(saveXls(ods, &xls, &report, &why), qPrintable(why));
        Workbook old;
        QVERIFY2(old.openBinary(xls, &why), qPrintable(why));
        QVERIFY(old.isBinary());
        QCOMPARE(readSheetNoteInfos(old, 0).size(), size_t(2));
        QByteArray out;
        QVERIFY2(saveOds(old, &out, &report, &why), qPrintable(why));
        Workbook again;
        QVERIFY(openBytes(out, QStringLiteral("again.ods"), &again, &why));
        auto notes = readSheetNoteInfos(again, 0);
        QCOMPARE(notes.size(), size_t(2));
        QCOMPARE(notes.at(noteKey(0, 0)).text, QStringLiteral("first"));
        QCOMPARE(notes.at(noteKey(0, 0)).author, QStringLiteral("Ann"));
        QVERIFY(notes.at(noteKey(0, 0)).shown && !notes.at(noteKey(0, 1)).shown);
        QByteArray xlsx;
        QVERIFY2(saveXlsx(old, SaveChanges(), &xlsx, &why, nullptr), qPrintable(why));
        Workbook pack;
        QVERIFY2(openXlsx(xlsx, &pack, &why), qPrintable(why));
        notes = readSheetNoteInfos(pack, 0);
        QCOMPARE(notes.size(), size_t(2));
        QCOMPARE(notes.at(noteKey(0, 1)).text, QStringLiteral("second"));
    }

    // A note on a cell past the old form's grid is left out of the copy, and the copy says how many.
    void aNoteOnACellPastTheOldFormsGridIsCutAndNamed()
    {
        const QString rows = row(annotated(QStringLiteral("<text:p>kept</text:p>")) + emptyCell(QStringLiteral("table:number-columns-repeated=\"299\"")) + annotated(QStringLiteral("<text:p>far right</text:p>")))
                             + row(emptyCell(), QStringLiteral("table:number-rows-repeated=\"70000\"")) + row(annotated(QStringLiteral("<text:p>far down</text:p>")));
        Workbook source;
        QString why;
        QVERIFY(openBytes(notedOds(rows, 301), QStringLiteral("n.ods"), &source, &why));
        QCOMPARE(readSheetNoteInfos(source, 0).size(), size_t(3));
        QByteArray xls;
        CopyReport report;
        QVERIFY2(saveXls(source, &xls, &report, &why), qPrintable(why));
        Workbook back;
        QVERIFY2(back.openBinary(xls, &why), qPrintable(why));
        const auto now = readSheetNoteInfos(back, 0);
        QCOMPARE(now.size(), size_t(1));
        QCOMPARE(now.begin()->second.text, QStringLiteral("kept"));
        QVERIFY2(report.trimmed.join(QLatin1Char('|')).contains(QLatin1String("2 note")) && report.trimmed.join(QLatin1Char('|')).contains(QLatin1String("sheet size")), qPrintable(report.trimmed.join(QLatin1Char('|'))));
    }

    // What the copy leaves out of the notes is counted for each reason on its own, and said: the notes outside the old form's grid, the ones with no words, and the ones past the most a sheet of the
    // copy has (the counts are true: a note is counted once, for the first reason that fits).
    void eachReasonANoteIsLeftOutOfAnXlsCopyIsCountedOnItsOwn()
    {
        {
            const QString rows = row(annotated(QStringLiteral("<text:p>kept</text:p>")) + emptyCell() + annotated(QString()) + emptyCell(QStringLiteral("table:number-columns-repeated=\"296\"")) + annotated(QStringLiteral("<text:p>far right</text:p>")))
                                 + row(emptyCell(), QStringLiteral("table:number-rows-repeated=\"70000\"")) + row(annotated(QStringLiteral("<text:p>far down</text:p>")));
            Workbook source;
            QString why;
            QVERIFY(openBytes(notedOds(rows, 301), QStringLiteral("n.ods"), &source, &why));
            QCOMPARE(readSheetNoteInfos(source, 0).size(), size_t(4));
            QByteArray xls;
            CopyReport report;
            QVERIFY2(saveXls(source, &xls, &report, &why), qPrintable(why));
            const QStringList said = report.trimmed;
            auto find = [&](const char *word) {
                QStringList found;
                for (const QString &m : said)
                    if (m.contains(QLatin1String(word))) found << m;
                return found;
            };
            QCOMPARE(find("sheet size").size(), qsizetype(1));
            QVERIFY2(find("sheet size")[0].contains(QStringLiteral("2 note")), qPrintable(said.join(QLatin1Char('|'))));
            QCOMPARE(find("no words").size(), qsizetype(1));
            QVERIFY2(find("no words")[0].contains(QStringLiteral("1 note")), qPrintable(said.join(QLatin1Char('|'))));
            QVERIFY2(find("past the first").isEmpty(), qPrintable(said.join(QLatin1Char('|'))));
            Workbook back;
            QVERIFY2(back.openBinary(xls, &why), qPrintable(why));
            QCOMPARE(readSheetNoteInfos(back, 0).size(), size_t(1));
        }
        {
            // more than a sheet of the copy keeps (30,000): those are counted on their own, and the one outside the grid is not among them
            QString rows;
            for (int r = 0; r < 300; ++r) {
                QString cells;
                for (int c = 0; c < 100; ++c) cells += annotated(QStringLiteral("<text:p>n</text:p>"));
                rows += row(cells);
            }
            rows += row(annotated(QStringLiteral("<text:p>n</text:p>")) + annotated(QStringLiteral("<text:p>n</text:p>")) + annotated(QStringLiteral("<text:p>n</text:p>")) + emptyCell(QStringLiteral("table:number-columns-repeated=\"296\""))
                        + annotated(QStringLiteral("<text:p>far</text:p>")));
            Workbook source;
            QString why;
            QVERIFY(openBytes(notedOds(rows, 300), QStringLiteral("n.ods"), &source, &why));
            QCOMPARE(readSheetNoteInfos(source, 0).size(), size_t(30004));
            QByteArray xls;
            CopyReport report;
            QVERIFY2(saveXls(source, &xls, &report, &why), qPrintable(why));
            const QString said = report.trimmed.join(QLatin1Char('|'));
            QStringList sizeMsg, capMsg;
            for (const QString &m : std::as_const(report.trimmed)) {
                if (m.contains(QLatin1String("sheet size"))) sizeMsg << m;
                if (m.contains(QLatin1String("past the first"))) capMsg << m;
            }
            QCOMPARE(sizeMsg.size(), qsizetype(1));
            QVERIFY2(sizeMsg[0].contains(QStringLiteral("1 note")), qPrintable(said));
            QCOMPARE(capMsg.size(), qsizetype(1));
            QVERIFY2(capMsg[0].contains(QStringLiteral("3 note")), qPrintable(said));
            int objects = 0;
            for (const RawRecord &r : rawRecords(xls))
                if (r.id == 0x005D) ++objects;
            QCOMPARE(objects, 30000);
        }
    }

    // The format sets how many functions may sit inside one another (8) and how many values a formula holds at once (40): a formula past either is written as its value, with the reason said.
    void aFormulaPastTheFormatsNestingOrOperandLimitIsWrittenAsItsValue()
    {
        auto nested = [](int levels) { return QString(QStringLiteral("ABS(")).repeated(levels) + QStringLiteral("1") + QString(levels, QLatin1Char(')')); };
        auto args = [](int n) {
            QStringList l;
            for (int i = 1; i <= n; ++i) l << QString::number(i);
            return l.join(QLatin1Char(','));
        };
        auto joined = [](const Copies &c) { return c.xlsReport.formulaReasons.join(QLatin1Char('\n')); };
        Copies c;
        QVERIFY2(c.make(simple(row(1, fnum(QStringLiteral("A1"), nested(8), 1) + fnum(QStringLiteral("B1"), nested(9), 1)
                                          + fnum(QStringLiteral("C1"), QStringLiteral("SUM(%1,SUM(%2))").arg(args(29), args(11)), 1)      // (29 + 11 = 40)
                                          + fnum(QStringLiteral("D1"), QStringLiteral("SUM(%1,SUM(%2))").arg(args(29), args(12)), 1))), false), qPrintable(c.why));   // (29 + 12 = 41)
        QCOMPARE(c.xlsReport.formulas, qint64(2));
        QCOMPARE(c.xlsReport.formulasAsValues, qint64(2));
        QVERIFY2(joined(c).contains(QLatin1String("8 functions")), qPrintable(joined(c)));
        QVERIFY2(joined(c).contains(QLatin1String("40 values")), qPrintable(joined(c)));
        const Sheet back = c.sheet(c.xls, 0);
        QCOMPARE(formula(back, QStringLiteral("A1")), nested(8));
        QVERIFY(formula(back, QStringLiteral("B1")).isEmpty());
        QCOMPARE(formula(back, QStringLiteral("C1")), QStringLiteral("SUM(%1,SUM(%2))").arg(args(29), args(11)));
        QVERIFY(formula(back, QStringLiteral("D1")).isEmpty());
    }

    // A range that is gone ("Sheet1!#REF!:#REF!") has the token of its own, a single cell that is gone another: the area form has 8 bytes after the sheets' place, the cell form 4.
    void aDeletedRangeOnASheetHasTheAreaErrorToken()
    {
        XlsCompileContext cx;
        cx.sheetNames = {QStringLiteral("Sheet1")};
        cx.xti = [](int, int) { return 0; };
        QByteArray rgce, extra;
        QString why;
        QVERIFY2(xlsCompileFormula(QStringLiteral("Sheet1!#REF!:#REF!"), cx, &rgce, &extra, &why), qPrintable(why));
        QCOMPARE(rgce.size(), qsizetype(1 + 2 + 8));
        QCOMPARE(int(quint8(rgce[0])) & 0x1F, 0x1D);
        QVERIFY2(xlsCompileFormula(QStringLiteral("Sheet1!#REF!"), cx, &rgce, &extra, &why), qPrintable(why));
        QCOMPARE(rgce.size(), qsizetype(1 + 2 + 4));
        QCOMPARE(int(quint8(rgce[0])) & 0x1F, 0x1C);
    }

    // The format holds an author of 1 to 54 characters: 54 are written as they are, 55 are cut (and counted), and a note with no author gets the one character the format needs, which reads back as none.
    void aNotesAuthorIsOneToFiftyFourCharacters()
    {
        const QString a54(54, QLatin1Char('a')), a55(55, QLatin1Char('b'));
        const QString rows = row(annotated(QStringLiteral("<dc:creator>%1</dc:creator><text:p>x</text:p>").arg(a54)) + annotated(QStringLiteral("<dc:creator>%1</dc:creator><text:p>y</text:p>").arg(a55))
                                 + annotated(QStringLiteral("<text:p>z</text:p>")));
        Workbook source;
        QString why;
        QVERIFY(openBytes(notedOds(rows), QStringLiteral("n.ods"), &source, &why));
        QByteArray xls;
        CopyReport report;
        QVERIFY2(saveXls(source, &xls, &report, &why), qPrintable(why));
        QList<int> lengths;
        for (const RawRecord &r : rawRecords(xls))
            if (r.id == 0x001C) lengths << (quint8(r.data[8]) | (quint8(r.data[9]) << 8));
        QCOMPARE(lengths, (QList<int>{54, 54, 1}));
        QStringList authorMsg;
        for (const QString &m : std::as_const(report.trimmed))
            if (m.contains(QLatin1String("author"))) authorMsg << m;
        QCOMPARE(authorMsg.size(), qsizetype(1));
        QVERIFY2(authorMsg[0].contains(QStringLiteral("1 author")) && authorMsg[0].contains(QStringLiteral("54")), qPrintable(authorMsg[0]));
        Workbook back;
        QVERIFY2(back.openBinary(xls, &why), qPrintable(why));
        const auto now = readSheetNoteInfos(back, 0);
        QCOMPARE(now.at(noteKey(0, 0)).author, a54);
        QCOMPARE(now.at(noteKey(0, 1)).author, a55.left(54));
        QVERIFY(now.at(noteKey(0, 2)).author.isEmpty());
    }

    // The look of a note's shape is written with the format's default grey for the shadow, no arrowhead at the start of the line, and no use-bit for "is a button" among the group's booleans; the
    // property table of each shape is decoded here.
    void aNoteShapesPropertiesHaveTheGreyShadowAndNoOddValues()
    {
        const QString rows = row(annotated(QStringLiteral("<text:p>x</text:p>"), QStringLiteral("office:display=\"true\"")) + annotated(QStringLiteral("<text:p>y</text:p>")));
        Workbook source;
        QString why;
        QVERIFY(openBytes(notedOds(rows), QStringLiteral("n.ods"), &source, &why));
        QByteArray xls;
        CopyReport report;
        QVERIFY2(saveXls(source, &xls, &report, &why), qPrintable(why));
        int tables = 0;
        for (const RawRecord &r : rawRecords(xls)) {
            if (r.id != 0x00EC) continue;
            const QByteArray &d = r.data;
            for (qsizetype at = 0; at + 8 <= d.size();) {
                const quint16 verInst = quint8(d[at]) | (quint8(d[at + 1]) << 8), type = quint8(d[at + 2]) | (quint8(d[at + 3]) << 8);
                const quint32 len = quint8(d[at + 4]) | (quint8(d[at + 5]) << 8) | (quint8(d[at + 6]) << 16) | (quint32(quint8(d[at + 7])) << 24);
                if ((verInst & 0xF) == 0xF) {
                    at += 8;
                    continue;
                }
                if (type == 0xF00B && (verInst >> 4) == 19) {   // (the options of a note's shape: 19 properties)
                    ++tables;
                    QMap<int, quint32> props;
                    for (int k = 0; k < 19; ++k) {
                        const qsizetype o = at + 8 + k * 6;
                        props[quint8(d[o]) | (quint8(d[o + 1]) << 8)] = quint8(d[o + 2]) | (quint8(d[o + 3]) << 8) | (quint8(d[o + 4]) << 16) | (quint32(quint8(d[o + 5])) << 24);
                    }
                    QVERIFY(!props.contains(0x01D0));
                    QCOMPARE(props.value(0x0201), 0x00808080u);
                    const quint32 flags = props.value(0x03BF);
                    QVERIFY2(flags == 0x00020000u || flags == 0x00020002u, qPrintable(QString::number(flags, 16)));
                }
                at += 8 + qsizetype(len);
            }
        }
        QCOMPARE(tables, 2);
    }

    // The table of strings is followed by the record that says where each set of strings in it begins (the stream's place of the first string of each set, and its offset in its record), so a reader can find a string
    // without reading from the start. Checked against the bytes: each place holds the string it should, with strings long enough that the table goes on in several records.
    void theStringTableIsFollowedByTheTableOfWhereItsSetsBegin()
    {
        QStringList texts;
        for (int i = 0; i < 300; ++i) {
            texts << QStringLiteral("S%1_").arg(i, 4, 10, QLatin1Char('0')) + QString(90, QLatin1Char('a' + i % 20));
        }
        QString rows;
        for (int i = 0; i < 300; ++i) rows += row(i + 1, str(QStringLiteral("A%1").arg(i + 1), texts[i]));
        Copies c;
        QVERIFY2(c.make(simple(rows), false), qPrintable(c.why));
        jp::cfb::File file;
        QVERIFY(jp::cfb::read(c.xlsBytes, &file, &c.why));
        const QByteArray stream = file.stream(QStringLiteral("Workbook"));
        qsizetype at = 0;
        int sstAt = -1, extAt = -1, pieces = 0;
        QList<qsizetype> starts;
        QList<quint16> ids;
        for (; at + 4 <= stream.size();) {
            const quint16 id = quint8(stream[at]) | (quint8(stream[at + 1]) << 8), len = quint8(stream[at + 2]) | (quint8(stream[at + 3]) << 8);
            starts << at;
            ids << id;
            if (id == 0x00FC) sstAt = int(ids.size()) - 1;
            if (id == 0x00FF && extAt < 0) extAt = int(ids.size()) - 1;
            if (id == 0x000A) break;
            at += 4 + len;
        }
        QVERIFY(sstAt >= 0 && extAt > sstAt);
        for (int i = sstAt + 1; i < extAt; ++i) {
            QCOMPARE(int(ids[i]), 0x003C);   // (the table's own continuation, nothing between it and the table of sets)
            ++pieces;
        }
        QVERIFY2(pieces >= 3, qPrintable(QString::number(pieces)));
        const qsizetype e = starts[extAt] + 4;
        const int dsst = quint8(stream[e]) | (quint8(stream[e + 1]) << 8), len = quint8(stream[e - 2]) | (quint8(stream[e - 1]) << 8);
        QCOMPARE(dsst, 8);   // (the larger of 8 and the count of strings over 128, plus 1)
        QCOMPARE(len, 2 + 8 * ((300 + 7) / 8));
        for (int k = 0; k < (300 + 7) / 8; ++k) {
            const qsizetype ib = qint64(quint32(quint8(stream[e + 2 + 8 * k]) | (quint8(stream[e + 3 + 8 * k]) << 8) | (quint8(stream[e + 4 + 8 * k]) << 16) | (quint32(quint8(stream[e + 5 + 8 * k])) << 24)));
            const int cb = quint8(stream[e + 6 + 8 * k]) | (quint8(stream[e + 7 + 8 * k]) << 8);
            QVERIFY2(starts.contains(ib - cb), qPrintable(QStringLiteral("set %1: no record begins at %2").arg(k).arg(ib - cb)));   // (the record the string is in begins there)
            const int id = quint8(stream[ib - cb]) | (quint8(stream[ib - cb + 1]) << 8);
            QVERIFY(id == 0x00FC || id == 0x003C);
            const int count = quint8(stream[ib]) | (quint8(stream[ib + 1]) << 8);   // (the string: its count, its flags, then its first characters)
            const QString want = texts[k * 8];
            QCOMPARE(count, int(want.size()));
            QCOMPARE(int(quint8(stream[ib + 2])) & 1, 0);
            QCOMPARE(QString::fromLatin1(stream.mid(ib + 3, 8)), want.left(8));
        }
    }

    // A note of more than 32,767 characters and an author of more than 54 are cut to what the format holds, and the copy says how many of each.
    void textAndAuthorsPastTheOldFormsLimitsAreCutAndCounted()
    {
        const QString rows = row(annotated(QStringLiteral("<dc:creator>%1</dc:creator><text:p>%2</text:p>").arg(QString(300, QLatin1Char('a')), QString(40000, QLatin1Char('t'))))
                                 + annotated(QStringLiteral("<dc:creator>%1</dc:creator><text:p>short</text:p>").arg(QString(256, QLatin1Char('b')))) + annotated(QStringLiteral("<dc:creator>ok</dc:creator><text:p>fine</text:p>")));
        Workbook source;
        QString why;
        QVERIFY(openBytes(notedOds(rows), QStringLiteral("n.ods"), &source, &why));
        QByteArray xls;
        CopyReport report;
        QVERIFY2(saveXls(source, &xls, &report, &why), qPrintable(why));
        QStringList textMsg, authorMsg;
        for (const QString &m : std::as_const(report.trimmed)) {
            if (m.contains(QLatin1String("32,767"))) textMsg << m;
            if (m.contains(QLatin1String("author"))) authorMsg << m;
        }
        const QString said = report.trimmed.join(QLatin1Char('|'));
        QCOMPARE(textMsg.size(), qsizetype(1));
        QVERIFY2(textMsg[0].contains(QStringLiteral("1 note")), qPrintable(said));
        QCOMPARE(authorMsg.size(), qsizetype(1));
        QVERIFY2(authorMsg[0].contains(QStringLiteral("2 author")), qPrintable(said));
        Workbook back;
        QVERIFY2(back.openBinary(xls, &why), qPrintable(why));
        const auto now = readSheetNoteInfos(back, 0);
        QCOMPARE(now.size(), size_t(3));
        QCOMPARE(now.at(noteKey(0, 0)).text.size(), 32767);
        QCOMPARE(now.at(noteKey(0, 0)).author.size(), 54);
        QCOMPARE(now.at(noteKey(0, 1)).author.size(), 54);
        QCOMPARE(now.at(noteKey(0, 2)).text, QStringLiteral("fine"));
    }

    // A wide text is split over records that each begin with their own byte for the width of the characters, none cut in the middle of a character; the records are decoded here from the layout of the
    // format.
    void aWideNoteTextIsSplitOverRecordsAtWholeCharacters()
    {
        const QString wide = QString(9000, QChar(0x4E2D)) + QString::fromUtf8("\xF0\x9F\x98\x80") + QString(2000, QChar(0x4E2D));   // (a pair of surrogates among them)
        const QString rows = row(annotated(QStringLiteral("<text:p>%1</text:p>").arg(wide)));
        Workbook source;
        QString why;
        QVERIFY(openBytes(notedOds(rows), QStringLiteral("n.ods"), &source, &why));
        QByteArray xls;
        CopyReport report;
        QVERIFY2(saveXls(source, &xls, &report, &why), qPrintable(why));
        const QList<RawRecord> records = rawRecords(xls);
        int at = -1;
        for (int i = 0; i < records.size(); ++i)
            if (records[i].id == 0x01B6) at = i;
        QVERIFY(at >= 0);
        QString text;
        int pieces = 0;
        for (int i = at + 1; i < records.size() && records[i].id == 0x003C; ++i) {
            const QByteArray &d = records[i].data;
            if (i + 1 < records.size() && records[i + 1].id != 0x003C) break;   // (the last record after the words is the runs)
            QVERIFY(d.size() >= 1);
            QCOMPARE(int(quint8(d[0])), 1);   // (the width byte of every piece)
            QVERIFY2((d.size() - 1) % 2 == 0 && d.size() <= 8224, "whole characters in a record");
            for (qsizetype k = 1; k + 1 < d.size() + 0; k += 2) text += QChar(quint16(quint8(d[k]) | (quint8(d[k + 1]) << 8)));
            ++pieces;
        }
        QVERIFY2(pieces >= 3, qPrintable(QString::number(pieces)));
        QVERIFY(text.startsWith(wide.left(100)));
        QCOMPARE(text.size(), wide.size() + 0);
        Workbook back;
        QVERIFY2(back.openBinary(xls, &why), qPrintable(why));
        QCOMPARE(readSheetNoteInfos(back, 0).at(noteKey(0, 0)).text, wide);
    }

    // The notes of two sheets: each sheet has a drawing of its own, the objects are numbered from 1 in each, and the shape numbers (of all the sheets) never repeat; the drawing group in the globals counts
    // the shapes, the drawings, and the blocks of numbers, decoded here.
    void notesOnTwoSheetsHaveUniqueShapeNumbersAndTheGroupCountsThemRight()
    {
        const QString one = row(annotated(QStringLiteral("<text:p>a</text:p>")) + annotated(QStringLiteral("<text:p>b</text:p>")));
        const QString two = row(annotated(QStringLiteral("<text:p>c</text:p>")) + annotated(QStringLiteral("<text:p>d</text:p>")) + annotated(QStringLiteral("<text:p>e</text:p>")));
        Workbook source;
        QString why;
        QVERIFY(openBytes(buildOds(contentXml(table(QStringLiteral("S1"), columns(4) + one) + table(QStringLiteral("S2"), columns(4) + two))), QStringLiteral("n.ods"), &source, &why));
        QByteArray xls;
        CopyReport report;
        QVERIFY2(saveXls(source, &xls, &report, &why), qPrintable(why));
        Workbook back;
        QVERIFY2(back.openBinary(xls, &why), qPrintable(why));
        QCOMPARE(readSheetNoteInfos(back, 0).size(), size_t(2));
        QCOMPARE(readSheetNoteInfos(back, 1).size(), size_t(3));
        const QList<RawRecord> records = rawRecords(xls);
        QList<QList<int>> objectIds, noteIds;   // (by sheet)
        QByteArray drawings, group;
        int bofs = 0;
        for (const RawRecord &r : records) {
            if (r.id == 0x0809 && ++bofs > 1) {
                objectIds.append(QList<int>());
                noteIds.append(QList<int>());
            }
            if (r.id == 0x00EB) group = r.data;
            if (r.id == 0x00EC) drawings += r.data;
            if (r.id == 0x005D && !objectIds.isEmpty()) objectIds.last().append(quint8(r.data[6]) | (quint8(r.data[7]) << 8));
            if (r.id == 0x001C && !noteIds.isEmpty()) noteIds.last().append(quint8(r.data[6]) | (quint8(r.data[7]) << 8));
        }
        QCOMPARE(objectIds, (QList<QList<int>>{{1, 2}, {1, 2, 3}}));
        QCOMPARE(noteIds, objectIds);
        QSet<quint32> spids;
        QList<int> drawingNumbers;
        for (const Atom &a : atomsOf(drawings)) {
            if (a.kind == 0xF008) drawingNumbers << a.instance;
            if (a.kind != 0xF00A) continue;
            const quint32 id = quint32(quint8(a.data[0]) | (quint8(a.data[1]) << 8) | (quint8(a.data[2]) << 16) | (quint32(quint8(a.data[3])) << 24));
            QVERIFY2(!spids.contains(id), "a shape number twice");
            spids.insert(id);
        }
        QCOMPARE(drawingNumbers, (QList<int>{1, 2}));
        QCOMPARE(spids.size(), 7);   // (five notes, and the group of each sheet's drawing)
        const QList<Atom> atoms = atomsOf(group);
        QVERIFY(atoms.size() >= 2 && atoms[1].kind == 0xF006);
        const QByteArray &d = atoms[1].data;
        auto word = [&](int at) { return quint32(quint8(d[at]) | (quint8(d[at + 1]) << 8) | (quint8(d[at + 2]) << 16) | (quint32(quint8(d[at + 3])) << 24)); };
        QCOMPARE(word(4), 3u);    // (two blocks of numbers, and the one the format keeps for itself)
        QCOMPARE(word(8), 7u);    // (shapes saved)
        QCOMPARE(word(12), 2u);   // (drawings saved)
        for (const quint32 id : spids) QVERIFY(id < word(0));
    }

    // A workbook with no notes is written to the byte as it was before notes were written: the same file with the writing of notes turned off. (And with notes the two differ, so that the switch is real.)
    void aWorkbookWithNoNotesIsWrittenAsItWasBeforeNotes()
    {
        const QString plain = row(floatCell(1) + stringCell(QStringLiteral("x"))) + row(floatCell(2) + emptyCell());
        const QString noted = row(floatCell(1) + annotated(QStringLiteral("<text:p>n</text:p>")));
        auto write = [](const QString &rows, bool notes) {
            Workbook wb;
            QString why;
            if (!openBytes(notedOds(rows), QStringLiteral("n.ods"), &wb, &why)) return QByteArray();
            xlsWriteNotesForTest(notes);
            QByteArray xls;
            CopyReport report;
            const bool ok = saveXls(wb, &xls, &report, &why);
            xlsWriteNotesForTest(true);
            return ok ? xls : QByteArray();
        };
        const QByteArray on = write(plain, true), off = write(plain, false);
        QVERIFY(!on.isEmpty());
        QCOMPARE(on, off);
        QVERIFY(write(noted, true) != write(noted, false));
    }

    // A box in a column 400 pixels wide and a row 90 tall: the anchor's numbers (a fraction of the cell: 1/1024 across, 1/256 down) are worked out from the cell's real size, so the box lands where it
    // was; read back, and through .xlsx, .xls, and .xlsx again, it is within two pixels.
    void aBoxInAWideColumnAndATallRowKeepsItsPlaceInAnXlsCopy()
    {
        const QString styles = QStringLiteral("<style:style style:name=\"co1\" style:family=\"table-column\"><style:table-column-properties style:column-width=\"300pt\"/></style:style>"
                                              "<style:style style:name=\"ro1\" style:family=\"table-row\"><style:table-row-properties style:row-height=\"67.5pt\" style:use-optimal-row-height=\"false\"/></style:style>");
        const QString box = QStringLiteral("office:display=\"true\" svg:x=\"112.5pt\" svg:y=\"22.5pt\" svg:width=\"75pt\" svg:height=\"30pt\"");
        const QString rows = row(annotated(QStringLiteral("<text:p>wide</text:p>"), box) + emptyCell(), QStringLiteral("table:style-name=\"ro1\""));
        Workbook source;
        QString why;
        QVERIFY(openBytes(buildOds(contentXml(table(QStringLiteral("S"), columns(1, QStringLiteral("table:style-name=\"co1\"")) + columns(3) + rows), styles)), QStringLiteral("n.ods"), &source, &why));
        const NoteBox was = readSheetNoteInfos(source, 0).at(noteKey(0, 0)).box;
        QVERIFY(was.set);
        QCOMPARE(was.x1, 150);
        QCOMPARE(was.y1, 30);
        QByteArray xls;
        CopyReport report;
        QVERIFY2(saveXls(source, &xls, &report, &why), qPrintable(why));
        // the anchor in the record: across 150 of 400 is 384/1024, 250 of 400 is 640/1024; down 30 of 90 is 85/256, 70 of 90 is 199/256
        QList<int> anchor;
        QByteArray drawing;
        for (const RawRecord &r : rawRecords(xls))
            if (r.id == 0x00EC) drawing += r.data;
        for (const Atom &a : atomsOf(drawing))
            if (a.kind == 0xF010 && a.data.size() >= 18)
                for (int k = 0; k < 9; ++k) anchor << (quint8(a.data[2 * k]) | (quint8(a.data[2 * k + 1]) << 8));
        QCOMPARE(anchor.size(), 9);
        auto near = [](int v, int want) { return std::abs(v - want) <= 1; };
        QVERIFY2(anchor[1] == 0 && near(anchor[2], 384) && anchor[3] == 0 && near(anchor[4], 85) && anchor[5] == 0 && near(anchor[6], 640) && anchor[7] == 0 && near(anchor[8], 199), qPrintable(QStringLiteral("%1 %2 %3 %4 %5 %6 %7 %8").arg(anchor[1]).arg(anchor[2]).arg(anchor[3]).arg(anchor[4]).arg(anchor[5]).arg(anchor[6]).arg(anchor[7]).arg(anchor[8])));
        Workbook back;
        QVERIFY2(back.openBinary(xls, &why), qPrintable(why));
        const NoteBox now = readSheetNoteInfos(back, 0).at(noteKey(0, 0)).box;
        QVERIFY(now.set);
        auto within = [](int v, int want) { return std::abs(v - want) <= 2; };
        QVERIFY2(within(now.x1, was.x1) && within(now.y1, was.y1) && within(now.x2, was.x2) && within(now.y2, was.y2) && now.col1 == was.col1 && now.row2 == was.row2,
                 qPrintable(QStringLiteral("%1 %2 %3 %4").arg(now.x1).arg(now.y1).arg(now.x2).arg(now.y2)));
        // .xlsx -> .xls -> .xlsx
        QByteArray xlsx;
        QVERIFY2(saveXlsx(source, SaveChanges(), &xlsx, &why, nullptr), qPrintable(why));
        Workbook first;
        QVERIFY2(openXlsx(xlsx, &first, &why), qPrintable(why));
        const NoteBox inXlsx = readSheetNoteInfos(first, 0).at(noteKey(0, 0)).box;
        QByteArray old;
        QVERIFY2(saveXls(first, &old, &report, &why), qPrintable(why));
        Workbook oldBook;
        QVERIFY2(oldBook.openBinary(old, &why), qPrintable(why));
        QByteArray again;
        QVERIFY2(saveXlsx(oldBook, SaveChanges(), &again, &why, nullptr), qPrintable(why));
        Workbook last;
        QVERIFY2(openXlsx(again, &last, &why), qPrintable(why));
        const NoteBox end = readSheetNoteInfos(last, 0).at(noteKey(0, 0)).box;
        QVERIFY(end.set && inXlsx.set);
        QVERIFY2(within(end.x1, inXlsx.x1) && within(end.y1, inXlsx.y1) && within(end.x2, inXlsx.x2) && within(end.y2, inXlsx.y2) && end.col1 == inXlsx.col1 && end.col2 == inXlsx.col2 && end.row2 == inXlsx.row2,
                 qPrintable(QStringLiteral("%1 %2 %3 %4 / %5 %6 %7 %8").arg(inXlsx.x1).arg(inXlsx.y1).arg(inXlsx.x2).arg(inXlsx.y2).arg(end.x1).arg(end.y1).arg(end.x2).arg(end.y2)));
    }

    // The copy report names what an .xls or .ods copy truly loses of notes now: a conversation of comments (kept as a plain note in an .xls copy), formatting inside the words of a note, and, for an .xls copy, the date an
    // .ods note has. A plain note, its author, its box, and whether it shows are kept, so the report says nothing of them.
    void theCopyReportSaysWhatIsTrulyLostOfNotes()
    {
        // an .ods with a dated note: an .ods copy keeps the date, an .xls copy does not
        const QString rows = row(annotated(QStringLiteral("<dc:creator>Ann</dc:creator><dc:date>2026-01-02T03:04:05</dc:date><text:p>x</text:p>"), QStringLiteral("office:display=\"true\"")));
        Workbook ods;
        QString why;
        QVERIFY(openBytes(notedOds(rows), QStringLiteral("n.ods"), &ods, &why));
        const QStringList forXls = featuresNotInCopy(ods, CopyKind::Xls), forOds = featuresNotInCopy(ods, CopyKind::Ods);
        QVERIFY2(forXls.join(QLatin1Char('|')).contains(QStringLiteral("dates of notes")), qPrintable(forXls.join(QLatin1Char('|'))));
        QVERIFY2(!forOds.join(QLatin1Char('|')).contains(QStringLiteral("note")), qPrintable(forOds.join(QLatin1Char('|'))));
        // a plain note of an .xlsx (no rich text, no conversation): nothing is lost
        QByteArray xlsx;
        QVERIFY2(saveXlsx(ods, SaveChanges(), &xlsx, &why, nullptr), qPrintable(why));
        Workbook plain;
        QVERIFY2(openXlsx(xlsx, &plain, &why), qPrintable(why));
        for (const CopyKind kind : {CopyKind::Xls, CopyKind::Ods}) QVERIFY2(!featuresNotInCopy(plain, kind).join(QLatin1Char('|')).contains(QStringLiteral("note")), "plain notes are kept");
        // formatting inside a note's words and a conversation of comments are lost
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(xlsx, parts));
        const QString comments = QStringLiteral("xl/comments1.xml");
        QVERIFY(parts.contains(comments));
        QByteArray rich = parts[comments];
        rich.replace("<text><t xml:space=\"preserve\">x</t></text>", "<text><r><rPr><b/></rPr><t xml:space=\"preserve\">x</t></r></text>");
        QVERIFY(rich != parts[comments]);
        parts[comments] = rich;
        QByteArray withRuns = zipOf(parts);
        Workbook formatted;
        QVERIFY2(openXlsx(withRuns, &formatted, &why), qPrintable(why));
        for (const CopyKind kind : {CopyKind::Xls, CopyKind::Ods}) QVERIFY2(featuresNotInCopy(formatted, kind).join(QLatin1Char('|')).contains(QStringLiteral("inside the words of a note")), "rich notes lose their formatting");
        parts[QStringLiteral("xl/threadedComments/threadedComment1.xml")] = "<ThreadedComments xmlns=\"http://schemas.microsoft.com/office/spreadsheetml/2018/threadedcomments\"/>";
        Workbook threaded;
        QVERIFY2(openXlsx(zipOf(parts), &threaded, &why), qPrintable(why));
        QVERIFY2(featuresNotInCopy(threaded, CopyKind::Xls).join(QLatin1Char('|')).contains(QStringLiteral("conversations")), "threads are flattened in an .xls copy");
        QVERIFY2(!featuresNotInCopy(threaded, CopyKind::Ods).join(QLatin1Char('|')).contains(QStringLiteral("conversations")), "an .ods copy keeps them");
    }

    // ---- hostile models

    void aCellPastTheOldFormsGridIsCutAndNamed()
    {
        Copies c;
        const QByteArray x = simple(row(1, num(QStringLiteral("A1"), 1) + num(QStringLiteral("IW1"), 2)) + row(70000, num(QStringLiteral("A70000"), 3)) + row(2, num(QStringLiteral("IV2"), 4)));
        QVERIFY2(c.make(x, false), qPrintable(c.why));
        const Sheet b = c.sheet(c.xls, 0);
        QCOMPARE(val(c.xls, b, QStringLiteral("A1")), QStringLiteral("n:1"));
        QCOMPARE(val(c.xls, b, QStringLiteral("IV2")), QStringLiteral("n:4"));
        QCOMPARE(b.cells.cellCount(), qint64(2));
        QVERIFY(!c.xlsReport.trimmed.isEmpty());
        QVERIFY2(c.xlsReport.trimmed.join(QLatin1Char('|')).contains(QLatin1String("2 cells")), qPrintable(c.xlsReport.trimmed.join(QLatin1Char('|'))));
    }

    void aTextLongerThanTheFormatAllowsIsCutAndNamed()
    {
        Copies c;
        const QByteArray x = simple(row(1, str(QStringLiteral("A1"), QString(40000, QLatin1Char('x'))) + str(QStringLiteral("B1"), QStringLiteral("ok"))));
        QVERIFY2(c.make(x), qPrintable(c.why));
        const Sheet b = c.sheet(c.xls, 0), d = c.sheet(c.ods, 0);
        QCOMPARE(b.text(*at(b, QStringLiteral("A1")), c.xls.sharedStrings()).size(), 32767);
        QCOMPARE(d.text(*at(d, QStringLiteral("A1")), c.ods.sharedStrings()).size(), 32767);
        QCOMPARE(val(c.xls, b, QStringLiteral("B1")), QStringLiteral("s:ok"));
        QVERIFY(!c.xlsReport.trimmed.isEmpty());
        QVERIFY(!c.odsReport.trimmed.isEmpty());
    }

    void moreSheetsThanTheOldFormHoldsAreCutAndNamed()
    {
        Copies c;
        QVector<QByteArray> sheets;
        QStringList names;
        for (int i = 0; i < 300; ++i) {
            sheets << worksheet(row(1, num(QStringLiteral("A1"), i)));
            names << QStringLiteral("S%1").arg(i);
        }
        QVERIFY2(c.make(buildXlsx(sheets, QByteArray(), QString(), QString(), QByteArray(), names)), qPrintable(c.why));
        QCOMPARE(c.xls.info().sheets.size(), 255);
        QCOMPARE(c.ods.info().sheets.size(), 300);
        QVERIFY(!c.xlsReport.trimmed.isEmpty());
        QCOMPARE(val(c.xls, c.sheet(c.xls, 254), QStringLiteral("A1")), QStringLiteral("n:254"));
    }

    void aNumberOfFormatsPastTheLimitFallsBackAndIsNamed()
    {
        Copies c;
        QString fmts, xfs = QStringLiteral("<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/>");
        for (int i = 0; i < 300; ++i) {
            fmts += QStringLiteral("<numFmt numFmtId=\"%1\" formatCode=\"0.%2\"/>").arg(164 + i).arg(QString(1 + i % 7, QLatin1Char('0')) + QString::number(i) + QStringLiteral("\\x"));
            xfs += QStringLiteral("<xf numFmtId=\"%1\" fontId=\"0\" fillId=\"0\" borderId=\"0\" applyNumberFormat=\"1\"/>").arg(164 + i);
        }
        const QByteArray styles = stylesWith(fmts, QStringLiteral("<font><sz val=\"11\"/><name val=\"Calibri\"/></font>"),
                                             QStringLiteral("<fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill>"),
                                             QStringLiteral("<border><left/><right/><top/><bottom/><diagonal/></border>"), xfs);
        QString r1, r2;
        for (int i = 0; i < 300; ++i) (i < 200 ? r1 : r2) += num(QStringLiteral("%1%2").arg(columnName(quint32(i % 200))).arg(1 + i / 200), i + 0.5, i + 1);
        QVERIFY2(c.make(simple(row(1, r1) + row(2, r2), QString(), QString(), styles)), qPrintable(c.why));
        const Sheet b = c.sheet(c.xls, 0);
        QCOMPARE(val(c.xls, b, QStringLiteral("A1")), QStringLiteral("n:0.5"));
        int custom = 0;
        for (auto it = c.xls.styles().numFmts.cbegin(); it != c.xls.styles().numFmts.cend(); ++it) ++custom;
        QVERIFY2(custom <= kMaxXlsNumberFormats, qPrintable(QString::number(custom)));
        QVERIFY(!c.xlsReport.trimmed.isEmpty());
        // (the .ods copy has them all)
        QVERIFY(c.sheet(c.ods, 0).cells.cellCount() == 300);
    }

    void moreFontsAndCellFormatsThanTheOldFormHoldsAreCutAndNamed()
    {
        Copies c;
        QString fonts = QStringLiteral("<font><sz val=\"11\"/><name val=\"Calibri\"/></font>");
        for (int i = 0; i < 700; ++i) fonts += QStringLiteral("<font><sz val=\"%1\"/><name val=\"Font %2\"/></font>").arg(8 + i % 40 + 0.25 * (i / 40)).arg(i);
        QString xfs = QStringLiteral("<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/>");
        for (int i = 0; i < 700; ++i)
            for (int indent = 0; indent < 15; ++indent) xfs += QStringLiteral("<xf numFmtId=\"0\" fontId=\"%1\" fillId=\"0\" borderId=\"0\" applyFont=\"1\" applyAlignment=\"1\"><alignment horizontal=\"left\" indent=\"%2\"/></xf>").arg(i + 1).arg(indent + 1);
        const QByteArray styles = stylesWith(QString(), fonts, QStringLiteral("<fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill>"),
                                             QStringLiteral("<border><left/><right/><top/><bottom/><diagonal/></border>"), xfs);
        QString rows;
        for (int r = 0; r < 70; ++r) {
            QString cells;
            for (int k = 0; k < 200; ++k) {
                const int n = r * 200 + k;   // (700 fonts, each with 15 indents, one after another)
                cells += num(QStringLiteral("%1%2").arg(columnName(quint32(k))).arg(r + 1), k, 1 + (n * 11) % 10500);
            }
            rows += row(r + 1, cells);
        }
        QVERIFY2(c.make(simple(rows, QString(), QString(), styles), false), qPrintable(c.why));
        const Sheet b = c.sheet(c.xls, 0);
        QCOMPARE(b.cells.cellCount(), qint64(14000));
        QVERIFY2(c.xls.styles().formats.size() <= kMaxXlsFormats + 1, qPrintable(QString::number(c.xls.styles().formats.size())));
        QVERIFY2(c.xls.styles().fonts.size() <= kMaxXlsFonts + 2, qPrintable(QString::number(c.xls.styles().fonts.size())));
        const QString said = c.xlsReport.trimmed.join(QLatin1Char('|'));
        QVERIFY2(said.contains(QLatin1String("cell formats past")) && said.contains(QLatin1String("fonts past")), qPrintable(said));
        // (the cells keep their values whatever look they were cut to)
        QCOMPARE(val(c.xls, b, QStringLiteral("GR70")), QStringLiteral("n:199"));
    }

    // ---- .ods

    void anOdsCopyHoldsValuesAndFormulas()
    {
        Copies c;
        const QByteArray two = buildXlsx({worksheet(row(1, num(QStringLiteral("A1"), 1.5) + str(QStringLiteral("B1"), QStringLiteral("a <b> & \"c\"\nline two  spaced")) + boolean(QStringLiteral("C1"), false)
                                                         + err(QStringLiteral("D1"), QStringLiteral("#N/A")) + fnum(QStringLiteral("E1"), QStringLiteral("SUM(A1:A2)*2"), 7)
                                                         + fstr(QStringLiteral("F1"), QStringLiteral("B1&\"!\""), QStringLiteral("a!")) + fnum(QStringLiteral("G1"), QStringLiteral("IF(A1>1,\"y\",\"n\")"), 0)
                                                         + fnum(QStringLiteral("H1"), QStringLiteral("Sheet2!A1+1"), 4))
                                                     + row(2, num(QStringLiteral("A2"), 2) + fnum(QStringLiteral("B2"), QStringLiteral("MyName+A2"), 3))),
                                          worksheet(row(1, num(QStringLiteral("A1"), 3)))},
                                         QByteArray(), QString(), QString(), QByteArray(), QStringList(), QStringLiteral("<definedName name=\"MyName\">Sheet1!$A$1</definedName>"));
        QVERIFY2(c.make(two), qPrintable(c.why));
        QVERIFY(c.ods.isConverted());
        const Sheet a = c.sheet(c.original, 0), b = c.sheet(c.ods, 0);
        for (const char *r : {"A1", "B1", "C1", "D1", "E1", "F1", "G1", "H1", "A2", "B2"}) {
            const QString ref = QString::fromLatin1(r);
            QCOMPARE(val(c.ods, b, ref), val(c.original, a, ref));
            QCOMPARE(formula(b, ref), formula(a, ref));
        }
    }

    void anOdsCopyHoldsArrayFormulas()
    {
        Copies c;
        const QByteArray x = simple(row(1, num(QStringLiteral("A1"), 1) + num(QStringLiteral("B1"), 2) + QStringLiteral("<c r=\"C1\"><f t=\"array\" ref=\"C1:C2\">A1:A2*B1:B2</f><v>2</v></c>"))
                                    + row(2, num(QStringLiteral("A2"), 3) + num(QStringLiteral("B2"), 4) + QStringLiteral("<c r=\"C2\"><v>12</v></c>")));
        QVERIFY2(c.make(x), qPrintable(c.why));
        const Sheet b = c.sheet(c.ods, 0);
        QVERIFY(at(b, QStringLiteral("C1"))->flags & ArrayFormula);
        QCOMPARE(val(c.ods, b, QStringLiteral("C2")), QStringLiteral("n:12"));
    }

    // The picture behind the cells is the page layout's tiled background image in the .ods, with its file in the package (and the manifest); a sheet with none has no such element.
    void anOdsCopyKeepsTheBackgroundPicture()
    {
        Copies c;
        const QByteArray png = QByteArray::fromBase64("iVBORw0KGgoAAAANSUhEUgAAAAEAAAABCAYAAAAfFcSJAAAADUlEQVR4nGP4z8DwHwAFAAH/q842iQAAAABJRU5ErkJggg==");
        const QByteArray sheet = worksheet(row(1, num(QStringLiteral("A1"), 1)), QStringLiteral("<pageMargins left=\"0.7\" right=\"0.7\" top=\"0.75\" bottom=\"0.75\" header=\"0.3\" footer=\"0.3\"/><picture r:id=\"rIdB1\"/>"));
        QVector<ExtraPart> extra;
        extra.append({QStringLiteral("xl/media/background1.png"), png, QStringLiteral("image/png"), 0, QStringLiteral("rIdB1"), QStringLiteral("image"), QStringLiteral("../media/background1.png")});
        QVERIFY2(c.make(withParts(buildXlsx({sheet}), extra)), qPrintable(c.why));
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(c.odsBytes, parts));
        const QString styles = QString::fromUtf8(parts.value(QStringLiteral("styles.xml")));
        QVERIFY2(styles.contains(QLatin1String("<style:background-image xlink:href=\"Pictures/bg")) && styles.contains(QLatin1String("style:repeat=\"repeat\"")), qPrintable(styles.left(3000)));
        QString file;
        for (auto it = parts.cbegin(); it != parts.cend(); ++it)
            if (it.key().startsWith(QLatin1String("Pictures/bg"))) file = it.key();
        QVERIFY(!file.isEmpty());
        QCOMPARE(parts.value(file), png);
        QVERIFY(QString::fromUtf8(parts.value(QStringLiteral("META-INF/manifest.xml"))).contains(file));
        // none: no element
        Copies d;
        QVERIFY2(d.make(simple(row(1, num(QStringLiteral("A1"), 1)))), qPrintable(d.why));
        QMap<QString, QByteArray> plain;
        QVERIFY(jp::readZip(d.odsBytes, plain));
        QVERIFY(!QString::fromUtf8(plain.value(QStringLiteral("styles.xml"))).contains(QLatin1String("background-image")));
    }

    // The page setup and links are in the .ods in the form the other program reads: the page layout and master page, the breaks before rows, and a link around the text of its cell.
    void anOdsCopyHoldsThePageSetupAndLinks()
    {
        Copies c;
        const QByteArray x = simple(row(1, str(QStringLiteral("A1"), QStringLiteral("link here")) + num(QStringLiteral("B1"), 2)) + row(12, num(QStringLiteral("A12"), 3)),
                                    QStringLiteral("<hyperlinks><hyperlink ref=\"A1\" location=\"Sheet1!B1\" display=\"link here\"/></hyperlinks><printOptions gridLines=\"1\"/>"
                                                   "<pageMargins left=\"0.5\" right=\"0.6\" top=\"0.8\" bottom=\"0.9\" header=\"0.2\" footer=\"0.25\"/><pageSetup paperSize=\"9\" scale=\"80\" orientation=\"landscape\"/>"
                                                   "<headerFooter><oddHeader>&amp;LLeft&amp;CPage &amp;P&amp;RRight</oddHeader><oddFooter>&amp;A</oddFooter></headerFooter><rowBreaks count=\"1\" manualBreakCount=\"1\"><brk id=\"10\" max=\"16383\" man=\"1\"/></rowBreaks>"));
        QVERIFY2(c.make(x), qPrintable(c.why));
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(c.odsBytes, parts));
        const QString styles = QString::fromUtf8(parts.value(QStringLiteral("styles.xml"))), content = QString::fromUtf8(parts.value(QStringLiteral("content.xml")));
        QVERIFY2(styles.contains(QLatin1String("style:print-orientation=\"landscape\"")) && styles.contains(QLatin1String("style:scale-to=\"80%\"")), qPrintable(styles.left(3000)));
        QVERIFY(styles.contains(QLatin1String("<style:region-left><text:p>Left</text:p></style:region-left>")));
        QVERIFY(styles.contains(QLatin1String("<text:page-number>")) && styles.contains(QLatin1String("<text:sheet-name/>")));
        QVERIFY(styles.contains(QLatin1String("style:print=\"charts drawings objects zero-values grid\"")));
        QVERIFY(content.contains(QLatin1String("fo:break-before=\"page\"")));
        QVERIFY2(content.contains(QLatin1String("<text:a xlink:href=\"#Sheet1.B1\" xlink:type=\"simple\">link here</text:a>")), qPrintable(content.mid(content.indexOf(QLatin1String("<table:table "))).left(1500)));
        QVERIFY(c.odsReport.notKept.join(QLatin1Char('|')).indexOf(QLatin1String("page setup")) < 0);
    }

    // A cell with no look of its own in a column that has one is plain, not the column's: the document says so for it.
    void aPlainCellInAStyledColumnStaysPlainInAnOdsCopy()
    {
        Copies c;
        const QByteArray styles = stylesWith(QStringLiteral("<numFmt numFmtId=\"164\" formatCode=\"0.000\"/>"), QStringLiteral("<font><sz val=\"11\"/><name val=\"Calibri\"/></font>"),
                                             QStringLiteral("<fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill>"),
                                             QStringLiteral("<border><left/><right/><top/><bottom/><diagonal/></border>"),
                                             QStringLiteral("<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/><xf numFmtId=\"164\" fontId=\"0\" fillId=\"0\" borderId=\"0\" applyNumberFormat=\"1\"/>"));
        const QByteArray x = simple(row(1, num(QStringLiteral("A1"), 5, 0) + num(QStringLiteral("B1"), 6, 1)) + row(2, num(QStringLiteral("A2"), 7, 1)), QString(),
                                    QStringLiteral("<cols><col min=\"1\" max=\"1\" width=\"12\" style=\"1\" customWidth=\"1\"/></cols>"), styles);
        QVERIFY2(c.make(x), qPrintable(c.why));
        const Sheet b = c.sheet(c.ods, 0);
        QCOMPARE(c.ods.styles().formatCode(at(b, QStringLiteral("A1"))->style, QLocale::c()), QStringLiteral("General"));
        QCOMPARE(c.ods.styles().formatCode(at(b, QStringLiteral("A2"))->style, QLocale::c()), QStringLiteral("0.000"));
    }

    // A format of four sections keeps its fourth (the section for texts) even when it is empty.
    void aFormatWithAnEmptyTextSectionComesBackWithIt()
    {
        Copies c;
        const QByteArray styles = stylesWith(QStringLiteral("<numFmt numFmtId=\"164\" formatCode=\"0_);[Red]\\(0\\);;\"/>"), QStringLiteral("<font><sz val=\"11\"/><name val=\"Calibri\"/></font>"),
                                             QStringLiteral("<fill><patternFill patternType=\"none\"/></fill><fill><patternFill patternType=\"gray125\"/></fill>"),
                                             QStringLiteral("<border><left/><right/><top/><bottom/><diagonal/></border>"),
                                             QStringLiteral("<xf numFmtId=\"0\" fontId=\"0\" fillId=\"0\" borderId=\"0\"/><xf numFmtId=\"164\" fontId=\"0\" fillId=\"0\" borderId=\"0\" applyNumberFormat=\"1\"/>"));
        QVERIFY2(c.make(simple(row(1, num(QStringLiteral("A1"), 5, 1)), QString(), QString(), styles)), qPrintable(c.why));
        const Sheet b = c.sheet(c.ods, 0);
        const QString code = c.ods.styles().formatCode(at(b, QStringLiteral("A1"))->style, QLocale::c());
        QCOMPARE(code.count(QLatin1Char(';')), 3);
    }

    // Gaps between the rows and between the cells are written as repeats, not as the empty rows and cells they are, and read back to the same places.
    void anOdsCopyWritesGapsAsRepeatsAndReadsThemBack()
    {
        Copies c;
        QString rows;
        for (int i = 1; i <= 60; ++i) rows += row(i, num(QStringLiteral("A%1").arg(i), i));
        rows += row(5000, num(QStringLiteral("A5000"), 5000) + num(QStringLiteral("E5000"), 1) + num(QStringLiteral("XFD5000"), 2));
        rows += row(900000, str(QStringLiteral("C900000"), QStringLiteral("far")));
        QVERIFY2(c.make(simple(rows)), qPrintable(c.why));
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(c.odsBytes, parts));
        const QString content = QString::fromUtf8(parts.value(QStringLiteral("content.xml")));
        QVERIFY2(content.contains(QLatin1String("table:number-rows-repeated=\"4939\"")), "the gap of rows is not a repeat");
        QVERIFY2(content.contains(QLatin1String("table:number-columns-repeated=\"16379\"")) || content.contains(QLatin1String("table:number-columns-repeated=\"3\"")), "the gaps of cells are not repeats");
        QVERIFY(content.size() < 100000);
        const Sheet b = c.sheet(c.ods, 0);
        QCOMPARE(b.cells.cellCount(), qint64(60 + 3 + 1));
        QCOMPARE(val(c.ods, b, QStringLiteral("A60")), QStringLiteral("n:60"));
        QCOMPARE(val(c.ods, b, QStringLiteral("XFD5000")), QStringLiteral("n:2"));
        QCOMPARE(val(c.ods, b, QStringLiteral("C900000")), QStringLiteral("s:far"));
    }

    // The most sheets the old form holds (255) are all written, and none is named as cut.
    void exactlyTheMostSheetsTheOldFormHoldsAreAllWritten()
    {
        Copies c;
        QVector<QByteArray> sheets;
        QStringList names;
        for (int i = 0; i < 255; ++i) {
            sheets << worksheet(row(1, num(QStringLiteral("A1"), i)));
            names << QStringLiteral("S%1").arg(i);
        }
        QVERIFY2(c.make(buildXlsx(sheets, QByteArray(), QString(), QString(), QByteArray(), names)), qPrintable(c.why));
        QCOMPARE(c.xls.info().sheets.size(), 255);
        QCOMPARE(val(c.xls, c.sheet(c.xls, 254), QStringLiteral("A1")), QStringLiteral("n:254"));
        QVERIFY2(c.xlsReport.trimmed.isEmpty(), qPrintable(c.xlsReport.trimmed.join(QLatin1Char('|'))));
    }

    // A workbook stream past about 6.8 MB needs the extra table of sector numbers in the container (the DIFAT): the copy of a sheet of some 420,000 numbers has it, and reads back.
    void aVeryLargeXlsCopyUsesTheContainersExtraSectorTable()
    {
        Copies c;
        QString rows;
        for (int r = 1; r <= 1700; ++r) {
            QString cells;
            for (int col = 0; col < 250; ++col) cells += num(columnName(quint32(col)) + QString::number(r), r * 0.37 + col * 1.0001);
            rows += row(r, cells);
        }
        QVERIFY2(c.make(simple(rows), false), qPrintable(c.why));
        QVERIFY2(c.xlsBytes.size() > 7200000, qPrintable(QString::number(c.xlsBytes.size())));
        // (the header of the container: the first sector of the extra table at 68, and how many sectors it has at 72)
        const quint32 difatSectors = quint8(c.xlsBytes[72]) | (quint8(c.xlsBytes[73]) << 8) | (quint8(c.xlsBytes[74]) << 16) | (quint32(quint8(c.xlsBytes[75])) << 24);
        QVERIFY2(difatSectors > 0, "the container has no extra sector table");
        const Sheet a = c.sheet(c.original, 0), b = c.sheet(c.xls, 0);
        QCOMPARE(b.cells.cellCount(), a.cells.cellCount());
        for (const char *ref : {"A1", "IA1700", "HZ850", "B1699"}) QCOMPARE(val(c.xls, b, QString::fromLatin1(ref)), val(c.original, a, QString::fromLatin1(ref)));
    }

    // ---- what the copy cannot hold

    void whatACopyLacksIsNamed()
    {
        Workbook wb;
        QString why;
        const QByteArray x = simple(row(1, num(QStringLiteral("A1"), 1)),
                                    QStringLiteral("<conditionalFormatting sqref=\"A1\"><cfRule type=\"cellIs\" dxfId=\"0\" priority=\"1\" operator=\"greaterThan\"><formula>0</formula></cfRule></conditionalFormatting>"
                                                   "<dataValidations count=\"1\"><dataValidation type=\"whole\" sqref=\"A1\"><formula1>1</formula1></dataValidation></dataValidations>"));
        QVERIFY2(openXlsx(x, &wb, &why), qPrintable(why));
        const QString xlsList = featuresNotInCopy(wb, CopyKind::Xls).join(QLatin1Char('|'));
        QVERIFY2(xlsList.contains(QLatin1String("conditional")), qPrintable(xlsList));
        QVERIFY2(xlsList.contains(QLatin1String("validation")), qPrintable(xlsList));
    }

    void aCopyIsNotMadeOfAWorkbookWithNoSheet()
    {
        Copies c;
        QVERIFY2(c.make(simple(QString())), qPrintable(c.why));
        QCOMPARE(c.xls.info().sheets.size(), 1);
        QCOMPARE(c.ods.info().sheets.size(), 1);
    }

    // ---- review fixes

    // A record is at most 8,224 bytes: a formula whose tokens do not fit is written as its value and named, never cut short.
    void aFormulaTooLongForARecordIsWrittenAsItsValueNotCut()
    {
        Copies c;
        const QByteArray x = simple(row(1, num(QStringLiteral("A1"), 2) + fnum(QStringLiteral("B1"), QStringLiteral("SUMPRODUCT(") + manyOnes(1000) + QLatin1Char(')'), 1000)
                                              + fnum(QStringLiteral("C1"), QStringLiteral("SUMPRODUCT(") + manyOnes(100) + QLatin1Char(')'), 100) + fnum(QStringLiteral("D1"), QStringLiteral("A1*3"), 6)));
        QVERIFY2(c.make(x, false), qPrintable(c.why));
        bool ok = false;
        rawRecords(c.xlsBytes, &ok);
        QVERIFY2(ok, "a record is longer than the format allows or the stream does not end where a record ends");
        const Sheet b = c.sheet(c.xls, 0);
        QCOMPARE(val(c.xls, b, QStringLiteral("B1")), QStringLiteral("n:1000"));
        QVERIFY(!b.cells.find(0, 1)->hasFormula());
        QVERIFY(b.cells.find(0, 2)->hasFormula());
        QVERIFY(b.cells.find(0, 3)->hasFormula());
        QCOMPARE(c.xlsReport.formulasAsValues, qint64(1));
        QVERIFY2(c.xlsReport.notKept.join(QLatin1Char(' ')).contains(QLatin1String("formula")), qPrintable(c.xlsReport.notKept.join(QLatin1Char('|'))));
    }

    // A name of 255 characters whose formula does not fit stands for #REF!, and is named in the report.
    void aNameWhoseRecordWouldBeTooLongStandsForRefAndIsNamed()
    {
        Copies c;
        const QString longName = QString(254, QChar(0x0151)) + QLatin1Char('x');   // 255 characters, all but one of them wide
        const QString names = QStringLiteral("<definedName name=\"%1\">SUMPRODUCT(%2)</definedName><definedName name=\"Fine\">Sheet1!$A$1</definedName>").arg(longName, manyOnes(870));
        QVERIFY2(c.make(simple(row(1, num(QStringLiteral("A1"), 1)), QString(), QString(), QByteArray(), names), false), qPrintable(c.why));
        bool ok = false;
        rawRecords(c.xlsBytes, &ok);
        QVERIFY2(ok, "a record is longer than the format allows");
        QString refOfLong, refOfFine;
        for (const DefinedName &d : c.xls.info().definedNames) {
            if (d.name == longName) refOfLong = d.ref;
            if (d.name == QLatin1String("Fine")) refOfFine = d.ref;
        }
        QCOMPARE(refOfLong, QStringLiteral("#REF!"));
        QCOMPARE(refOfFine, QStringLiteral("Sheet1!$A$1"));
        QVERIFY2(c.xlsReport.trimmed.join(QLatin1Char(' ')).contains(QLatin1String("name")), qPrintable(c.xlsReport.trimmed.join(QLatin1Char('|'))));
    }

    // The numbers the format gives built-in names, tested against the bytes: 6 the print area, 7 the print titles, 8 the macro recorder, 0x0C the sheet title, 0x0D the filter's range.
    void theBuiltInNamesCarryTheNumbersTheFormatGivesThem()
    {
        Copies c;
        const QByteArray x = simple(row(1, num(QStringLiteral("A1"), 1)), QString(), QString(), QByteArray(),
                                    QStringLiteral("<definedName name=\"_xlnm.Print_Area\" localSheetId=\"0\">Sheet1!$A$1:$C$9</definedName>"
                                                   "<definedName name=\"_xlnm.Print_Titles\" localSheetId=\"0\">Sheet1!$1:$2</definedName>"
                                                   "<definedName name=\"_xlnm.Recorder\" localSheetId=\"0\">Sheet1!$A$1</definedName>"
                                                   "<definedName name=\"_xlnm.Sheet_Title\" localSheetId=\"0\">Sheet1!$A$1</definedName>"
                                                   "<definedName name=\"_xlnm._FilterDatabase\" localSheetId=\"0\" hidden=\"1\">Sheet1!$A$1:$C$9</definedName>"));
        QVERIFY2(c.make(x, false), qPrintable(c.why));
        QList<int> codes;
        for (const RawRecord &r : rawRecords(c.xlsBytes))
            if (r.id == 0x0018 && (quint8(r.data[0]) & 0x20)) codes << quint8(r.data[15]);   // (the name's one character, after the 14 bytes of the head and the wide flag)
        std::sort(codes.begin(), codes.end());
        QCOMPARE(codes, (QList<int>{6, 7, 8, 0x0C, 0x0D}));
        QSet<QString> back;
        for (const DefinedName &d : c.xls.info().definedNames) back.insert(d.name);
        QVERIFY2(back.contains(QStringLiteral("_xlnm.Recorder")) && back.contains(QStringLiteral("_xlnm.Sheet_Title")) && back.contains(QStringLiteral("_xlnm._FilterDatabase")),
                 qPrintable(QStringList(back.values()).join(QLatin1Char(' '))));
    }

    // The words of the report: no "2nd", which reads wrong in other languages and for 255, and a sheet name the format does not cut for OpenDocument.
    void theReportOfCutSheetsHasNoOrdinalAndOdsKeepsLongSheetNames()
    {
        Copies c;
        QVector<QByteArray> sheets;
        QStringList names;
        for (int i = 0; i < 260; ++i) {
            sheets << worksheet(row(1, num(QStringLiteral("A1"), i)));
            names << QStringLiteral("S%1").arg(i);
        }
        names[0] = QStringLiteral("A sheet whose name is longer than thirty-one characters");
        QVERIFY2(c.make(buildXlsx(sheets, QByteArray(), QString(), QString(), QByteArray(), names)), qPrintable(c.why));
        const QString said = c.xlsReport.trimmed.join(QLatin1Char('|'));
        QVERIFY2(!said.contains(QLatin1String("nd or later")) && !said.contains(QLatin1String("2nd")), qPrintable(said));
        QVERIFY2(said.contains(QLatin1String("255")), qPrintable(said));
        QCOMPARE(c.xls.info().sheets[0].name, names[0].left(31));
        // (the copy holds the name whole; this program's reader shortens it to what the .xlsx form allows when it reads the file)
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(c.odsBytes, parts));
        QVERIFY(QString::fromUtf8(parts.value(QStringLiteral("content.xml"))).contains(QLatin1String("table:name=\"") + names[0] + QLatin1String("\"")));
    }

    // A long chain of the same operator is as wide as it is long, not as deep: 600 terms are written as a formula, and the result reads back as the same text.
    void aLongChainOfTermsKeepsItsFormula()
    {
        Copies c;
        QStringList terms, products;
        for (int i = 0; i < 600; ++i) terms << QStringLiteral("A1");
        for (int i = 0; i < 300; ++i) products << QStringLiteral("A1*2");
        const QString sum = terms.join(QLatin1Char('+')), mixed = products.join(QLatin1Char('-')), joined = QStringLiteral("\"a\"&") + QStringList(300, QStringLiteral("\"b\"")).join(QLatin1Char('&'));
        QVERIFY2(c.make(simple(row(1, num(QStringLiteral("A1"), 1) + fnum(QStringLiteral("B1"), sum, 600) + fnum(QStringLiteral("C1"), mixed, -300) + fstr(QStringLiteral("D1"), joined, QStringLiteral("a") + QString(300, QLatin1Char('b'))))), false), qPrintable(c.why));
        const Sheet a = c.sheet(c.original, 0), b = c.sheet(c.xls, 0);
        for (const char *ref : {"B1", "C1", "D1"}) {
            QVERIFY2(b.cells.find(0, ref[0] - 'A')->hasFormula(), ref);
            QCOMPARE(formula(b, QString::fromLatin1(ref)), formula(a, QString::fromLatin1(ref)));
        }
        QCOMPARE(c.xlsReport.formulasAsValues, qint64(0));
    }

    // The tokens of IF and CHOOSE as the format has them (the jump records after the condition and after each choice), and the class of a reference by what the function asks for:
    // a value for ABS, a reference for SUM, the condition of IF a value and its choices references. Bytes checked against the formulas of real files.
    void theTokensOfIfChooseAndTheClassesOfReferencesAreTheFormats()
    {
        XlsCompileContext cx;
        cx.sheetNames = {QStringLiteral("Sheet1")};
        cx.xti = [](int, int) { return 0; };
        auto hex = [&](const QString &f) {
            QByteArray rgce, extra;
            QString why;
            if (!xlsCompileFormula(f, cx, &rgce, &extra, &why)) return QStringLiteral("refused: ") + why;
            return QString::fromLatin1(rgce.toHex(' '));
        };
        QCOMPARE(hex(QStringLiteral("ABS(A1)")), QStringLiteral("44 00 00 00 c0 41 18 00"));
        QCOMPARE(hex(QStringLiteral("SUM(A1)")), QStringLiteral("24 00 00 00 c0 42 01 04 00"));
        QCOMPARE(hex(QStringLiteral("IF(A1>1,\"yes\",\"no\")")), QStringLiteral("44 00 00 00 c0 1e 01 00 0d 19 02 0a 00 17 03 00 79 65 73 19 08 0c 00 17 02 00 6e 6f 19 08 03 00 42 03 01 00"));
        QCOMPARE(hex(QStringLiteral("IF(A1,B1,C1)")), QStringLiteral("44 00 00 00 c0 19 02 09 00 24 00 00 01 c0 19 08 0c 00 24 00 00 02 c0 19 08 03 00 42 03 01 00"));
        QCOMPARE(hex(QStringLiteral("IF(A1,B1)")), QStringLiteral("44 00 00 00 c0 19 02 09 00 24 00 00 01 c0 19 08 03 00 42 02 01 00"));
        QCOMPARE(hex(QStringLiteral("CHOOSE(A1,\"a\",\"b\")")),
                 QStringLiteral("44 00 00 00 c0 19 04 02 00 06 00 0e 00 16 00 17 01 00 61 19 08 0b 00 17 01 00 62 19 08 03 00 42 03 64 00"));
    }

    // A save can be stopped in the middle of a sheet, not only between rows: a sheet of one very wide row, and one of a few hundred rows, are stopped after a few thousand cells.
    void aSaveIsStoppedInTheMiddleOfASheet()
    {
        auto colName = [](int i) {
            QString s;
            for (int n = i + 1; n > 0; n = (n - 1) / 26) s.prepend(QChar('A' + (n - 1) % 26));
            return s;
        };
        QString wide, tall;
        for (int c = 0; c < 20000; ++c) wide += num(colName(c) + QStringLiteral("1"), c);
        for (int r = 1; r <= 300; ++r) {
            QString cells;
            for (int c = 0; c < 256; ++c) cells += num(colName(c) + QString::number(r), r + c);
            tall += row(r, cells);
        }
        Workbook wb;
        QString why;
        QVERIFY2(openXlsx(simple(row(1, wide)), &wb, &why), qPrintable(why));
        Workbook wb2;
        QVERIFY2(openXlsx(simple(tall), &wb2, &why), qPrintable(why));
        // (stop at the sixth look: before, the looks were at the start, at each sheet, and at the first row, and so never got there)
        for (int which = 0; which < 2; ++which) {
            int looks = 0;
            QByteArray out;
            CopyReport report;
            const auto stop = [&] { return ++looks >= 6; };
            const bool ok = which == 0 ? saveOds(wb, &out, &report, &why, stop) : saveXls(wb2, &out, &report, &why, stop);
            QVERIFY2(!ok, which == 0 ? "the .ods save was not stopped" : "the .xls save was not stopped");
            QVERIFY(looks >= 6);
        }
    }

    // A small workbook's stream is padded to 4,096 bytes, so that it lies in whole sectors of the container and not in its small-stream area, where some programs do not look.
    void aSmallWorkbookStreamIsPaddedToTheSmallestRegularSize()
    {
        Copies c;
        QVERIFY2(c.make(simple(row(1, num(QStringLiteral("A1"), 1))), false), qPrintable(c.why));
        jp::cfb::File f;
        QString why;
        QVERIFY2(jp::cfb::read(c.xlsBytes, &f, &why), qPrintable(why));
        QVERIFY2(f.stream(QStringLiteral("Workbook")).size() >= 4096, qPrintable(QString::number(f.stream(QStringLiteral("Workbook")).size())));
        QCOMPARE(val(c.xls, c.sheet(c.xls, 0), QStringLiteral("A1")), QStringLiteral("n:1"));
    }

    // Finding the cells a merged range covers is a lookup, not a scan of all the ranges for each cell: 2,000 merged ranges side by side cost a few steps for each of 8,000 cells.
    void theCellsAMergedRangeCoversAreFoundByLookup()
    {
        Copies c;
        QString r1, r2, merges;
        for (int i = 0; i < 2000; ++i) {
            const QString a = columnName(quint32(2 * i)), b = columnName(quint32(2 * i + 1));
            r1 += num(a + QStringLiteral("1"), i) + num(b + QStringLiteral("1"), -i);
            r2 += num(a + QStringLiteral("2"), i) + num(b + QStringLiteral("2"), -i);
            merges += QStringLiteral("<mergeCell ref=\"%1:%2\"/>").arg(a + QStringLiteral("1"), b + QStringLiteral("2"));
        }
        const qint64 before = odsCoveredWorkForTest(), lookupsBefore = odsCoveredLookupsForTest();
        QVERIFY2(c.make(simple(row(1, r1) + row(2, r2), QStringLiteral("<mergeCells count=\"2000\">") + merges + QStringLiteral("</mergeCells>"))), qPrintable(c.why));
        const qint64 work = odsCoveredWorkForTest() - before;
        const qint64 lookups = odsCoveredLookupsForTest() - lookupsBefore;
        QVERIFY2(lookups >= 8000, qPrintable(QString::number(lookups)));   // (each of the 8,000 cells was asked about)
        QVERIFY2(work <= lookups * 12, qPrintable(QStringLiteral("%1 looks for %2 questions").arg(work).arg(lookups)));   // (2,000 stretches are halved to one in 11 looks; a scan would be a thousand)
        const Sheet b = c.sheet(c.ods, 0);
        QCOMPARE(b.merges.size(), 2000);
        QCOMPARE(val(c.ods, b, QStringLiteral("A1")), QStringLiteral("n:0"));
        QCOMPARE(val(c.ods, b, columnName(3998) + QStringLiteral("1")), QStringLiteral("n:1999"));   // (the first cell of the last range)
    }

    // The arrays an .ods copy writes are bounded in all as the .xls copy's are (2,000,000 cells), and one too large, or past the total, is written as its values and named.
    void arraysPastTheTotalAreWrittenAsValuesInAnOdsCopy()
    {
        Copies c;
        auto array = [](const QString &ref, const QString &first, double v) {
            return QStringLiteral("<c r=\"%1\"><f t=\"array\" ref=\"%2\">1+1</f><v>%3</v></c>").arg(first, ref).arg(v);
        };
        const QByteArray x = simple(row(1, array(QStringLiteral("A1:A1500000"), QStringLiteral("A1"), 2) + array(QStringLiteral("B1:B900000"), QStringLiteral("B1"), 2) + array(QStringLiteral("C1:C900000"), QStringLiteral("C1"), 2)
                                              + array(QStringLiteral("D1:D900000"), QStringLiteral("D1"), 2) + num(QStringLiteral("E1"), 1)));
        QVERIFY2(c.make(x), qPrintable(c.why));
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(c.odsBytes, parts));
        const QString content = QString::fromUtf8(parts.value(QStringLiteral("content.xml")));
        QCOMPARE(content.count(QLatin1String("table:number-matrix-rows-spanned")), 2);   // (B and C, which fit; A is past the size one may have, and D past the total)
        QCOMPARE(c.odsReport.formulasAsValues, qint64(2));
    }

    // The cap on cells is applied as the cells are taken from the sheet, not after all of them are copied: a sheet of 1,000 cells with a cap of 100 gives the first 100 in order and counts the rest.
    void theCellsOfASheetAreCopiedOnlyUpToTheCap()
    {
        QString rows;
        for (int r = 1; r <= 100; ++r) {
            QString cells;
            for (int col = 0; col < 10; ++col) cells += num(columnName(quint32(col)) + QString::number(r), r * 100 + col);
            rows += row(r, cells);
        }
        Workbook wb;
        QString why;
        QVERIFY2(openXlsx(simple(rows), &wb, &why), qPrintable(why));
        Sheet sheet;
        wb.readSheet(0, &sheet);
        qint64 left = -1;
        const std::vector<PlacedCell> few = oldsave::sortedCells(sheet, 100, &left);
        QCOMPARE(qint64(few.size()), qint64(100));
        QCOMPARE(left, qint64(900));
        QCOMPARE(few.front().row, quint32(0));
        QCOMPARE(few.back().row, quint32(9));
        QCOMPARE(few.back().col, quint32(9));
        const std::vector<PlacedCell> all = oldsave::sortedCells(sheet, 5000, &left);
        QCOMPARE(qint64(all.size()), qint64(1000));
        QCOMPARE(left, qint64(0));
    }

    // The panes of a frozen sheet: a PANE of ten bytes, and a selection for each pane the split makes (one for a split of rows or of columns, two; for both, four). The copies of two workbooks
    // with frozen panes were refused as damaged by the program the format is named for, for a PANE of nine bytes.
    void aFrozenSheetHasTenBytePaneAndASelectionForEachPane()
    {
        const QString rows = row(1, num(QStringLiteral("A1"), 1) + num(QStringLiteral("B1"), 2)) + row(5, num(QStringLiteral("A5"), 3));
        const QStringList views = {QStringLiteral("<pane ySplit=\"3\" topLeftCell=\"A4\" activePane=\"bottomLeft\" state=\"frozen\"/>"),
                                   QStringLiteral("<pane xSplit=\"1\" topLeftCell=\"B1\" activePane=\"topRight\" state=\"frozen\"/>"),
                                   QStringLiteral("<pane xSplit=\"1\" ySplit=\"3\" topLeftCell=\"B4\" activePane=\"bottomRight\" state=\"frozen\"/>")};
        const int selections[] = {2, 2, 4};
        for (int i = 0; i < 3; ++i) {
            Copies c;
            QVERIFY2(c.make(simple(rows, QString(), QStringLiteral("<sheetViews><sheetView workbookViewId=\"0\">") + views[i] + QStringLiteral("</sheetView></sheetViews>")), false), qPrintable(c.why));
            int paneLength = 0, selectionCount = 0;
            for (const RawRecord &r : rawRecords(c.xlsBytes)) {
                if (r.id == 0x0041) paneLength = int(r.data.size());
                if (r.id == 0x001D) ++selectionCount;
            }
            QCOMPARE(paneLength, 10);
            QCOMPARE(selectionCount, selections[i]);
        }
    }

    // The structure check itself: a PANE of nine bytes, a selection missing, and a name whose tokens are an error value are what it names.
    void theStructureCheckNamesWhatIsWrong()
    {
        Copies c;
        QVERIFY2(c.make(simple(row(1, num(QStringLiteral("A1"), 1))), false), qPrintable(c.why));
        QVERIFY(xlstest::validateXls(c.xlsBytes).isEmpty());
        QString why;
        QVERIFY(!xlstest::validateTokens(QByteArray::fromHex("1E01001E0200"), -1, -1, &why));   // two values left over
        QVERIFY(!xlstest::validateTokens(QByteArray::fromHex("39000001000000450000020000c000c04202ff00"), -1, -1, &why));   // an add-in call given a range of the value class
        QVERIFY(xlstest::validateTokens(QByteArray::fromHex("39000001000000250000020000c000c04202ff00"), -1, -1, &why));
        QVERIFY(xlstest::validateTokens(QByteArray::fromHex("1E01001E020003"), -1, -1, &why));
        QVERIFY(!xlstest::validateTokens(QByteArray::fromHex("3B050000000000000000"), 2, -1, &why));   // a reference through an external sheet that is not in the list, and cut off
    }

    // Over a list of workbooks (the path of a file of names in XLS_VALIDATE_LIST, one to a line; skipped without it, and no file of the list is in the repository): the .xls copy of each is
    // checked for its structure. The count of failures is the bar: none.
    void theCopiesOfAListOfWorkbooksAreWellFormed()
    {
        const QByteArray list = qgetenv("XLS_VALIDATE_LIST");
        if (list.isEmpty()) QSKIP("XLS_VALIDATE_LIST names no list");
        QFile f(QString::fromLocal8Bit(list));
        QVERIFY(f.open(QIODevice::ReadOnly));
        qint64 checked = 0, bad = 0;
        QStringList firsts;
        const int step = std::max(1, qEnvironmentVariableIntValue("XLS_VALIDATE_STEP"));
        int n = 0;
        while (!f.atEnd()) {
            const QString path = QString::fromLocal8Bit(f.readLine()).trimmed();
            if (path.isEmpty() || (n++ % step) != 0) continue;
            Workbook wb;
            QString why;
            if (!wb.openFile(path, &why)) continue;
            QByteArray out;
            CopyReport report;
            if (!saveXls(wb, &out, &report, &why)) continue;
            ++checked;
            const QString broken = xlstest::validateXls(out);
            if (!broken.isEmpty()) {
                ++bad;
                if (firsts.size() < 10) firsts << path + QStringLiteral(": ") + broken;
            }
        }
        qInfo("%lld copies checked, %lld malformed", checked, bad);
        QVERIFY2(bad == 0, qPrintable(firsts.join(QLatin1Char('\n'))));
    }

    // The tokens of formulas as a real program wrote them in real .xls files (the formula's text, and the bytes of the file's own tokens, with the marks for spaces left out): the class of every
    // reference by what the function asks for (a value for a text function nested in another, a reference for a sum, an array in SUMPRODUCT and the operators inside it), the volatile mark, and the
    // jumps of a nested IF. A reference in the wrong class is worked out differently by that program: every formula of a sheet that took a text function's argument as a reference gave #VALUE!.
    void theTokensOfRealFormulasAreWrittenByteForByte()
    {
        XlsCompileContext cx;
        cx.sheetNames = {QStringLiteral("Sheet1")};
        cx.xti = [](int, int) { return 0; };
        struct Case {
            const char *text;
            const char *bytes;
        };
        const Case cases[] = {
            {"NORMSINV(I3)", "44 02 00 08 c0 41 28 01"},
            {"CONCATENATE(F166,\" \",F167)", "44 a5 00 05 c0 17 01 00 20 44 a6 00 05 c0 42 03 50 01"},
            {"CEILING(SUMPRODUCT(B138:B142*C41:C45),100)", "65 89 00 8d 00 01 c0 01 c0 65 28 00 2c 00 02 c0 02 c0 05 42 01 e4 00 1e 64 00 41 20 01"},
            {"NOW()", "19 01 00 00 41 4a 00"},
            {"HYPERLINK(CONCATENATE($H$4,F6),G6)", "44 03 00 07 00 44 05 00 05 c0 42 02 50 01 44 05 00 06 c0 42 02 67 01"},
            {"IF(C9>C27*$A$31,$A$33,IF(C9<C27*$A$32,$A$34,$A$35))",
             "44 08 00 02 c0 44 1a 00 02 c0 44 1e 00 00 00 05 0d 19 02 09 00 24 20 00 00 00 19 08 32 00 44 08 00 02 c0 44 1a 00 02 c0 44 1f 00 00 00 05 09 19 02 09 00 24 21 00 00 00 19 08 0c 00 "
             "24 22 00 00 00 19 08 03 00 22 03 01 00 19 08 03 00 42 03 01 00"},
            {"IF(INDIRECT(B2&\"!\"&CHAR(64+D2)&C2)>0,FALSE,TRUE)",
             "19 01 00 00 44 01 00 01 c0 17 01 00 21 08 1e 40 00 44 01 00 03 c0 03 41 6f 00 08 44 01 00 02 c0 08 42 01 94 00 1e 00 00 0d 19 02 06 00 1d 00 19 08 09 00 1d 01 19 08 03 00 42 03 01 00"},
        };
        for (const Case &c : cases) {
            QByteArray rgce, extra;
            QString why;
            QVERIFY2(xlsCompileFormula(QString::fromLatin1(c.text), cx, &rgce, &extra, &why), c.text);
            QCOMPARE(QString::fromLatin1(rgce.toHex(' ')), QString::fromLatin1(c.bytes));
        }
    }

    // A name or formula for a reference that is gone is the token for it (a reference through the list of external sheets in a name), not an error value: the program the format is named for
    // gave #VALUE! for a name whose tokens were an error value, and a copy with such a name was refused as damaged.
    void aReferenceThatIsGoneIsNotAnErrorValueInANameOrAFormula()
    {
        XlsCompileContext cx;
        cx.sheetNames = {QStringLiteral("Sheet1")};
        cx.xti = [](int, int) { return 3; };
        QByteArray rgce, extra;
        QString why;
        QVERIFY(xlsCompileFormula(QStringLiteral("#REF!"), cx, &rgce, &extra, &why));
        QCOMPARE(QString::fromLatin1(rgce.toHex(' ')), QStringLiteral("2a 00 00 00 00"));
        cx.isName = true;
        QVERIFY(xlsCompileFormula(QStringLiteral("#REF!"), cx, &rgce, &extra, &why));
        QCOMPARE(QString::fromLatin1(rgce.toHex(' ')), QStringLiteral("3c 03 00 00 00 00 00"));
        Copies c;
        QVERIFY2(c.make(simple(row(1, num(QStringLiteral("A1"), 1)), QString(), QString(), QByteArray(), QStringLiteral("<definedName name=\"Gone\">#REF!</definedName>")), false), qPrintable(c.why));
    }

    // Sheets whose names are the same in their first 31 characters (all the old form keeps): the names written are different (a number in brackets ends the later ones, as the shortened names
    // go), the order is kept, and a formula that names each sheet reads the sheet it named.
    void sheetsWithTheSameFirstCharactersKeepDistinctNamesAndTheirFormulas()
    {
        const QString stem = QString(31, QLatin1Char('s'));
        const QStringList names = {stem + QStringLiteral("A"), stem + QStringLiteral("B"), stem + QStringLiteral("C"), QStringLiteral("Other"), stem.toUpper() + QStringLiteral("D")};
        QVector<QByteArray> sheets;
        for (int i = 0; i < names.size(); ++i) {
            QString rows = row(1, num(QStringLiteral("A1"), 100 + i));
            if (i == 3) rows = row(1, fnum(QStringLiteral("A1"), QStringLiteral("'%1'!A1+'%2'!A1*10+'%3'!A1*100").arg(names[0], names[1], names[2]), 100 + 10 * 101 + 100 * 102) + fnum(QStringLiteral("B1"), QStringLiteral("'%1'!A1").arg(names[4]), 104));
            sheets << worksheet(rows);
        }
        Copies c;
        QVERIFY2(c.make(buildXlsx(sheets, QByteArray(), QString(), QString(), QByteArray(), names)), qPrintable(c.why));
        QStringList written;
        QSet<QString> lower;
        for (const SheetEntry &e : c.xls.info().sheets) {
            written << e.name;
            QVERIFY2(!lower.contains(e.name.toLower()), qPrintable(written.join(QLatin1Char('|'))));
            lower.insert(e.name.toLower());
            QVERIFY(e.name.size() <= 31);
        }
        QCOMPARE(written.size(), 5);
        QCOMPARE(written[3], QStringLiteral("Other"));
        const Sheet other = c.sheet(c.xls, 3);
        QCOMPARE(val(c.xls, other, QStringLiteral("A1")), val(c.original, c.sheet(c.original, 3), QStringLiteral("A1")));
        QCOMPARE(val(c.xls, other, QStringLiteral("B1")), QStringLiteral("n:104"));
        // the formulas name the sheets as written, and each reads its own
        const QString f = formula(other, QStringLiteral("A1"));
        QVERIFY2(f.contains(written[0]) && f.contains(written[1]) && f.contains(written[2]), qPrintable(f + QStringLiteral(" / ") + written.join(QLatin1Char('|'))));
        QCOMPARE(formula(other, QStringLiteral("B1")).contains(written[4]), true);
        // and the .ods copy keeps the names whole
        QCOMPARE(c.ods.info().sheets.size(), 5);
    }

    // The general rule for a record of more than 8,224 bytes: it goes on in CONTINUE records, in pieces of 8,224 at most, and the bytes put together are the bytes given.
    void aRecordOfMoreThanTheMostIsContinuedNotCut()
    {
        for (const int size : {0, 1, 8224, 8225, 16448, 16449, 20000, 50000}) {
            QByteArray data(size, 0);
            for (int i = 0; i < size; ++i) data[i] = char(i * 7 + i / 251);
            QByteArray out;
            xlsPutRecord(&out, 0x0018, data);
            QByteArray joined;
            int records = 0, at = 0;
            while (at < out.size()) {
                const int id = quint8(out[at]) | (quint8(out[at + 1]) << 8), len = quint8(out[at + 2]) | (quint8(out[at + 3]) << 8);
                QCOMPARE(id, records == 0 ? 0x0018 : 0x003C);
                QVERIFY(len <= 8224);
                if (records > 0) QVERIFY(len > 0);
                joined += out.mid(at + 4, len);
                at += 4 + len;
                ++records;
            }
            QCOMPARE(joined, data);
            QCOMPARE(records, std::max(1, (size + 8223) / 8224));
        }
    }

    // A cell with no color of its own has none in the copy, in both forms: not the color the reader would make of nothing, which is opaque white (and would draw the text white).
    void aCellWithNoFontColorHasNoneInTheCopies()
    {
        Copies c;
        QVERIFY2(c.make(simple(row(1, str(QStringLiteral("A1"), QStringLiteral("plain")) + num(QStringLiteral("B1"), 1)))), qPrintable(c.why));
        const Sheet a = c.sheet(c.original, 0);
        for (const Workbook *wb : {&c.original, &c.xls, &c.ods}) {
            const Sheet b = c.sheet(*wb, 0);
            for (const char *ref : {"A1", "B1"}) {
                const std::optional<Cell> cell = at(b, QString::fromLatin1(ref));
                QVERIFY(cell);
                const FontSpec &font = wb->styles().font(wb->styles().format(cell->style).font);
                QVERIFY2(!font.color.isSet() || wb->styles().resolve(font.color, 0) != 0xFFFFFFFFu, qPrintable(QStringLiteral("the font color of %1 is %2").arg(QString::fromLatin1(ref)).arg(wb->styles().resolve(font.color, 0), 0, 16)));
                QCOMPARE(wb->styles().resolve(font.color, 0), c.original.styles().resolve(c.original.styles().font(c.original.styles().format(at(a, QString::fromLatin1(ref))->style).font).color, 0));
            }
        }
    }

    // The arguments of a function of the add-in set (XNPV, EDATE, and the rest) are written as references, as the real files write them (0x25 for a range, 0x24 for a cell): written as values, a
    // range gave #VALUE! in the program the format is named for, and every cell that depended on one, a data table's among them.
    void theArgumentsOfAnAddInFunctionAreReferences()
    {
        XlsCompileContext cx;
        cx.sheetNames = {QStringLiteral("Sheet1")};
        cx.xti = [](int, int) { return 0; };
        cx.addIn = [](const QString &, int *ixti, int *index) {
            *ixti = 0;
            *index = 1;
            return true;
        };
        QByteArray rgce, extra;
        QString why;
        QVERIFY(xlsCompileFormula(QStringLiteral("XNPV(0.1,A1:A3,B1:B3)"), cx, &rgce, &extra, &why));
        QCOMPARE(QString::fromLatin1(rgce.toHex(' ')), QStringLiteral("39 00 00 01 00 00 00 1f 9a 99 99 99 99 99 b9 3f 25 00 00 02 00 00 c0 00 c0 25 00 00 02 00 01 c0 01 c0 42 04 ff 00"));
        QVERIFY(xlsCompileFormula(QStringLiteral("EDATE(C3,2)"), cx, &rgce, &extra, &why));
        QCOMPARE(QString::fromLatin1(rgce.toHex(' ')), QStringLiteral("39 00 00 01 00 00 00 24 02 00 02 c0 1e 02 00 42 03 ff 00"));
    }

    // A formula that uses a name whose definition the old form cannot hold (a cell of another workbook, an error, a definition too long for a record) is written as its value: written as a
    // formula it would be worked out again by the program that opens the copy, to the error the name stands for (every cell that depends on it, a data table's among them, went wrong).
    void aFormulaThatUsesANameTheFormCannotHoldKeepsItsValue()
    {
        Copies c;
        const QString names = QStringLiteral("<definedName name=\"Outside\">[1]Other!$A$1</definedName><definedName name=\"Inside\">Sheet1!$A$1</definedName><definedName name=\"ViaOutside\">Outside*2</definedName>");
        const QByteArray x = simple(row(1, num(QStringLiteral("A1"), 5) + fnum(QStringLiteral("B1"), QStringLiteral("Outside*2"), 10) + fnum(QStringLiteral("C1"), QStringLiteral("Inside*2"), 10)
                                              + fnum(QStringLiteral("D1"), QStringLiteral("ViaOutside+1"), 11) + fnum(QStringLiteral("E1"), QStringLiteral("B1+C1"), 20)),
                                    QString(), QString(), QByteArray(), names);
        QVERIFY2(c.make(x, false), qPrintable(c.why));
        const Sheet b = c.sheet(c.xls, 0);
        QVERIFY(!b.cells.find(0, 1)->hasFormula());   // Outside*2
        QVERIFY(b.cells.find(0, 2)->hasFormula());    // Inside*2
        QVERIFY(!b.cells.find(0, 3)->hasFormula());   // ViaOutside+1
        QVERIFY(b.cells.find(0, 4)->hasFormula());    // B1+C1
        QCOMPARE(val(c.xls, b, QStringLiteral("B1")), QStringLiteral("n:10"));
        QCOMPARE(val(c.xls, b, QStringLiteral("D1")), QStringLiteral("n:11"));
    }

    void theFormulaCompilerRefusesWhatItCannotWrite()
    {
        XlsCompileContext cx;
        cx.sheetNames = {QStringLiteral("Sheet1")};
        cx.xti = [](int, int) { return 0; };
        QByteArray rgce, extra;
        QString why;
        QVERIFY(xlsCompileFormula(QStringLiteral("SUM(A1:B2)"), cx, &rgce, &extra, &why));
        QVERIFY(!xlsCompileFormula(QStringLiteral("SUM(A1:B2"), cx, &rgce, &extra, &why));
        QVERIFY(!xlsCompileFormula(QStringLiteral("NOSUCHFUNCTION(1)"), cx, &rgce, &extra, &why));
        QVERIFY(!xlsCompileFormula(QStringLiteral("A1+B65537"), cx, &rgce, &extra, &why));
        QVERIFY(!xlsCompileFormula(QStringLiteral("[1]Sheet1!A1"), cx, &rgce, &extra, &why));
        QVERIFY(!xlsCompileFormula(QString(QStringLiteral("(")).repeated(5000) + QStringLiteral("1") + QString(QStringLiteral(")")).repeated(5000), cx, &rgce, &extra, &why));
        QVERIFY(!xlsCompileFormula(QStringLiteral("1+") .repeated(6000) + QStringLiteral("1"), cx, &rgce, &extra, &why));
        QVERIFY(!xlsCompileFormula(QStringLiteral("LEN(\"") + QString(300, QLatin1Char('x')) + QStringLiteral("\")"), cx, &rgce, &extra, &why));
    }
};

JP_TEST_CLASS(SheetOldSaveTests)
#include "tst_sheet_oldsave.moc"
