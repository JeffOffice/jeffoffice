// Tests of the conditional formats of an OpenDocument spreadsheet: the formats of a sheet (calcext:conditional-formats) are read into the model the .xlsx reader fills (rules by priority, the
// look of the style a rule names as a differential format), written back as the standard's formats (.ods -> .ods), kept through the .xlsx form both ways, told when they cannot be held, and
// bounded when the file is hostile. Every document is built in memory by odshelpers.
#include "odshelpers.h"

#include "io/zip.h"
#include "sheet/foreignbook.h"
#include "sheet/ods.h"
#include "sheet/odsstyles.h"
#include "sheet/oldsave.h"
#include "sheet/xlsxsave.h"

namespace {

const char *kGood = "<style:style style:name=\"Good\" style:family=\"table-cell\"><style:table-cell-properties fo:background-color=\"#ccffcc\"/><style:text-properties fo:color=\"#006600\" fo:font-weight=\"bold\"/></style:style>"
                    "<style:style style:name=\"Bad\" style:family=\"table-cell\"><style:table-cell-properties fo:background-color=\"#ffcccc\"/><style:text-properties fo:font-style=\"italic\"/></style:style>";

QString cond(const QString &value, const QString &style = QStringLiteral("Good"), const QString &base = QStringLiteral("S.A1"))
{
    return QStringLiteral("<calcext:condition calcext:apply-style-name=\"%1\" calcext:value=\"%2\" calcext:base-cell-address=\"%3\"/>").arg(style, value.toHtmlEscaped().replace(QLatin1Char('"'), QLatin1String("&quot;")), base);
}

QString format(const QString &target, const QString &inner) { return QStringLiteral("<calcext:conditional-format calcext:target-range-address=\"%1\">%2</calcext:conditional-format>").arg(target, inner); }

QByteArray bookOf(const QString &formats, const QString &commonStyles = QString::fromLatin1(kGood))
{
    const QString rows = row(floatCell(1) + floatCell(5) + stringCell(QStringLiteral("a")) + floatCell(9)) + row(floatCell(2) + floatCell(6) + stringCell(QStringLiteral("ab")) + floatCell(7));
    return buildOds(contentXml(table(QStringLiteral("S"), columns(6) + QStringLiteral("<calcext:conditional-formats>") + formats + QStringLiteral("</calcext:conditional-formats>") + rows)), commonStyles);
}

bool openIt(const QByteArray &bytes, Workbook *wb, QString *why, const Limits &limits = Limits()) { return openBytes(bytes, QStringLiteral("cond.ods"), wb, why, limits); }

Sheet sheetOf(const Workbook &wb, int index = 0)
{
    Sheet s;
    wb.readSheet(index, &s);
    return s;
}

QString toldOf(const Workbook &wb)
{
    for (int i = 0; i < wb.info().sheets.size(); ++i) sheetOf(wb, i);
    return (wb.foreignBook()->skipped() + wb.foreignBook()->changed()).join(QLatin1Char('|'));
}

QString rangesOf(const CondRule &v)
{
    QStringList out;
    for (const CellRange &r : v.ranges) out << (r.cellCount() == 1 ? cellName(r.row1, r.col1) : cellName(r.row1, r.col1) + QLatin1Char(':') + cellName(r.row2, r.col2));
    return out.join(QLatin1Char(' '));
}

QByteArray odsOf(const Workbook &wb, CopyReport *report = nullptr, QString *why = nullptr)
{
    QByteArray ods;
    CopyReport local;
    QString message;
    if (!saveOds(wb, &ods, report ? report : &local, &message)) {
        if (why) *why = message;
        return QByteArray();
    }
    return ods;
}

QByteArray part(const QByteArray &zip, const QString &name)
{
    QMap<QString, QByteArray> parts;
    jp::readZip(zip, parts);
    return parts.value(name);
}

// One rule of each kind, each on a column of its own (and two entries that stop at each other on the last).
QString everyKind()
{
    QString f;
    const char *values[] = {">5", "<=2", "between(1,5)", "not-between(1,5)", "formula-is(MOD([.A1];2)=0)", "top-elements(3)", "bottom-percent(20)", "above-average", "below-equal-average", "duplicate", "unique",
                            "contains-text(\"a\")", "not-contains-text(\"a\")", "begins-with(\"a\")", "ends-with(\"a\")", "is-error", "is-no-error"};
    int i = 0;
    for (const char *v : values) {
        const QString col = QString(QChar('A' + i % 26));
        f += format(QStringLiteral("S.") + col + QStringLiteral("1:S.") + col + QStringLiteral("8"), cond(QString::fromLatin1(v), QStringLiteral("Good"), QStringLiteral("S.") + col + QStringLiteral("1")));
        ++i;
    }
    f += format(QStringLiteral("S.A1:S.A8"), QStringLiteral("<calcext:date-is calcext:date=\"this-week\" calcext:style=\"Good\"/>"));
    f += format(QStringLiteral("S.B1:S.B8"), QStringLiteral("<calcext:color-scale><calcext:color-scale-entry calcext:value=\"0\" calcext:type=\"minimum\" calcext:color=\"#ff0000\"/>"
                                                           "<calcext:color-scale-entry calcext:value=\"50\" calcext:type=\"percentile\" calcext:color=\"#ffff00\"/>"
                                                           "<calcext:color-scale-entry calcext:value=\"0\" calcext:type=\"maximum\" calcext:color=\"#00ff00\"/></calcext:color-scale>"));
    f += format(QStringLiteral("S.C1:S.C8"), QStringLiteral("<calcext:data-bar calcext:positive-color=\"#638ec6\" calcext:negative-color=\"#ff0000\" calcext:gradient=\"false\" calcext:axis-position=\"middle\" calcext:max-length=\"80\" calcext:min-length=\"5\">"
                                                           "<calcext:formatting-entry calcext:value=\"0\" calcext:type=\"minimum\"/><calcext:formatting-entry calcext:value=\"90\" calcext:type=\"percentile\"/></calcext:data-bar>"));
    f += format(QStringLiteral("S.D1:S.D8"), QStringLiteral("<calcext:icon-set calcext:icon-set-type=\"3TrafficLights1\"><calcext:formatting-entry calcext:value=\"0\" calcext:type=\"percent\"/>"
                                                           "<calcext:formatting-entry calcext:value=\"33\" calcext:type=\"percent\"/><calcext:formatting-entry calcext:value=\"67\" calcext:type=\"percent\"/></calcext:icon-set>"));
    f += format(QStringLiteral("S.E1:S.E8 S.G1"), cond(QStringLiteral(">5")) + cond(QStringLiteral("<2"), QStringLiteral("Bad")));
    return f;
}

} // namespace

