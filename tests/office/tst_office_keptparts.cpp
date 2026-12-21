// Tests of libs/office: the list of parts a file keeps without using (office/keptparts.h). The parts are made here; nothing is read from a file.
#include "office/keptparts.h"
#include "../testrunner.h"

#include <QLocale>
#include <QtTest>

using namespace jp::office;

namespace {

KeptPartInfo part(const QString &name, const QString &type, qint64 size) { return {name, type, size, QString()}; }

} // namespace

class OfficeKeptPartsTests : public QObject {
    Q_OBJECT
private Q_SLOTS:
    void kindsAreToldInPlainWords()
    {
        QCOMPARE(keptPartKind(QStringLiteral("/xl/vbaProject.bin"), QStringLiteral("application/vnd.ms-office.vbaProject")), QStringLiteral("Macro project"));
        QCOMPARE(keptPartKind(QStringLiteral("/word/embeddings/oleObject1.bin"), QStringLiteral("application/vnd.openxmlformats-officedocument.oleObject")), QStringLiteral("Embedded object"));
        QCOMPARE(keptPartKind(QStringLiteral("/xl/printerSettings/printerSettings1.bin"), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.printerSettings")), QStringLiteral("Printer settings"));
        QCOMPARE(keptPartKind(QStringLiteral("/docProps/thumbnail.jpeg"), QStringLiteral("image/jpeg")), QStringLiteral("Preview picture of the file"));
        QCOMPARE(keptPartKind(QStringLiteral("/word/people.xml"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.people+xml")), QStringLiteral("List of the people who worked on the file"));
        QCOMPARE(keptPartKind(QStringLiteral("/ppt/mystery/thing.dat"), QStringLiteral("application/x-unknown")), QStringLiteral("Other part"));
    }

    void partsTheAppsUseAndPartsWithARowOfTheirOwnDoNotCount()
    {
        QVERIFY(keptPartKind(QStringLiteral("/word/header1.xml"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.header+xml")).isEmpty());
        QVERIFY(keptPartKind(QStringLiteral("/word/media/image1.png"), QStringLiteral("image/png")).isEmpty());
        QVERIFY(keptPartKind(QStringLiteral("/xl/worksheets/sheet1.xml"), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.worksheet+xml")).isEmpty());
        QVERIFY(keptPartKind(QStringLiteral("/ppt/slides/slide1.xml"), QStringLiteral("application/vnd.openxmlformats-officedocument.presentationml.slide+xml")).isEmpty());
        // (custom XML and links to other files are listed by rows of their own)
        QVERIFY(keptPartKind(QStringLiteral("/customXml/item1.xml"), QStringLiteral("application/xml")).isEmpty());
        QVERIFY(keptPartKind(QStringLiteral("/xl/externalLinks/externalLink1.xml"), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.externalLink+xml")).isEmpty());
    }

    // A picture, a sound, or a video is never listed, whatever its name holds; only the file's own preview picture is.
    void aPictureSoundOrVideoIsNeverListedWhateverItsNameHolds()
    {
        QVERIFY(keptPartKind(QStringLiteral("/word/media/thumbnail1.png"), QStringLiteral("image/png")).isEmpty());
        QVERIFY(keptPartKind(QStringLiteral("/xl/media/printerSettings.png"), QStringLiteral("image/png")).isEmpty());
        QVERIFY(keptPartKind(QStringLiteral("/ppt/media/customUI.jpg"), QStringLiteral("image/jpeg")).isEmpty());
        QVERIFY(keptPartKind(QStringLiteral("/ppt/media/vbaProject.mp3"), QStringLiteral("audio/mpeg")).isEmpty());
        QVERIFY(keptPartKind(QStringLiteral("/ppt/media/embeddings.mp4"), QStringLiteral("video/mp4")).isEmpty());
        QVERIFY(keptPartKind(QStringLiteral("word/media/people.png"), QStringLiteral("IMAGE/PNG")).isEmpty());
        QCOMPARE(keptPartKind(QStringLiteral("/docProps/thumbnail.jpeg"), QStringLiteral("image/jpeg")), QStringLiteral("Preview picture of the file"));
        // (the same names, with no picture type, are what their names say)
        QCOMPARE(keptPartKind(QStringLiteral("/xl/media/printerSettings.png"), QString()), QStringLiteral("Printer settings"));
    }

    // A package's names begin with a slash; every test of where a name starts works with or without it, in any case.
    void everyStartOfNameTestWorksWithOrWithoutTheSlash()
    {
        const QString none;
        for (const QString &slash : {QString(), QStringLiteral("/")}) {
            QVERIFY2(keptPartKind(slash + QStringLiteral("customXml/item1.xml"), QStringLiteral("application/xml")).isEmpty(), qPrintable(slash));
            QVERIFY2(keptPartKind(slash + QStringLiteral("xl/externalLinks/externalLink1.xml"), QStringLiteral("application/xml")).isEmpty(), qPrintable(slash));
            QVERIFY2(keptPartKind(slash + QStringLiteral("XL/EXTERNALLINKS/a.xml"), none).isEmpty(), qPrintable(slash));
            QCOMPARE(keptPartKind(slash + QStringLiteral("Basic/Standard/Module1.xml"), none), QStringLiteral("Macro project"));
            QCOMPARE(keptPartKind(slash + QStringLiteral("Scripts/python/a.py"), none), QStringLiteral("Macro project"));
            QCOMPARE(keptPartKind(slash + QStringLiteral("Object 1"), none), QStringLiteral("Embedded object"));
            for (const char *own : {"content.xml", "styles.xml", "meta.xml", "settings.xml", "mimetype", "META-INF/manifest.xml", "Pictures/a.bin", "Configurations2/statusbar/x"})
                QVERIFY2(keptPartKind(slash + QString::fromLatin1(own), none).isEmpty(), qPrintable(slash + QString::fromLatin1(own)));
            QCOMPARE(keptPartKind(slash + QStringLiteral("mystery/content.xml"), none), QStringLiteral("Other part"));   // (only at the start of the name)
        }
    }

    // What the apps read (or not), part by part: the ones they use are not listed; the others are told in plain words.
    void partsNoProgramReadsAreToldInPlainWordsAndTheOnesTheyUseAreNot()
    {
        QCOMPARE(keptPartKind(QStringLiteral("/xl/richData/rdrichvalue.xml"), QStringLiteral("application/vnd.ms-excel.rdrichvalue+xml")), QStringLiteral("Data types and pictures placed in cells"));
        QCOMPARE(keptPartKind(QStringLiteral("xl/richData/richStyles.xml"), QString()), QStringLiteral("Data types and pictures placed in cells"));
        QCOMPARE(keptPartKind(QStringLiteral("/xl/charts/chartEx1.xml"), QStringLiteral("application/vnd.ms-office.chartex+xml")), QStringLiteral("Chart of a kind this program does not show"));
        QCOMPARE(keptPartKind(QStringLiteral("/xl/namedSheetViews/namedSheetView1.xml"), QStringLiteral("application/vnd.ms-excel.namedsheetviews+xml")), QStringLiteral("Saved sheet views"));
        QCOMPARE(keptPartKind(QStringLiteral("/word/ink/ink1.xml"), QStringLiteral("application/inkml+xml")), QStringLiteral("Pen strokes"));
        QCOMPARE(keptPartKind(QStringLiteral("/word/theme/themeOverride1.xml"), QStringLiteral("application/vnd.openxmlformats-officedocument.themeOverride+xml")), QStringLiteral("Colors and fonts for one chart"));
        QCOMPARE(keptPartKind(QStringLiteral("/xl/theme/themeOverride2.xml"), QString()), QStringLiteral("Colors and fonts for one chart"));
        QCOMPARE(keptPartKind(QStringLiteral("/word/stylesWithEffects.xml"), QStringLiteral("application/vnd.ms-word.stylesWithEffects+xml")), QStringLiteral("Older copy of the styles"));
        // (a dialog sheet is read as a sheet; the theme and styles themselves are used)
        QVERIFY(keptPartKind(QStringLiteral("/xl/dialogsheets/sheet1.xml"), QStringLiteral("application/vnd.openxmlformats-officedocument.spreadsheetml.dialogsheet+xml")).isEmpty());
        QVERIFY(keptPartKind(QStringLiteral("/word/theme/theme1.xml"), QStringLiteral("application/vnd.openxmlformats-officedocument.theme+xml")).isEmpty());
        QVERIFY(keptPartKind(QStringLiteral("/word/styles.xml"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml")).isEmpty());
    }

    void countsAndSizesCoverEveryPartButRowsAreBounded()
    {
        QVector<KeptPartInfo> parts;
        const int many = kMostKeptPartRows + 40;
        qint64 total = 0;
        for (int i = 0; i < many; ++i) {
            parts.push_back(part(QStringLiteral("/word/embeddings/oleObject%1.bin").arg(i), QString(), 100 + i));
            total += 100 + i;
        }
        parts.push_back(part(QStringLiteral("/word/document2.xml"), QStringLiteral("application/vnd.openxmlformats-officedocument.wordprocessingml.styles+xml"), 5000));   // (used: not counted)
        const KeptPartsList list = listKeptParts(parts);
        QCOMPARE(list.count, many);
        QCOMPARE(list.bytes, total);
        QCOMPARE(list.rows.size(), kMostKeptPartRows);
        QCOMPARE(list.more, 40);
        QCOMPARE(list.rows.first().kind, QStringLiteral("Embedded object"));
        QCOMPARE(list.rows.first().size, qint64(100));
        const QString text = keptPartsText(list);
        QVERIFY2(text.contains(QLatin1String("And 40 more.")), qPrintable(text));
        QCOMPARE(text.count(QLatin1Char('\n')), 1 + kMostKeptPartRows);   // (a line for the total, one for each row, and one that says more)
        QVERIFY(!text.contains(QStringLiteral("oleObject%1.bin").arg(kMostKeptPartRows)));
    }

    void aSizeThatIsNotKnownAddsNothing()
    {
        const KeptPartsList list = listKeptParts({part(QStringLiteral("/a/vbaProject.bin"), QString(), -1), part(QStringLiteral("/b/printerSettings1.bin"), QString(), 10)});
        QCOMPARE(list.count, 2);
        QCOMPARE(list.bytes, qint64(10));
        QCOMPARE(list.rows.first().size, qint64(0));
    }

    void aLongNameIsCutAndControlCharactersAreBlanks()
    {
        const QString name = QStringLiteral("/word/embeddings/") + QString(500, QLatin1Char('x')) + QStringLiteral("\n\x01.bin");
        const KeptPartsList list = listKeptParts({part(name, QString(), 1)});
        QCOMPARE(list.rows.size(), 1);
        QCOMPARE(list.rows.first().name.size(), kMostKeptPartNameLength + 1);
        QVERIFY(list.rows.first().name.endsWith(QChar(0x2026)));
        const KeptPartsList odd = listKeptParts({part(QStringLiteral("/word/embeddings/a\nb\x01.bin"), QString(), 1)});
        QCOMPARE(odd.rows.first().name, QStringLiteral("/word/embeddings/a b .bin"));
    }

    void nothingKeptMakesNoText()
    {
        const KeptPartsList list = listKeptParts({});
        QCOMPARE(list.count, 0);
        QVERIFY(keptPartsText(list).isEmpty());
    }

    void aKindTheDocumentNamesIsUsedAsItIs()
    {
        KeptPartInfo p = part(QStringLiteral("Picture 1: png"), QStringLiteral("image/png"), 7);
        p.kind = QStringLiteral("Picture data from another program");
        const KeptPartsList list = listKeptParts({p});
        QCOMPARE(list.count, 1);
        QCOMPARE(list.rows.first().kind, p.kind);
    }
};

JP_TEST_CLASS(OfficeKeptPartsTests)
#include "tst_office_keptparts.moc"
