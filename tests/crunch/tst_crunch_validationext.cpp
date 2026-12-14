// Tests of the rules for what may be entered that a file keeps in its 2010 extension list (a list that reads cells of another sheet): they are opened, changed, removed, applied to more cells, moved with
// the rows, and written back in the form the file needs, all through the window's own open and save.
#include "app/crunchwindow.h"
#include "sheetedit/editsession.h"
#include "crunchbooks.h"
#include "crunchwindowhelpers.h"
#include "editwindow.h"
#include "findbooks.h"
#include "app/theme.h"
#include "io/zip.h"

#include <QApplication>
#include <QDialog>
#include <QFile>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QScopeGuard>
#include <QSignalSpy>
#include <QTimer>
#include <QUndoStack>

#include "../testrunner.h"

using namespace jp;
using namespace crunchtest;
using namespace jp::office::sheet;

namespace {

bool saveNow(EditWindow &e)
{
    if (!e.settle()) return false;
    QSignalSpy saved(&e.win.w, &CrunchWindow::saved);
    if (!e.win.w.save()) return false;
    return (!saved.isEmpty() || saved.wait(20000)) && saved.last().value(1).toBool();
}

QByteArray firstSheetOf(const QString &path)
{
    QMap<QString, QByteArray> parts;
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly)) return QByteArray();
    jp::readZip(f.readAll(), parts);
    return parts.value(QStringLiteral("xl/worksheets/sheet1.xml"));
}

// The extension entry of the rules, whole.
QByteArray extensionEntryOf(const QByteArray &sheet)
{
    const qsizetype at = sheet.indexOf("<x14:dataValidations");
    if (at < 0) return QByteArray();
    const qsizetype start = sheet.lastIndexOf("<ext ", at), end = sheet.indexOf("</ext>", at);
    return start < 0 || end < 0 ? QByteArray() : sheet.mid(start, end + 6 - start);
}

const QString kList = QStringLiteral("Sheet2!$A$1:$A$3");

// The standard element holds B2; the extension list holds D2 (a list that reads the second sheet). A second extension rule covers F2:F3 and carries a message and an attribute the program does not keep.
QString rulesXml()
{
    return QStringLiteral(
        "<dataValidations count=\"1\"><dataValidation type=\"whole\" sqref=\"B2\" showErrorMessage=\"1\"><formula1>1</formula1><formula2>9</formula2></dataValidation></dataValidations>"
        "<extLst><ext uri=\"{CCE6A557-97BC-4b89-ADB6-D9C93CAAB3DF}\" xmlns:x14=\"http://schemas.microsoft.com/office/spreadsheetml/2009/9/main\">"
        "<x14:dataValidations xmlns:xm=\"http://schemas.microsoft.com/office/excel/2006/main\" count=\"2\">"
        "<x14:dataValidation type=\"list\" allowBlank=\"1\" showErrorMessage=\"1\" imeMode=\"hiragana\"><x14:formula1><xm:f>Sheet2!$A$1:$A$3</xm:f></x14:formula1><xm:sqref>D2</xm:sqref></x14:dataValidation>"
        "<x14:dataValidation type=\"list\" showInputMessage=\"1\" promptTitle=\"Name\" prompt=\"Pick one.\"><x14:formula1><xm:f>Sheet2!$A$1:$A$3</xm:f></x14:formula1><xm:sqref>F2:F3</xm:sqref></x14:dataValidation>"
        "</x14:dataValidations></ext></extLst>");
}

QByteArray book(const QString &after = rulesXml())
{
    return buildXlsx({worksheet(rowsOfSpecs({"A1=x", "B2=5", "D2=ann"}), after), worksheet(rowsOfSpecs({"A1=ann", "A2=bob", "A3=cy"}))}, QByteArray(), QString(), QString(), findStyles());
}

const Validation *ruleAt(EditWindow &e, const QString &ref)
{
    quint32 r = 0, c = 0;
    parseCellRef(ref, &r, &c);
    return e.win.w.session()->calculation()->validationAt(0, r, c);
}