class SheetOdsCondFormatTests : public QObject {
    Q_OBJECT

    static void compareRules(const Sheet &a, const Sheet &b)
    {
        QCOMPARE(b.conditionalFormats.size(), a.conditionalFormats.size());
        for (qsizetype i = 0; i < a.conditionalFormats.size(); ++i) {
            const CondRule &x = a.conditionalFormats[i], &y = b.conditionalFormats[i];
            QCOMPARE(int(y.type), int(x.type));
            QCOMPARE(int(y.op), int(x.op));
            QCOMPARE(y.stopIfTrue, x.stopIfTrue);
            QCOMPARE(y.formula1, x.formula1);
            QCOMPARE(y.formula2, x.formula2);
            QCOMPARE(y.text, x.text);
            QCOMPARE(y.rank, x.rank);
            QCOMPARE(y.percent, x.percent);
            QCOMPARE(y.bottom, x.bottom);
            QCOMPARE(y.above, x.above);
            QCOMPARE(y.equalAverage, x.equalAverage);
            QCOMPARE(y.timePeriod, x.timePeriod);
            QCOMPARE(y.iconSet, x.iconSet);
            QCOMPARE(y.values, x.values);
            QCOMPARE(y.colors.size(), x.colors.size());
            for (qsizetype c = 0; c < x.colors.size(); ++c) QCOMPARE(y.colors[c].rgb, x.colors[c].rgb);
            QCOMPARE(y.minLength, x.minLength);
            QCOMPARE(y.maxLength, x.maxLength);
            QCOMPARE(y.gradient, x.gradient);
            QCOMPARE(int(y.axis), int(x.axis));
            QCOMPARE(y.negativeColor.rgb, x.negativeColor.rgb);
            QCOMPARE(rangesOf(y), rangesOf(x));
        }
    }

private Q_SLOTS:
    // Every kind the model holds and the format says: read with its parameters, in the order of the file (the priority), on the ranges of its format.
    void everyKindIsRead()
    {
        Workbook wb;
        QString why;
        QVERIFY2(openIt(bookOf(everyKind()), &wb, &why), qPrintable(why));
        const Sheet s = sheetOf(wb);
        using T = CondRule::Type;
        const QVector<CondRule> &r = s.conditionalFormats;
        QVERIFY2(r.size() == 23, qPrintable(QStringLiteral("%1 rules; told: %2").arg(r.size()).arg(toldOf(wb))));
        QCOMPARE(int(r[0].type), int(T::CellIs));
        QCOMPARE(int(r[0].op), int(CondRule::Operator::GreaterThan));
        QCOMPARE(r[0].formula1, QStringLiteral("5"));
        QCOMPARE(int(r[1].op), int(CondRule::Operator::LessThanOrEqual));
        QCOMPARE(int(r[2].op), int(CondRule::Operator::Between));
        QCOMPARE(r[2].formula2, QStringLiteral("5"));
        QCOMPARE(int(r[3].op), int(CondRule::Operator::NotBetween));
        QCOMPARE(int(r[4].type), int(T::Expression));
        QCOMPARE(r[4].formula1, QStringLiteral("MOD(A1,2)=0"));
        QCOMPARE(int(r[5].type), int(T::Top10));
        QCOMPARE(r[5].rank, 3);
        QVERIFY(!r[5].bottom && !r[5].percent);
        QVERIFY(r[6].bottom && r[6].percent);
        QCOMPARE(r[6].rank, 20);
        QCOMPARE(int(r[7].type), int(T::AboveAverage));
        QVERIFY(r[7].above && !r[7].equalAverage);
        QVERIFY(!r[8].above && r[8].equalAverage);
        QCOMPARE(int(r[9].type), int(T::DuplicateValues));
        QCOMPARE(int(r[10].type), int(T::UniqueValues));
        QCOMPARE(int(r[11].type), int(T::ContainsText));
        QCOMPARE(r[11].text, QStringLiteral("a"));
        QCOMPARE(int(r[12].type), int(T::NotContainsText));
        QCOMPARE(int(r[13].type), int(T::BeginsWith));
        QCOMPARE(int(r[14].type), int(T::EndsWith));
        QCOMPARE(int(r[15].type), int(T::ContainsErrors));
        QCOMPARE(int(r[16].type), int(T::NotContainsErrors));
        QCOMPARE(int(r[17].type), int(T::TimePeriod));
        QCOMPARE(r[17].timePeriod, QStringLiteral("thisWeek"));
        QCOMPARE(int(r[18].type), int(T::ColorScale));
        QCOMPARE(r[18].values.size(), qsizetype(3));
        QCOMPARE(int(r[18].values[1].type), int(CondValue::Type::Percentile));
        QCOMPARE(r[18].colors[2].rgb, quint32(0x00ff00));
        QCOMPARE(int(r[19].type), int(T::DataBar));
        QVERIFY(!r[19].gradient);
        QCOMPARE(int(r[19].axis), int(CondRule::Axis::Middle));
        QCOMPARE(r[19].minLength, 5);
        QCOMPARE(r[19].maxLength, 80);
        QCOMPARE(r[19].negativeColor.rgb, quint32(0xff0000));
        QCOMPARE(int(r[20].type), int(T::IconSet));
        QCOMPARE(r[20].iconSet, QStringLiteral("3TrafficLights1"));
        QCOMPARE(r[20].values.size(), qsizetype(3));
        QCOMPARE(rangesOf(r[21]), QStringLiteral("E1:E8 G1"));
        for (qsizetype i = 0; i < r.size(); ++i) QCOMPARE(r[i].priority, int(i + 1));
        QVERIFY(toldOf(wb).isEmpty());
    }

    // The style a rule names is its look: a fill, a font color, bold, italic; the entries of one format stop at each other, a rule with its own format does not.
    void theLookAndTheOrderOfEntries()
    {
        Workbook wb;
        QString why;
        QVERIFY2(openIt(bookOf(everyKind()), &wb, &why), qPrintable(why));
        const Sheet s = sheetOf(wb);
        const CondRule &first = s.conditionalFormats[0], &entryA = s.conditionalFormats[21], &entryB = s.conditionalFormats[22];
        QVERIFY(first.dxf >= 0);
        const DifferentialFormat &good = wb.styles().dxfs[first.dxf];
        QVERIFY(good.hasFill);
        QCOMPARE(good.fill.fg.rgb, quint32(0xccffcc));
        QCOMPARE(good.fontColor.rgb, quint32(0x006600));
        QVERIFY(good.bold && *good.bold);
        QVERIFY(!good.italic);
        const DifferentialFormat &bad = wb.styles().dxfs[entryB.dxf];
        QVERIFY(bad.italic && *bad.italic);
        QVERIFY(entryA.stopIfTrue && entryB.stopIfTrue);
        QVERIFY(first.stopIfTrue);   // (a rule of the other program that has a format of its own stops too: the first look that is true is the only one)
        QVERIFY(!s.conditionalFormats[19].stopIfTrue);   // (a data bar does not)
        QCOMPARE(s.conditionalFormats[18].dxf, qint32(-1));   // (a color scale has no style)
    }

    // The references of a condition are counted from its base cell; the model counts them from the first cell of the first range.
    void referencesMoveFromTheBaseCell()
    {
        Workbook wb;
        QString why;
        QVERIFY2(openIt(bookOf(format(QStringLiteral("S.C3:S.C9"), cond(QStringLiteral("formula-is([.A1]>[.$B$1])"), QStringLiteral("Good"), QStringLiteral("S.A1")))), &wb, &why), qPrintable(why));
        const Sheet s = sheetOf(wb);
        QCOMPARE(s.conditionalFormats.size(), qsizetype(1));
        QCOMPARE(s.conditionalFormats[0].formula1, QStringLiteral("C3>$B$1"));
    }

    // What the model cannot hold is left out and counted, and the others are read; a sheet with nothing left out says nothing.
    void whatCannotBeHeldIsToldAndTheOthersAreRead()
    {
        Workbook wb;
        QString why;
        const QString formats = format(QStringLiteral("S.A1:S.A8"), cond(QStringLiteral("frobnicate(3)")) + cond(QStringLiteral(">5"), QStringLiteral("NoSuchStyle")) + cond(QStringLiteral(">7")))
                                + format(QStringLiteral("S.B1:S.B8"), QStringLiteral("<calcext:color-scale><calcext:color-scale-entry calcext:value=\"0\" calcext:type=\"minimum\" calcext:color=\"#ff0000\"/></calcext:color-scale>"))
                                + format(QStringLiteral("S.C1:S.C8"), QStringLiteral("<calcext:date-is calcext:date=\"last-year\" calcext:style=\"Good\"/>")) + format(QStringLiteral("nonsense"), cond(QStringLiteral(">1")));
        QVERIFY2(openIt(bookOf(formats), &wb, &why), qPrintable(why));
        const Sheet s = sheetOf(wb);
        QCOMPARE(s.conditionalFormats.size(), qsizetype(1));
        QCOMPARE(s.conditionalFormats[0].formula1, QStringLiteral("7"));
        QVERIFY2(toldOf(wb).contains(QLatin1String("conditional format rules this program cannot keep")), qPrintable(toldOf(wb)));
        Workbook plain;
        QVERIFY2(openIt(bookOf(format(QStringLiteral("S.A1:S.A8"), cond(QStringLiteral(">7")))), &plain, &why), qPrintable(why));
        QVERIFY(toldOf(plain).isEmpty());
    }

    // The older form (a map on a cell style) is not read: it is told, unless the file has the newer form too (the other program writes both).
    void theOlderFormIsToldUnlessTheNewerIsThere()
    {
        const QString maps = QStringLiteral("<style:style style:name=\"ce1\" style:family=\"table-cell\"><style:map style:condition=\"cell-content()&gt;5\" style:apply-style-name=\"Good\" style:base-cell-address=\"S.A1\"/></style:style>");
        Workbook old;
        QString why;
        QVERIFY2(openIt(buildOds(contentXml(table(QStringLiteral("S"), columns(2) + row(floatCell(7, QStringLiteral("table:style-name=\"ce1\""))), QString()), maps), QString::fromLatin1(kGood)), &old, &why), qPrintable(why));
        QVERIFY2(toldOf(old).contains(QLatin1String("conditional formats saved the older way")), qPrintable(toldOf(old)));
        QCOMPARE(sheetOf(old).conditionalFormats.size(), qsizetype(0));
        Workbook both;
        const QByteArray bytes = buildOds(contentXml(table(QStringLiteral("S"), columns(2) + QStringLiteral("<calcext:conditional-formats>") + format(QStringLiteral("S.A1:S.A8"), cond(QStringLiteral(">5"))) + QStringLiteral("</calcext:conditional-formats>")
                                                           + row(floatCell(7, QStringLiteral("table:style-name=\"ce1\"")))), maps), QString::fromLatin1(kGood));
        QVERIFY2(openIt(bytes, &both, &why), qPrintable(why));
        QVERIFY2(toldOf(both).isEmpty(), qPrintable(toldOf(both)));
        QCOMPARE(sheetOf(both).conditionalFormats.size(), qsizetype(1));
    }