bool reopen(EditWindow &again, const QString &path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) && again.open(f.readAll(), QStringLiteral("again.xlsx")) && again.settle();
}


// Rules the way another program's writer puts them: all three in the standard element, two of them reading another sheet (the second sheet's cells), with its spelled-out attributes.
QString standardOnlyRulesXml()
{
    return QStringLiteral(
        "<dataValidations count=\"3\">"
        "<dataValidation allowBlank=\"false\" errorStyle=\"stop\" operator=\"between\" showErrorMessage=\"true\" sqref=\"B2\" type=\"whole\"><formula1>1</formula1><formula2>9</formula2></dataValidation>"
        "<dataValidation allowBlank=\"true\" error=\"Pick\" errorStyle=\"stop\" errorTitle=\"Name\" operator=\"between\" showErrorMessage=\"true\" sqref=\"D2\" type=\"list\"><formula1>Sheet2!$A$1:$A$3</formula1><formula2>0</formula2></dataValidation>"
        "<dataValidation errorStyle=\"stop\" operator=\"between\" showErrorMessage=\"false\" sqref=\"F2:F3\" type=\"list\"><formula1>Sheet2!$A$1:$A$3</formula1><formula2>0</formula2></dataValidation>"
        "</dataValidations>");
}

// Every rule of the sheet, as "formula1@first cell", in file order, for a window and for what is read again from the saved file.
QStringList rulesOf(EditWindow &e)
{
    QStringList out;
    for (const Validation &v : e.win.w.session()->validationsOf(0)) out << v.formula1 + QLatin1Char('@') + rangeName(v.ranges.first());
    out.sort();
    return out;
}

} // namespace

class CrunchValidationExtTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    // A file that keeps rules reading another sheet in the standard list (as other programs write it) loses none of them when another rule is changed, taken out, or added, or when one of them is changed.
    void ruleInTheStandardListThatReadsAnotherSheetSurvivesEditsToOthers()
    {
        for (int what = 0; what < 4; ++what) {
            EditWindow e;
            QVERIFY(e.open(book(standardOnlyRulesXml())));
            QVERIFY(e.settle());
            crunch::EditSession *s = e.win.w.session();
            QVector<Validation> rules = s->validationsOf(0);
            QCOMPARE(int(rules.size()), 3);
            QVERIFY(!rules[1].inExtension);
            QStringList want = rulesOf(e);
            if (what == 0) {   // another rule changed
                for (Validation &v : rules)
                    if (v.type == Validation::Type::Whole) v.formula2 = QStringLiteral("8");
            } else if (what == 1) {   // another rule taken out
                rules.removeAt(0);
                want.removeAll(QStringLiteral("1@B2"));
            } else if (what == 2) {   // a rule added
                Validation v;
                v.type = Validation::Type::Whole;
                v.showError = true;
                v.formula1 = QStringLiteral("2");
                v.formula2 = QStringLiteral("3");
                v.ranges.push_back(rangeOf(QStringLiteral("H1")));
                rules.push_back(v);
                want << QStringLiteral("2@H1");
                want.sort();
            } else {   // a rule that reads another sheet changed itself
                for (Validation &v : rules)
                    if (v.ranges.first().col1 == 3) v.error = QStringLiteral("Pick again");
            }
            QVERIFY(s->setValidations(0, rules, QStringLiteral("rule")).ok);
            QVERIFY(saveNow(e));
            const QByteArray sheet = firstSheetOf(e.path);
            QCOMPARE(sheet.count("Sheet2!$A$1:$A$3"), 2);
            EditWindow again;
            QVERIFY(reopen(again, e.path));
            QCOMPARE(rulesOf(again), want);
            QVERIFY(ruleAt(again, QStringLiteral("D2")));
            QVERIFY(ruleAt(again, QStringLiteral("F3")));
            if (what == 3) QCOMPARE(ruleAt(again, QStringLiteral("D2"))->error, QStringLiteral("Pick again"));
        }
    }

    // The same, with extension rules in the file as well: the rule of the standard list that reads another sheet is not lost either.
    void aStandardRuleThatReadsAnotherSheetSurvivesNextToExtensionRules()
    {
        QString xml = rulesXml();
        xml.replace(QStringLiteral("<dataValidations count=\"1\">"), QStringLiteral("<dataValidations count=\"2\">"));
        xml.replace(QStringLiteral("</dataValidation></dataValidations>"),
                    QStringLiteral("</dataValidation><dataValidation type=\"list\" sqref=\"H1\"><formula1>Sheet2!$A$1:$A$3</formula1></dataValidation></dataValidations>"));
        EditWindow e;
        QVERIFY(e.open(book(xml)));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        QCOMPARE(int(s->validationsOf(0).size()), 4);
        QVector<Validation> rules = s->validationsOf(0);
        for (Validation &v : rules)
            if (v.type == Validation::Type::Whole) v.formula2 = QStringLiteral("8");
        QVERIFY(s->setValidations(0, rules, QStringLiteral("rule")).ok);
        QVERIFY(saveNow(e));
        EditWindow again;
        QVERIFY(reopen(again, e.path));
        QCOMPARE(int(again.win.w.session()->validationsOf(0).size()), 4);
        QVERIFY(ruleAt(again, QStringLiteral("H1")));
        QVERIFY(ruleAt(again, QStringLiteral("D2")));
        QVERIFY(ruleAt(again, QStringLiteral("F2")));
    }

    // A sheet whose elements have a prefix cannot have its rules rewritten: a change to rules in the extension list (or to ones that need it) is refused with a sentence, and the rules are left as the file has them.
    void aSheetWithPrefixedElementsRefusesAChangeToItsExtensionRulesAndSaysSo()
    {
        const QByteArray sheet =
            "<?xml version=\"1.0\" encoding=\"UTF-8\" standalone=\"yes\"?><x:worksheet xmlns:x=\"http://schemas.openxmlformats.org/spreadsheetml/2006/main\"><x:sheetData>"
            "<x:row r=\"1\"><x:c r=\"A1\" t=\"inlineStr\"><x:is><x:t>x</x:t></x:is></x:c></x:row><x:row r=\"2\"><x:c r=\"D2\" t=\"inlineStr\"><x:is><x:t>ann</x:t></x:is></x:c></x:row></x:sheetData>"
            "<x:extLst><x:ext uri=\"{CCE6A557-97BC-4b89-ADB6-D9C93CAAB3DF}\" xmlns:x14=\"http://schemas.microsoft.com/office/spreadsheetml/2009/9/main\">"
            "<x14:dataValidations xmlns:xm=\"http://schemas.microsoft.com/office/excel/2006/main\" count=\"1\"><x14:dataValidation type=\"list\" showErrorMessage=\"1\" error=\"Old\">"
            "<x14:formula1><xm:f>Sheet2!$A$1:$A$3</xm:f></x14:formula1><xm:sqref>D2</xm:sqref></x14:dataValidation></x14:dataValidations></x:ext></x:extLst></x:worksheet>";
        EditWindow e;
        QVERIFY(e.open(buildXlsx({sheet, worksheet(rowsOfSpecs({"A1=ann", "A2=bob", "A3=cy"}))}, QByteArray(), QString(), QString(), findStyles())));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        QVector<Validation> rules = s->validationsOf(0);
        QCOMPARE(int(rules.size()), 1);
        // a change to the rule in the extension
        rules[0].error = QStringLiteral("Edited");
        const crunch::EditSession::Outcome changed = s->setValidations(0, rules, QStringLiteral("rule"));
        QVERIFY(!changed.ok);
        QCOMPARE(changed.problem, QStringLiteral("Some of this sheet's rules for what may be entered are stored in a part that JeffCrunch can't change (a list that reads cells of another sheet, for example), so it leaves the rules as they are."));
        QCOMPARE(s->validationsOf(0).first().error, QStringLiteral("Old"));
        // a new rule that reads another sheet
        rules = s->validationsOf(0);
        Validation n;
        n.type = Validation::Type::List;
        n.showError = true;
        n.formula1 = QStringLiteral("Sheet2!$A$1:$A$2");
        n.ranges.push_back(rangeOf(QStringLiteral("H1")));
        rules.push_back(n);
        QVERIFY(!s->setValidations(0, rules, QStringLiteral("rule")).ok);
        QCOMPARE(int(s->validationsOf(0).size()), 1);
        QVERIFY(!e.win.w.isModified());
    }

    // A sheet that opened whole can have its rules changed: the limit of a change is what a file's sheet is read with (20,000 rules), not a smaller one; one more is refused with the sentence that says the number.
    void aSheetWithMoreThanFiveThousandRulesCanBeChanged()
    {
        QString xml = QStringLiteral("<dataValidations count=\"6000\">");
        for (int i = 0; i < 6000; ++i)
            xml += QStringLiteral("<dataValidation type=\"whole\" sqref=\"K%1\"><formula1>1</formula1><formula2>9</formula2></dataValidation>").arg(i + 1);
        xml += QStringLiteral("</dataValidations>");
        EditWindow e;
        QVERIFY(e.open(book(xml)));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        QVector<Validation> rules = s->validationsOf(0);
        QCOMPARE(int(rules.size()), 6000);
        rules[0].formula2 = QStringLiteral("8");
        const crunch::EditSession::Outcome o = s->setValidations(0, rules, QStringLiteral("rule"));
        QVERIFY2(o.ok && o.problem.isEmpty(), qPrintable(o.problem));
        QVERIFY(saveNow(e));
        EditWindow again;
        QVERIFY(reopen(again, e.path));
        QCOMPARE(int(again.win.w.session()->validationsOf(0).size()), 6000);
        QCOMPARE(again.win.w.session()->validationsOf(0).first().formula2, QStringLiteral("8"));
        // one more than a sheet is read with
        QVector<Validation> many;
        for (qsizetype i = 0; i <= kMaxValidations; ++i) many.push_back(rules.first());
        const crunch::EditSession::Outcome over = s->setValidations(0, many, QStringLiteral("rule"));
        QVERIFY(!over.ok);
        QVERIFY(over.problem.contains(QString::number(kMaxValidations)));
    }

    // The entry made again when one of its rules is changed keeps what the program does not edit: the input-mode hint of each rule, and the attributes the container has besides its count.
    void aRebuiltExtensionEntryKeepsTheInputModeAndTheContainersAttributes()
    {
        QString xml = rulesXml();
        xml.replace(QStringLiteral("xmlns:xm=\"http://schemas.microsoft.com/office/excel/2006/main\" count=\"2\">"),
                    QStringLiteral("xmlns:xm=\"http://schemas.microsoft.com/office/excel/2006/main\" count=\"2\" disablePrompts=\"1\" xWindow=\"11\" yWindow=\"22\">"));
        xml.replace(QStringLiteral("allowBlank=\"1\" showErrorMessage=\"1\" imeMode=\"hiragana\""), QStringLiteral("allowBlank=\"1\" showErrorMessage=\"1\" imeMode=\"off\""));
        xml.replace(QStringLiteral("showInputMessage=\"1\" promptTitle"), QStringLiteral("imeMode=\"hiragana\" showInputMessage=\"1\" promptTitle"));
        EditWindow e;
        QVERIFY(e.open(book(xml)));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        QVector<Validation> rules = s->validationsOf(0);
        for (Validation &v : rules)
            if (v.formula1 == kList && v.ranges.first().col1 == 3) v.error = QStringLiteral("Pick a name");   // (the rule on D2: the entry is made again)
        QVERIFY(s->setValidations(0, rules, QStringLiteral("rule")).ok);
        QVERIFY(saveNow(e));
        const QByteArray entry = extensionEntryOf(firstSheetOf(e.path));
        QVERIFY(entry.contains("Pick a name"));
        QCOMPARE(entry.count("imeMode=\"off\""), 1);
        QCOMPARE(entry.count("imeMode=\"hiragana\""), 1);
        QVERIFY(entry.contains("disablePrompts=\"1\""));
        QVERIFY(entry.contains("xWindow=\"11\""));
        QVERIFY(entry.contains("yWindow=\"22\""));
        QCOMPARE(entry.count("<x14:dataValidations "), 1);
        EditWindow again;
        QVERIFY(reopen(again, e.path));
        QCOMPARE(ruleAt(again, QStringLiteral("F3"))->imeMode, QStringLiteral("hiragana"));
        QCOMPARE(ruleAt(again, QStringLiteral("D2"))->imeMode, QStringLiteral("off"));
    }

    // A file with more rules than a sheet keeps: the sheet says some were left out, a change to the rules is refused (the sentence names the most), and a change that is not to the rules saves the file's own entry whole.
    void rulesPastWhatASheetKeepsAreNotLostByAChangeToTheRules()
    {
        QString xml = QStringLiteral("<extLst><ext uri=\"{CCE6A557-97BC-4b89-ADB6-D9C93CAAB3DF}\" xmlns:x14=\"http://schemas.microsoft.com/office/spreadsheetml/2009/9/main\">"
                                     "<x14:dataValidations xmlns:xm=\"http://schemas.microsoft.com/office/excel/2006/main\">");
        const int total = int(kMaxValidations) + 30;
        for (int i = 0; i < total; ++i)
            xml += QStringLiteral("<x14:dataValidation type=\"list\"><x14:formula1><xm:f>Sheet2!$A$1:$A$3</xm:f></x14:formula1><xm:sqref>C%1</xm:sqref></x14:dataValidation>").arg(i + 1);
        xml += QStringLiteral("</x14:dataValidations></ext></extLst>");
        EditWindow e;
        QVERIFY(e.open(book(xml)));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        QVector<Validation> rules = s->validationsOf(0);
        QCOMPARE(qsizetype(rules.size()), kMaxValidations);
        QVERIFY(e.win.w.session()->calculation()->sheet(0).notKept.contains(QStringLiteral("validationRulesPastLimit")));
        rules[0].error = QStringLiteral("Pick");
        const crunch::EditSession::Outcome o = s->setValidations(0, rules, QStringLiteral("rule"));
        QVERIFY(!o.ok);
        QVERIFY(o.problem.contains(QString::number(kMaxValidations)));
        QVERIFY(s->insertRows(0, 0, 1).ok);
        QVERIFY(saveNow(e));
        QCOMPARE(firstSheetOf(e.path).count("<x14:dataValidation "), total);
    }

    // The rule opens like any other: its list is offered, a typed value is checked against it, and it is held in the model with the cells it is for.
    void aRuleInTheExtensionListIsOffered()
    {
        EditWindow e;
        QVERIFY(e.open(book()));
        QVERIFY(e.settle());
        const Validation *rule = ruleAt(e, QStringLiteral("D2"));
        QVERIFY(rule);
        QVERIFY(rule->inExtension);
        QCOMPARE(rule->formula1, kList);
        const Calculation *calc = e.win.w.session()->calculation();
        QCOMPARE(calc->listChoices(0, 1, 3, *rule), QStringList({QStringLiteral("ann"), QStringLiteral("bob"), QStringLiteral("cy")}));
        QVERIFY(calc->entryAllowed(0, 1, 3, *rule, jp::calc::Value::text(QStringLiteral("bob")), QStringLiteral("bob")));
        QVERIFY(!calc->entryAllowed(0, 1, 3, *rule, jp::calc::Value::text(QStringLiteral("zed")), QStringLiteral("zed")));
        QVERIFY(ruleAt(e, QStringLiteral("F3")));
    }

    // A change to the rule (its message and its cells) is made, saved in the extension list, and read again; the rule of the main list stays in the main list.
    void aChangedRuleIsSavedInTheExtensionListAndReadAgain()
    {
        EditWindow e;
        QVERIFY(e.open(book()));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        QVector<Validation> rules = s->validationsOf(0);
        for (Validation &v : rules)
            if (v.formula1 == kList && v.ranges.first().col1 == 3) {   // (the rule on D2)
                v.showError = true;
                v.error = QStringLiteral("Pick a name");
                v.ranges = {rangeOf(QStringLiteral("D2:D4"))};
            }
        const crunch::EditSession::Outcome o = s->setValidations(0, rules, QStringLiteral("rule"));
        QVERIFY2(o.ok && o.problem.isEmpty(), qPrintable(o.problem));
        QVERIFY(ruleAt(e, QStringLiteral("D4")));
        QVERIFY(saveNow(e));
        const QByteArray sheet = firstSheetOf(e.path);
        const QByteArray entry = extensionEntryOf(sheet);
        QVERIFY(entry.contains("<xm:sqref>D2:D4</xm:sqref>"));
        QVERIFY(entry.contains("Pick a name"));
        QCOMPARE(sheet.count("<x14:dataValidation "), 2);
        QCOMPARE(sheet.count("<dataValidation "), 1);   // (B2 only: the rules that read another sheet are not in the main list)
        EditWindow again;
        QVERIFY(reopen(again, e.path));
        const Validation *back = ruleAt(again, QStringLiteral("D4"));
        QVERIFY(back);
        QCOMPARE(back->error, QStringLiteral("Pick a name"));
        QCOMPARE(back->formula1, kList);
        QVERIFY(back->inExtension);
        QVERIFY(ruleAt(again, QStringLiteral("B2")));
        QVERIFY(!ruleAt(again, QStringLiteral("D5")));
    }

    // A change to another rule leaves the extension entry as the file had it, to the byte (including what the program does not keep).
    void aRuleNotTouchedIsWrittenBackAsItWas()
    {
        EditWindow e;
        QVERIFY(e.open(book()));
        QVERIFY(e.settle());
        const QByteArray before = extensionEntryOf(firstSheetOf(e.path));
        QVERIFY(before.contains("imeMode=\"hiragana\""));
        crunch::EditSession *s = e.win.w.session();
        QVector<Validation> rules = s->validationsOf(0);
        for (Validation &v : rules)
            if (v.formula1 == QLatin1String("1")) v.formula2 = QStringLiteral("8");
        QVERIFY(s->setValidations(0, rules, QStringLiteral("rule")).ok);
        QVERIFY(saveNow(e));
        const QByteArray sheet = firstSheetOf(e.path);
        QCOMPARE(extensionEntryOf(sheet), before);
        QVERIFY(sheet.contains("<formula2>8</formula2>"));
    }

    // Taking the rules out takes the extension entry out, and the list of extensions that has nothing else in it.
    void aRuleTakenOutIsGoneFromTheFile()
    {
        EditWindow e;
        QVERIFY(e.open(book()));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        QVector<Validation> rules = s->validationsOf(0);
        QVector<Validation> kept;
        for (const Validation &v : rules)
            if (v.formula1 != kList) kept.push_back(v);
        QCOMPARE(int(kept.size()), 1);
        QVERIFY(s->setValidations(0, kept, QStringLiteral("rule")).ok);
        QVERIFY(!ruleAt(e, QStringLiteral("D2")));
        QVERIFY(saveNow(e));
        const QByteArray sheet = firstSheetOf(e.path);
        QVERIFY(!sheet.contains("x14:dataValidation"));
        QVERIFY(!sheet.contains("<extLst"));
        EditWindow again;
        QVERIFY(reopen(again, e.path));
        QVERIFY(!ruleAt(again, QStringLiteral("D2")));
        QVERIFY(ruleAt(again, QStringLiteral("B2")));
    }

    // A rule a person makes that reads another sheet is written in the extension list, and read again.
    void aNewRuleThatReadsAnotherSheetIsWrittenInTheExtensionList()
    {
        EditWindow e;
        QVERIFY(e.open(book(QString())));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        Validation v;
        v.type = Validation::Type::List;
        v.showError = true;
        v.formula1 = kList;
        v.ranges.push_back(rangeOf(QStringLiteral("C1:C3")));
        Validation plain;
        plain.type = Validation::Type::List;
        plain.showError = true;
        plain.formula1 = QStringLiteral("\"Yes!,No\"");   // (a mark in a typed list is not a sheet)
        plain.ranges.push_back(rangeOf(QStringLiteral("E1")));
        QVERIFY(s->setValidations(0, {v, plain}, QStringLiteral("rule")).ok);
        QVERIFY(saveNow(e));
        const QByteArray sheet = firstSheetOf(e.path);
        QCOMPARE(sheet.count("<x14:dataValidation "), 1);
        QCOMPARE(sheet.count("<dataValidation "), 1);
        EditWindow again;
        QVERIFY(reopen(again, e.path));
        QVERIFY(ruleAt(again, QStringLiteral("C2")) && ruleAt(again, QStringLiteral("C2"))->inExtension);
        QVERIFY(ruleAt(again, QStringLiteral("E1")) && !ruleAt(again, QStringLiteral("E1"))->inExtension);
    }

    // Rows inserted and deleted move the rule with the cells, in the window and in the file; Undo after a save gives it back to the file.
    void theRulesMoveWithRowsAndComeBackWithUndo()
    {
        EditWindow e;
        QVERIFY(e.open(book()));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        QVERIFY(s->insertRows(0, 0, 2).ok);
        QVERIFY(ruleAt(e, QStringLiteral("D4")));
        QVERIFY(!ruleAt(e, QStringLiteral("D2")));
        QVERIFY(saveNow(e));
        QVERIFY(extensionEntryOf(firstSheetOf(e.path)).contains("<xm:sqref>D4</xm:sqref>"));
        s->undoStack()->undo();
        QVERIFY(ruleAt(e, QStringLiteral("D2")));
        QVERIFY(saveNow(e));
        QVERIFY(extensionEntryOf(firstSheetOf(e.path)).contains("<xm:sqref>D2</xm:sqref>"));
        // a delete of the rows the second rule is on takes it out; Undo after a save writes it back
        QVERIFY(s->deleteRows(0, 1, 3).ok);
        QVERIFY(!ruleAt(e, QStringLiteral("F2")));
        QVERIFY(saveNow(e));
        QVERIFY(!firstSheetOf(e.path).contains("x14:dataValidation"));
        s->undoStack()->undo();
        QVERIFY(ruleAt(e, QStringLiteral("F3")));
        QVERIFY(saveNow(e));
        const QByteArray sheet = firstSheetOf(e.path);
        QCOMPARE(sheet.count("<x14:dataValidation "), 2);
        EditWindow again;
        QVERIFY(reopen(again, e.path));
        QVERIFY(ruleAt(again, QStringLiteral("D2")) && ruleAt(again, QStringLiteral("F3")));
    }

    // A sheet copied inside the workbook has the rules; one made again from the model (a copy of a sheet to a new place) writes them in the extension list.
    void aCopiedSheetKeepsTheRules()
    {
        EditWindow e;
        QVERIFY(e.open(book()));
        QVERIFY(e.settle());
        crunch::EditSession *s = e.win.w.session();
        int made = -1;
        QVERIFY(s->copySheet(0, 2, QStringLiteral("Copy"), &made).ok);
        QVERIFY(made >= 0);
        QCOMPARE(int(s->validationsOf(made).size()), 3);
        QVERIFY(saveNow(e));
        EditWindow again;
        QVERIFY(reopen(again, e.path));
        const Validation *rule = again.win.w.session()->calculation()->validationAt(made, 1, 3);
        QVERIFY(rule);
        QCOMPARE(rule->formula1, kList);
    }

    // A file with more rules in the extension list than a sheet keeps, and a rule with more ranges than one keeps, is read to the same limits as the main list.
    void theLimitsOfTheMainListHoldForTheExtensionList()
    {
        QString xml = QStringLiteral("<extLst><ext uri=\"{CCE6A557-97BC-4b89-ADB6-D9C93CAAB3DF}\" xmlns:x14=\"http://schemas.microsoft.com/office/spreadsheetml/2009/9/main\">"
                                     "<x14:dataValidations xmlns:xm=\"http://schemas.microsoft.com/office/excel/2006/main\">");
        QString wide;
        for (int i = 0; i < int(kMaxValidationRanges) + 36; ++i) wide += QStringLiteral("A%1 ").arg(i + 1);
        xml += QStringLiteral("<x14:dataValidation type=\"list\"><x14:formula1><xm:f>Sheet2!$A$1:$A$3</xm:f></x14:formula1><xm:sqref>") + wide.trimmed() + QStringLiteral("</xm:sqref></x14:dataValidation>");
        for (int i = 0; i < int(kMaxValidations) + 20; ++i)
            xml += QStringLiteral("<x14:dataValidation type=\"list\"><x14:formula1><xm:f>Sheet2!$A$1:$A$3</xm:f></x14:formula1><xm:sqref>C%1</xm:sqref></x14:dataValidation>").arg(i + 1);
        xml += QStringLiteral("</x14:dataValidations></ext></extLst>");
        EditWindow e;
        QVERIFY(e.open(book(xml)));
        QVERIFY(e.settle());
        const QVector<Validation> &rules = e.win.w.session()->validationsOf(0);
        QCOMPARE(qsizetype(rules.size()), kMaxValidations);
        QCOMPARE(qsizetype(rules.first().ranges.size()), kMaxValidationRanges);
    }

    // The Data Validation dialog opens on a rule of the extension list like any other, shows the cells it reads, and what is changed in it is applied to the rule (JO_SHOT_DIR names a folder for a picture of it).
    void theDialogOpensOnAnExtensionRuleAndChangesIt()
    {
        const QString shotDir = qEnvironmentVariable("JO_SHOT_DIR");
        if (!shotDir.isEmpty()) jp::applyUiTheme(1);
        const auto restore = qScopeGuard([&] { if (!shotDir.isEmpty()) jp::applyUiTheme(0); });
        EditWindow e;
        QVERIFY(e.open(book()));
        QVERIFY(e.settle());
        e.win.w.show();
        e.select(QStringLiteral("D2"));
        bool sawList = false, changed = false;
        QTimer answer;
        QObject::connect(&answer, &QTimer::timeout, &answer, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            if (!dialog) return;
            for (QLineEdit *line : dialog->findChildren<QLineEdit *>())
                if (line->text().contains(kList)) sawList = true;
            if (!shotDir.isEmpty()) dialog->grab().save(shotDir + QStringLiteral("/data-validation-extension-rule.png"));
            if (auto *error = dialog->findChild<QPlainTextEdit *>(QStringLiteral("validationError"))) {
                error->setPlainText(QStringLiteral("Pick a name from the list"));
                changed = true;
            }
            answer.stop();
            dialog->accept();
        });
        answer.start(20);
        e.win.w.act(QStringLiteral("data.validation"))->trigger();
        QVERIFY(sawList);
        QVERIFY(changed);
        QVERIFY(e.settle());
        const Validation *rule = ruleAt(e, QStringLiteral("D2"));
        QVERIFY(rule);
        QCOMPARE(rule->error, QStringLiteral("Pick a name from the list"));
        QCOMPARE(rule->formula1, kList);
        QVERIFY(rule->inExtension);
        QVERIFY(saveNow(e));
        QVERIFY(extensionEntryOf(firstSheetOf(e.path)).contains("Pick a name from the list"));
    }
};

JP_TEST_CLASS(CrunchValidationExtTests)
#include "tst_crunch_validationext.moc"