    // .ods -> .ods: every rule comes back as it was; the copy's list of what it lost does not name conditional formatting.
    void aCopyAsOdsKeepsEveryRule()
    {
        Workbook wb;
        QString why;
        QVERIFY2(openIt(bookOf(everyKind()), &wb, &why), qPrintable(why));
        const Sheet before = sheetOf(wb);
        CopyReport report;
        const QByteArray ods = odsOf(wb, &report, &why);
        QVERIFY2(!ods.isEmpty(), qPrintable(why));
        QVERIFY2(!report.notKept.join(QLatin1Char('|')).contains(QLatin1String("conditional")), qPrintable(report.notKept.join(QLatin1Char('|'))));
        QVERIFY2(!report.notKept.join(QLatin1Char('|')).contains(QLatin1String("color scales")), qPrintable(report.notKept.join(QLatin1Char('|'))));
        Workbook again;
        QVERIFY2(openIt(ods, &again, &why), qPrintable(why));
        compareRules(before, sheetOf(again));
        QVERIFY(toldOf(again).isEmpty());
        const Sheet after = sheetOf(again);
        QCOMPARE(wb.styles().dxfs[before.conditionalFormats[0].dxf].fill.fg.rgb, again.styles().dxfs[after.conditionalFormats[0].dxf].fill.fg.rgb);
    }

    // .ods -> .xlsx -> reopened and .ods again: the .xlsx has its own conditionalFormatting and dxfs, and the rules are the same on the way back.
    void rulesSurviveThroughTheXlsxForm()
    {
        Workbook wb;
        QString why;
        QVERIFY2(openIt(bookOf(everyKind()), &wb, &why), qPrintable(why));
        const Sheet before = sheetOf(wb);
        QByteArray xlsx;
        QVERIFY2(saveXlsx(wb, SaveChanges(), &xlsx, &why), qPrintable(why));
        const QByteArray sheetXml = part(xlsx, QStringLiteral("xl/worksheets/sheet1.xml"));
        QCOMPARE(sheetXml.count("<cfRule "), int(before.conditionalFormats.size()));
        QVERIFY(sheetXml.indexOf("<conditionalFormatting") > sheetXml.indexOf("</sheetData>"));
        QVERIFY(part(xlsx, QStringLiteral("xl/styles.xml")).contains("<dxfs count=\"2\">"));
        jp::office::Package package;
        Workbook fromXlsx;
        QVERIFY2(package.readLazy(xlsx, &why) && fromXlsx.open(package, &why), qPrintable(why));
        const Sheet viaXlsx = sheetOf(fromXlsx);
        QCOMPARE(viaXlsx.conditionalFormats.size(), before.conditionalFormats.size());
        QCOMPARE(fromXlsx.styles().dxfs[viaXlsx.conditionalFormats[0].dxf].fill.fg.rgb, quint32(0xccffcc));
        const QByteArray ods = odsOf(fromXlsx, nullptr, &why);
        QVERIFY2(!ods.isEmpty(), qPrintable(why));
        Workbook viaOds;
        QVERIFY2(openIt(ods, &viaOds, &why), qPrintable(why));
        QCOMPARE(sheetOf(viaOds).conditionalFormats.size(), before.conditionalFormats.size());
    }

    // The look a rule applies keeps its border and its number format: both are read; the border is written back as the common style's border, and the number format, which a common
    // style cannot name here, is told in the copy.
    void aBorderAndANumberFormatInTheLookAreKept()
    {
        const QString fancy = QStringLiteral("<number:number-style style:name=\"N2\"><number:number number:decimal-places=\"2\" number:min-integer-digits=\"1\"/></number:number-style>"
                                             "<style:style style:name=\"Fancy\" style:family=\"table-cell\" style:data-style-name=\"N2\"><style:table-cell-properties fo:border=\"1.5pt solid #ff0000\" fo:background-color=\"#ffffcc\"/></style:style>");
        Workbook wb;
        QString why;
        QVERIFY2(openIt(bookOf(format(QStringLiteral("S.A1:S.A2"), cond(QStringLiteral(">5"), QStringLiteral("Fancy"))), fancy), &wb, &why), qPrintable(why));
        const Sheet s = sheetOf(wb);
        QCOMPARE(s.conditionalFormats.size(), qsizetype(1));
        const DifferentialFormat &look = wb.styles().dxfs[s.conditionalFormats[0].dxf];
        QVERIFY(look.hasBorder);
        QCOMPARE(look.border.left.style, BorderStyle::Medium);
        QCOMPARE(look.border.bottom.color.rgb, quint32(0xff0000));
        QVERIFY(look.numberFormat && *look.numberFormat == QLatin1String("0.00"));
        QVERIFY(toldOf(wb).isEmpty());
        CopyReport report;
        const QByteArray ods = odsOf(wb, &report, &why);
        QVERIFY2(!ods.isEmpty(), qPrintable(why));
        const QByteArray styles = part(ods, QStringLiteral("styles.xml"));
        QVERIFY2(styles.contains("fo:border-left=\"1.5pt solid #FF0000\""), styles.constData());
        const QString notKept = report.notKept.join(QLatin1Char('|'));
        QVERIFY2(notKept.contains(QLatin1String("number formats in the look of a conditional format")), qPrintable(notKept));
        QVERIFY2(!notKept.contains(QLatin1String("borders")), qPrintable(notKept));
        Workbook again;
        QVERIFY2(openIt(ods, &again, &why), qPrintable(why));
        const Sheet s2 = sheetOf(again);
        QVERIFY(again.styles().dxfs[s2.conditionalFormats[0].dxf].hasBorder);
        QVERIFY(again.styles().dxfs[s2.conditionalFormats[0].dxf].border == look.border);
    }

    // A copy of a file with no conditional formats has none in it and the styles part says none: nothing the file did not have.
    void aFileWithNoneWritesNone()
    {
        Workbook wb;
        QString why;
        QVERIFY2(openIt(buildOds(contentXml(table(QStringLiteral("S"), columns(2) + row(floatCell(7))))), &wb, &why), qPrintable(why));
        const QByteArray ods = odsOf(wb, nullptr, &why);
        QVERIFY2(!ods.isEmpty(), qPrintable(why));
        QVERIFY(!part(ods, QStringLiteral("content.xml")).contains("conditional-format"));
        QVERIFY(!part(ods, QStringLiteral("styles.xml")).contains("ConditionalStyle"));
        QByteArray xlsx;
        QVERIFY2(saveXlsx(wb, SaveChanges(), &xlsx, &why), qPrintable(why));
        QVERIFY(part(xlsx, QStringLiteral("xl/styles.xml")).contains("<dxfs count=\"0\"/>"));
        QVERIFY(!part(xlsx, QStringLiteral("xl/worksheets/sheet1.xml")).contains("conditionalFormatting"));
    }

    // A rule the form cannot say (a number of standard deviations) is named in the copy's list, and the other rules are written. (The .xlsx form has the rule: it is put in one here.)
    void whatTheFormCannotSayIsNamedInTheCopy()
    {
        Workbook wb;
        QString why;
        QVERIFY2(openIt(bookOf(format(QStringLiteral("S.A1:S.A8"), cond(QStringLiteral(">5"))) + format(QStringLiteral("S.B1:S.B8"), cond(QStringLiteral("above-average")))), &wb, &why), qPrintable(why));
        QByteArray xlsx;
        QVERIFY2(saveXlsx(wb, SaveChanges(), &xlsx, &why), qPrintable(why));
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(xlsx, parts));
        QByteArray &sheetXml = parts[QStringLiteral("xl/worksheets/sheet1.xml")];
        QVERIFY(sheetXml.contains("type=\"aboveAverage\""));
        sheetXml.replace("type=\"aboveAverage\"", "type=\"aboveAverage\" stdDev=\"2\"");
        jp::ZipWriter zip;
        for (auto it = parts.cbegin(); it != parts.cend(); ++it) zip.add(it.key(), it.value(), true);
        jp::office::Package package;
        Workbook fromXlsx;
        QVERIFY2(package.readLazy(zip.finish(), &why) && fromXlsx.open(package, &why), qPrintable(why));
        QCOMPARE(sheetOf(fromXlsx).conditionalFormats[1].stdDev, 2);
        CopyReport report;
        const QByteArray ods = odsOf(fromXlsx, &report, &why);
        QVERIFY2(!ods.isEmpty(), qPrintable(why));
        QVERIFY2(report.notKept.join(QLatin1Char('|')).contains(QLatin1String("standard deviations")), qPrintable(report.notKept.join(QLatin1Char('|'))));
        Workbook again;
        QVERIFY2(openIt(ods, &again, &why), qPrintable(why));
        QCOMPARE(sheetOf(again).conditionalFormats.size(), qsizetype(1));
    }

    // The ranges of one rule are at most the .xlsx reader's; the rest of the target is left out and told. The ranges of all the sheet's rules together are bounded by the limit.
    void rangesAreBounded()
    {
        QString target;
        for (int i = 0; i < int(kMaxCondRanges) + 20; ++i) target += QStringLiteral("S.A%1 ").arg(2 * i + 1);
        Workbook wb;
        QString why;
        QVERIFY2(openIt(bookOf(format(target, cond(QStringLiteral(">5")))), &wb, &why), qPrintable(why));
        Sheet s = sheetOf(wb);
        QCOMPARE(s.conditionalFormats.size(), qsizetype(1));
        QCOMPARE(s.conditionalFormats[0].ranges.size(), kMaxCondRanges);
        QVERIFY2(toldOf(wb).contains(QLatin1String("beyond the number a sheet can hold")), qPrintable(toldOf(wb)));
        // all the rules together
        QString many;
        for (int i = 0; i < 40; ++i) many += format(QStringLiteral("S.A%1:S.A%2 S.B%1"), cond(QStringLiteral(">5"))).arg(i + 1).arg(i + 2);
        Limits limits;
        limits.condRanges = 30;
        Workbook capped;
        QVERIFY2(openIt(bookOf(many), &capped, &why, limits), qPrintable(why));
        s = sheetOf(capped);
        QCOMPARE(s.conditionalFormats.size(), qsizetype(15));
        QVERIFY2(toldOf(capped).contains(QLatin1String("conditional formats beyond the number a sheet can hold")), qPrintable(toldOf(capped)));
    }

    // More rules than a sheet keeps: exactly that many are kept and the rest are told; a condition longer than any formula is left out, not read.
    void ruleCountAndLengthAreBounded()
    {
        QString many;
        const QString one = format(QStringLiteral("S.A1"), cond(QStringLiteral(">5")));
        many.reserve(int(kMaxCondRules + 3) * one.size());
        for (qsizetype i = 0; i < kMaxCondRules + 3; ++i) many += one;
        Workbook wb;
        QString why;
        QVERIFY2(openIt(bookOf(many), &wb, &why), qPrintable(why));
        QCOMPARE(sheetOf(wb).conditionalFormats.size(), kMaxCondRules);
        QVERIFY2(toldOf(wb).contains(QLatin1String("conditional formats beyond the number a sheet can hold")), qPrintable(toldOf(wb)));
        Limits limits;
        const QString longValue = QStringLiteral("formula-is(") + QString(int(2 * limits.formulaChars + 2000), QLatin1Char('1')) + QLatin1Char(')');
        Workbook longRule;
        QVERIFY2(openIt(bookOf(format(QStringLiteral("S.A1"), cond(longValue)) + format(QStringLiteral("S.B1"), cond(QStringLiteral(">1")))), &longRule, &why), qPrintable(why));
        QCOMPARE(sheetOf(longRule).conditionalFormats.size(), qsizetype(1));
        QVERIFY2(toldOf(longRule).contains(QLatin1String("conditional format rules this program cannot keep")), qPrintable(toldOf(longRule)));
    }

    // The other program names a style in its conditional formats by the name a person sees, and stores it with the characters a name cannot hold written as their codes
    // ("ConditionalStyle_5f_1" for "ConditionalStyle_1"): the rule finds its style whatever the characters, and the older ways of naming it too.
    void aStyleNamedWithEscapedCharactersIsFound()
    {
        struct One {
            QString stored, display, reference;
        };
        const QString green = QStringLiteral("Gr") + QChar(0xFC) + QStringLiteral("n ") + QChar(0x2713);
        const QList<One> cases = {
            {QStringLiteral("ConditionalStyle_5f_1"), QStringLiteral("ConditionalStyle_1"), QStringLiteral("ConditionalStyle_1")},                  // an underscore
            {QStringLiteral("Big_20_total"), QStringLiteral("Big total"), QStringLiteral("Big total")},                                              // a space
            {QStringLiteral("Gr") + QChar(0xFC) + QStringLiteral("n_20__2713_"), green, green},                                                       // a letter that is not ASCII, a sign that no name may hold
            {QStringLiteral("Cell_9"), QString(), QStringLiteral("Cell_5f_9")},                                                                      // written the escaped way, stored plain
            {QStringLiteral("Cell_5f_9"), QString(), QStringLiteral("Cell_9")},                                                                      // written plain, stored the escaped way
            {QStringLiteral("Plain"), QString(), QStringLiteral("Plain")},
        };
        for (const One &c : cases) {
            const QString styles = QStringLiteral("<style:style style:name=\"%1\"%2 style:family=\"table-cell\"><style:table-cell-properties fo:background-color=\"#ccffcc\"/></style:style>")
                                       .arg(c.stored.toHtmlEscaped(), c.display.isEmpty() ? QString() : QStringLiteral(" style:display-name=\"%1\"").arg(c.display.toHtmlEscaped()));
            Workbook wb;
            QString why;
            QVERIFY2(openIt(bookOf(format(QStringLiteral("S.A1:S.A8"), cond(QStringLiteral(">5"), c.reference) + QStringLiteral("<calcext:date-is calcext:date=\"today\" calcext:style=\"%1\"/>").arg(c.reference.toHtmlEscaped())), styles), &wb, &why), qPrintable(why));
            const Sheet s = sheetOf(wb);
            QVERIFY2(s.conditionalFormats.size() == 2, qPrintable(QStringLiteral("%1: %2 rules; told: %3").arg(c.reference).arg(s.conditionalFormats.size()).arg(toldOf(wb))));
            QVERIFY2(s.conditionalFormats[0].dxf >= 0 && wb.styles().dxfs[s.conditionalFormats[0].dxf].fill.fg.rgb == 0xccffcc, qPrintable(c.reference));
            QVERIFY2(s.conditionalFormats[1].dxf == s.conditionalFormats[0].dxf, qPrintable(c.reference));
            QVERIFY2(toldOf(wb).isEmpty(), qPrintable(toldOf(wb)));
        }
        // a name that no style has is still told
        Workbook missing;
        QString why;
        QVERIFY2(openIt(bookOf(format(QStringLiteral("S.A1:S.A8"), cond(QStringLiteral(">5"), QStringLiteral("No_5f_Such_1")))), &missing, &why), qPrintable(why));
        QCOMPARE(sheetOf(missing).conditionalFormats.size(), qsizetype(0));
        QVERIFY(!toldOf(missing).isEmpty());
    }

    // The two functions that write and read the form of a name: every underscore, space, and sign no name may hold is its code between underscores; a letter of any alphabet stays.
    void styleNamesAreEscapedBothWays()
    {
        using jp::office::sheet::ods::decodeStyleName;
        using jp::office::sheet::ods::encodeStyleName;
        QCOMPARE(encodeStyleName(QStringLiteral("ConditionalStyle_1")), QStringLiteral("ConditionalStyle_5f_1"));
        QCOMPARE(encodeStyleName(QStringLiteral("Big total")), QStringLiteral("Big_20_total"));
        QCOMPARE(encodeStyleName(QStringLiteral("9 lives")), QStringLiteral("_39__20_lives"));
        QCOMPARE(encodeStyleName(QStringLiteral("a-b.c")), QStringLiteral("a-b.c"));
        const QString odd = QStringLiteral("Gr") + QChar(0xFC) + QStringLiteral("n ") + QChar(0x2713) + QStringLiteral(" 100% (a_b)");
        QCOMPARE(decodeStyleName(encodeStyleName(odd)), odd);
        QCOMPARE(decodeStyleName(QStringLiteral("a_5f_b")), QStringLiteral("a_b"));
        QCOMPARE(decodeStyleName(QStringLiteral("a_b_c")), QStringLiteral("a_b_c"));      // (not a code)
        QCOMPARE(decodeStyleName(QStringLiteral("a_zz_b")), QStringLiteral("a_zz_b"));
        QCOMPARE(decodeStyleName(QStringLiteral("a_5f")), QStringLiteral("a_5f"));
        QCOMPARE(decodeStyleName(QStringLiteral("a__b")), QStringLiteral("a__b"));
    }

    // Our own copy names the common style the way the other program does (stored with the escape, shown and named in the formats by the name a person sees), and reads back.
    void aCopyNamesItsStylesTheStandardWay()
    {
        Workbook wb;
        QString why;
        QVERIFY2(openIt(bookOf(format(QStringLiteral("S.A1:S.A8"), cond(QStringLiteral(">5")))), &wb, &why), qPrintable(why));
        const QByteArray ods = odsOf(wb, nullptr, &why);
        QVERIFY2(!ods.isEmpty(), qPrintable(why));
        const QByteArray styles = part(ods, QStringLiteral("styles.xml"));
        QVERIFY2(styles.contains("style:name=\"ConditionalStyle_5f_1\" style:display-name=\"ConditionalStyle_1\""), styles.constData());
        QVERIFY(part(ods, QStringLiteral("content.xml")).contains("calcext:apply-style-name=\"ConditionalStyle_1\""));
        Workbook again;
        QVERIFY2(openIt(ods, &again, &why), qPrintable(why));
        QCOMPARE(sheetOf(again).conditionalFormats.size(), qsizetype(1));
        QVERIFY(sheetOf(again).conditionalFormats[0].dxf >= 0);
        QVERIFY(toldOf(again).isEmpty());
    }

    // Rules of different formats that share cells: the first look that is true is the only one (as the other program draws them), so each rule with a style stops the next; a data bar does not.
    void formatsThatShareCellsStopAtEachOther()
    {
        Workbook wb;
        QString why;
        QVERIFY2(openIt(bookOf(format(QStringLiteral("S.A1:S.A8"), cond(QStringLiteral(">5"))) + format(QStringLiteral("S.A1:S.A8"), cond(QStringLiteral(">2"), QStringLiteral("Bad")))
                               + format(QStringLiteral("S.A1:S.A8"), QStringLiteral("<calcext:data-bar calcext:positive-color=\"#638ec6\"><calcext:formatting-entry calcext:value=\"0\" calcext:type=\"minimum\"/><calcext:formatting-entry calcext:value=\"0\" calcext:type=\"maximum\"/></calcext:data-bar>"))),
                       &wb, &why), qPrintable(why));
        const Sheet s = sheetOf(wb);
        QCOMPARE(s.conditionalFormats.size(), qsizetype(3));
        QVERIFY(s.conditionalFormats[0].stopIfTrue && s.conditionalFormats[1].stopIfTrue && !s.conditionalFormats[2].stopIfTrue);
        QByteArray xlsx;
        QVERIFY2(saveXlsx(wb, SaveChanges(), &xlsx, &why), qPrintable(why));
        QCOMPARE(part(xlsx, QStringLiteral("xl/worksheets/sheet1.xml")).count("stopIfTrue=\"1\""), 2);
    }

    // More entries than a sheet keeps in ONE format: the rest are told, not dropped without a word.
    void entriesPastTheMostInOneFormatAreTold()
    {
        QString entries;
        const QString one = cond(QStringLiteral(">5"));
        entries.reserve(int(kMaxCondRules + 10) * one.size());
        for (qsizetype i = 0; i < kMaxCondRules + 10; ++i) entries += one;
        Workbook wb;
        QString why;
        QVERIFY2(openIt(bookOf(format(QStringLiteral("S.A1"), entries)), &wb, &why), qPrintable(why));
        QCOMPARE(sheetOf(wb).conditionalFormats.size(), kMaxCondRules);
        QVERIFY2(toldOf(wb).contains(QLatin1String("conditional formats beyond the number a sheet can hold")), qPrintable(toldOf(wb)));
    }

    // The most a sheet keeps is one limit for the entries of all its formats together: a format that nearly fills it and a second with a few more.
    void entriesOfAllTheFormatsTogetherAreBounded()
    {
        QString entries;
        const QString one = cond(QStringLiteral(">5"));
        entries.reserve(int(kMaxCondRules) * one.size());
        for (qsizetype i = 0; i < kMaxCondRules - 1; ++i) entries += one;
        Workbook wb;
        QString why;
        QVERIFY2(openIt(bookOf(format(QStringLiteral("S.A1"), entries) + format(QStringLiteral("S.B1"), cond(QStringLiteral(">1")) + cond(QStringLiteral(">2")) + cond(QStringLiteral(">3")) + cond(QStringLiteral(">4")) + cond(QStringLiteral(">6")))), &wb, &why), qPrintable(why));
        const Sheet s = sheetOf(wb);
        QCOMPARE(s.conditionalFormats.size(), kMaxCondRules);
        QCOMPARE(s.conditionalFormats.last().formula1, QStringLiteral("1"));
        QVERIFY2(toldOf(wb).contains(QLatin1String("conditional formats beyond the number a sheet can hold")), qPrintable(toldOf(wb)));
    }

    // The ranges of a format count once for each rule that has them (each is written with them): a format of a thousand ranges and thousands of entries is a few of them, told, and
    // what is saved from it stays small.
    void rangesAndEntriesAreOneTotal()
    {
        QString target, entries;
        for (int i = 0; i < int(kMaxCondRanges); ++i) target += QStringLiteral("S.A%1 ").arg(2 * i + 1);
        for (int i = 0; i < 3000; ++i) entries += cond(QStringLiteral(">5"));
        const QByteArray file = bookOf(format(target, entries));
        QVERIFY2(file.size() < 100000, qPrintable(QString::number(file.size())));
        Workbook wb;
        QString why;
        QVERIFY2(openIt(file, &wb, &why), qPrintable(why));
        const Sheet s = sheetOf(wb);
        Limits limits;
        QCOMPARE(s.conditionalFormats.size(), qsizetype(limits.condRanges / kMaxCondRanges));
        QVERIFY2(toldOf(wb).contains(QLatin1String("conditional formats beyond the number a sheet can hold")), qPrintable(toldOf(wb)));
        QByteArray xlsx;
        QVERIFY2(saveXlsx(wb, SaveChanges(), &xlsx, &why), qPrintable(why));
        QVERIFY2(part(xlsx, QStringLiteral("xl/worksheets/sheet1.xml")).size() < 2000000, qPrintable(QString::number(part(xlsx, QStringLiteral("xl/worksheets/sheet1.xml")).size())));
        const QByteArray ods = odsOf(wb, nullptr, &why);
        QVERIFY2(!ods.isEmpty() && part(ods, QStringLiteral("content.xml")).size() < 2000000, qPrintable(why));
    }

    // A piece of a target that is no range is told, though the other pieces are read.
    void aPieceOfATargetThatIsNoRangeIsTold()
    {
        Workbook wb;
        QString why;
        QVERIFY2(openIt(bookOf(format(QStringLiteral("S.B1:S.B6 ZZZZ99 S.C1"), cond(QStringLiteral(">5")))), &wb, &why), qPrintable(why));
        QCOMPARE(rangesOf(sheetOf(wb).conditionalFormats[0]), QStringLiteral("B1:B6 C1"));
        QVERIFY2(toldOf(wb).contains(QLatin1String("conditional format rules this program cannot keep")), qPrintable(toldOf(wb)));
    }

    // A rule on a whole column: from an .ods file it is kept and written as it was; a rule an .xlsx file has on whole columns has no cells the model names, and the copy says so.
    void wholeColumnsAreKeptOrTold()
    {
        Workbook wb;
        QString why;
        QVERIFY2(openIt(bookOf(format(QStringLiteral("S.D1:S.D1048576"), cond(QStringLiteral(">5")))), &wb, &why), qPrintable(why));
        CopyReport report;
        const QByteArray ods = odsOf(wb, &report, &why);
        QVERIFY2(!ods.isEmpty(), qPrintable(why));
        QVERIFY(!report.notKept.join(QLatin1Char('|')).contains(QLatin1String("whole columns")));
        QVERIFY(part(ods, QStringLiteral("content.xml")).contains("calcext:target-range-address=\"S.D1:S.D1048576\""));
        QByteArray xlsx;
        QVERIFY2(saveXlsx(wb, SaveChanges(), &xlsx, &why), qPrintable(why));
        QMap<QString, QByteArray> parts;
        QVERIFY(jp::readZip(xlsx, parts));
        QByteArray &sheetXml = parts[QStringLiteral("xl/worksheets/sheet1.xml")];
        QVERIFY2(sheetXml.contains("sqref=\"D1:D1048576\""), sheetXml.constData());
        sheetXml.replace("sqref=\"D1:D1048576\"", "sqref=\"D:D\"");
        jp::ZipWriter zip;
        for (auto it = parts.cbegin(); it != parts.cend(); ++it) zip.add(it.key(), it.value(), true);
        jp::office::Package package;
        Workbook fromXlsx;
        QVERIFY2(package.readLazy(zip.finish(), &why) && fromXlsx.open(package, &why), qPrintable(why));
        QCOMPARE(sheetOf(fromXlsx).conditionalFormats.size(), qsizetype(1));
        CopyReport report2;
        const QByteArray ods2 = odsOf(fromXlsx, &report2, &why);
        QVERIFY2(!ods2.isEmpty(), qPrintable(why));
        QVERIFY2(report2.notKept.join(QLatin1Char('|')).contains(QLatin1String("conditional formats set on whole columns or whole rows")), qPrintable(report2.notKept.join(QLatin1Char('|'))));
    }

    // A document with no conditional formats is not searched for the styles they name (the search reads the whole content): counted by the bytes read.
    void theContentIsSearchedForStylesOnlyWhenThereAreFormats()
    {
        Workbook none;
        QString why;
        const QString maps = QStringLiteral("<style:style style:name=\"ce1\" style:family=\"table-cell\"><style:map style:condition=\"cell-content()&gt;5\" style:apply-style-name=\"Good\" style:base-cell-address=\"S.A1\"/></style:style>");
        QVERIFY2(openIt(buildOds(contentXml(table(QStringLiteral("S"), columns(2) + row(floatCell(7, QStringLiteral("table:style-name=\"ce1\""))), QString()), maps), QString::fromLatin1(kGood)), &none, &why), qPrintable(why));
        QCOMPARE(dynamic_cast<const OdsBook *>(none.foreignBook())->styleScanBytes(), qint64(0));
        Workbook some;
        QVERIFY2(openIt(bookOf(format(QStringLiteral("S.A1:S.A8"), cond(QStringLiteral(">5")))), &some, &why), qPrintable(why));
        QVERIFY(dynamic_cast<const OdsBook *>(some.foreignBook())->styleScanBytes() > 0);
    }
};

JP_TEST_CLASS(SheetOdsCondFormatTests)
#include "tst_sheet_odscondfmt.moc"
