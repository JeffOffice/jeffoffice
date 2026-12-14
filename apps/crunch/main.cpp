// JeffCrunch entry point.
//
//   JeffCrunch [file ...]                open workbooks (.xlsx, .xlsm, .xltx, .xltm, .xlt, .xlam, .xls, .ods, .fods, .csv, .tsv, .txt), or start with an empty window
//   JeffCrunch --screenshot <png> [--size WxH] [--zoom percent] [--sheet N] [--tab name] <file>
//                                        open the workbook, wait until it is read and calculated, render the window to a PNG, and quit
//                                        (works with QT_QPA_PLATFORM=offscreen)
//   JeffCrunch --backstage <page>        open on a File page (open, about)

#include "app/ribbonbuilder.h"
#include "core/version.h"
#include "app/crash.h"
#include "app/crunchinfo.h"
#include "app/crunchwindow.h"
#include "app/ribbon.h"
#include "app/focusring.h"
#include "app/uistyle.h"
#include "core/appinfo.h"
#include "app/i18n.h"
#include "app/icons.h"
#include "app/recovery.h"
#include "app/settings.h"
#include "app/shutdown.h"
#include "app/firstwindow.h"
#include "app/telemetry.h"
#include "app/theme.h"
#include "app/updater.h"
#include "sheetedit/clipdata.h"
#include "core/fonts.h"
#include "sheet/csvimport.h"
#include "core/startuptrace.h"

#include <QApplication>
#include <QCommandLineParser>
#include <QDir>
#include <QImage>
#include <QMessageBox>
#include <QFileOpenEvent>
#include <QStatusBar>
#include <memory>
#include <QStyleFactory>
#ifndef Q_OS_WIN
#include <unistd.h>
#else
#include <io.h>
#define isatty _isatty
#define fileno _fileno
#endif
#include <QTimer>

#ifdef Q_OS_WIN
#include <windows.h>
#undef MessageBox   // (windows.h makes it MessageBoxW, which breaks jp::MessageBox below)
#endif

namespace {
// A workbook opened from the Finder (Open With, or dragged onto the app) comes as an event, not on the command line: into a window
// still empty, else a new one.
class FileOpener : public QObject {
public:
    using QObject::QObject;
    bool eventFilter(QObject *o, QEvent *e) override
    {
        if (e->type() != QEvent::FileOpen) return QObject::eventFilter(o, e);
        const QString path = static_cast<QFileOpenEvent *>(e)->file();
        if (path.isEmpty()) return false;
        jp::CrunchWindow *target = nullptr;
        for (QWidget *top : QApplication::topLevelWidgets())
            if (auto *w = qobject_cast<jp::CrunchWindow *>(top))
                if (w->isVisible() && ((!w->hasWorkbook() && !w->isLoading()) || w->isUntouchedBlank())) target = w;
        const bool made = !target;
        if (!target) {
            target = new jp::CrunchWindow();
            target->setAttribute(Qt::WA_DeleteOnClose);
            target->setClosesIfOpenFails(true);
            target->setPromptForText(true);
            target->show();
        }
        if (!target->openFile(path) && made) {
            target->close();   // (a window made for the file goes if the file can't be read)
            return true;
        }
        target->raise();
        target->activateWindow();
        return true;
    }
};
} // namespace

static int run(int argc, char **argv)
{
    jp::startupMark("main entered");
    Q_INIT_RESOURCE(resources);   // icons and font measurements, in the shared libraries
    Q_INIT_RESOURCE(crunch);      // JeffCrunch's ribbon
    jp::setAppInfo(jp::crunchAppInfo());
    QApplication::setApplicationName(QStringLiteral("JeffCrunch"));
    QApplication::setOrganizationName(QStringLiteral("JeffOffice"));
    QApplication::setApplicationVersion(jp::versionText());
    QApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
    QApplication app(argc, argv);
    jp::ShutdownGuard programEnd;   // (every way out of here ends the background services first, and writes the settings: app/shutdown.h)
    jp::keepSettingsApart();   // (a test run or a screenshot never changes the person's own settings)
    jp::startupMark("QApplication built");
    jp::crash::install(jp::crash::reportPath());   // sent with the statistics on the next start, if they're on
    jp::recovery::setCopySuffix(QStringLiteral(".xlsx"));   // automatic recovery keeps workbooks
    jp::installTranslations();   // before the command line and any window build their text

    QCommandLineParser cli;
    cli.setApplicationDescription(QCoreApplication::translate("Main", "JeffCrunch workbooks"));
    cli.addHelpOption();
    cli.addVersionOption();
    QCommandLineOption shotOpt(QStringLiteral("screenshot"), QCoreApplication::translate("Main", "Save a screenshot of the window and quit."), QStringLiteral("png"));
    QCommandLineOption sizeOpt(QStringLiteral("size"), QCoreApplication::translate("Main", "Window size for --screenshot."), QStringLiteral("WxH"), QStringLiteral("1440x900"));
    QCommandLineOption zoomOpt(QStringLiteral("zoom"), QCoreApplication::translate("Main", "Start at this zoom, in percent."), QStringLiteral("percent"));
    QCommandLineOption sheetOpt(QStringLiteral("sheet"), QCoreApplication::translate("Main", "Start on this sheet (counting from 1)."), QStringLiteral("number"));
    QCommandLineOption stageOpt(QStringLiteral("backstage"), QCoreApplication::translate("Main", "Open on a File page."), QStringLiteral("page"));
    QCommandLineOption tabOpt(QStringLiteral("tab"), QCoreApplication::translate("Main", "Show this ribbon tab."), QStringLiteral("name"));
    QCommandLineOption insertOpt(QStringLiteral("insert"), QCoreApplication::translate("Main", "For --screenshot: put a picture or a shape on the sheet first."), QStringLiteral("picture|shape"));
    QCommandLineOption sepOpt(QStringLiteral("separator"), QCoreApplication::translate("Main", "For a .csv, .tsv, or .txt file: what separates its fields (comma, semicolon, tab, space, bar, or one character). No question is asked, for the files on this command line only."), QStringLiteral("separator"));
    QCommandLineOption encOpt(QStringLiteral("encoding"), QCoreApplication::translate("Main", "For a .csv, .tsv, or .txt file: its encoding (utf-8, utf-8-bom, utf-16le, utf-16be, latin1, mac-roman, windows-1252 or another page, iso-8859-N)."), QStringLiteral("encoding"));
    QCommandLineOption decOpt(QStringLiteral("decimal"), QCoreApplication::translate("Main", "For a .csv, .tsv, or .txt file: the mark in its numbers (point or comma)."), QStringLiteral("mark"));
    cli.addOptions({shotOpt, sizeOpt, zoomOpt, sheetOpt, stageOpt, tabOpt, insertOpt, sepOpt, encOpt, decOpt});
    cli.addPositionalArgument(QStringLiteral("files"), QCoreApplication::translate("Main", "Workbooks to open."), QStringLiteral("[files...]"));
    cli.process(app);
    const bool plain = !cli.isSet(shotOpt);   // (not a job that makes a file and quits)
    jp::StagedStart start(plain);
    jp::setLazyRibbonTabs(true);   // the ribbon's other tabs are made when first shown
    app.setStyle(QStyleFactory::create(QStringLiteral("Fusion")));
    jp::applyUiTheme(jp::Settings::get().value(QStringLiteral("ui/theme"), 0).toInt());
    jp::followSystemTheme();
    jp::installUiPolish();
    jp::installFocusRing(&app);
    app.installEventFilter(new FileOpener(&app));
    auto *w = new jp::CrunchWindow();
    jp::startupMark("window built");
    jp::traceFirstPaint(w);
    w->setAttribute(Qt::WA_DeleteOnClose);
    const QStringList files = cli.positionalArguments();
    if (cli.isSet(shotOpt)) {
        const QStringList wh = cli.value(sizeOpt).split('x');
        w->resize(wh.value(0).toInt() > 0 ? wh.value(0).toInt() : 1440, wh.value(1).toInt() > 0 ? wh.value(1).toInt() : 900);
        w->show();
        if (files.isEmpty()) w->newBlank();
        else w->openFile(files.first());
        if (cli.isSet(stageOpt)) w->showFileScreen(cli.value(stageOpt));
        const QString out = cli.value(shotOpt);
        auto shoot = [w, out, &cli, &zoomOpt, &sheetOpt, &tabOpt, &insertOpt] {
            if (cli.isSet(insertOpt)) {
                if (cli.value(insertOpt) == QLatin1String("shape")) {
                    w->insertShape(QStringLiteral("rect"));
                } else {
                    QImage image(240, 120, QImage::Format_ARGB32);
                    image.fill(QColor(0x2E, 0x75, 0xB6));
                    const QString file = QDir::temp().filePath(QStringLiteral("jeffcrunch-shot.png"));
                    image.save(file);
                    w->insertPictureFile(file);
                }
            }
            if (cli.isSet(tabOpt))
                if (jp::RibbonTab *t = w->ribbon()->tab(cli.value(tabOpt))) w->ribbon()->showTab(t);
            if (cli.isSet(sheetOpt)) w->setActiveSheet(cli.value(sheetOpt).toInt() - 1);
            if (cli.isSet(zoomOpt) && cli.value(zoomOpt).toDouble() > 0) w->view()->setZoom(cli.value(zoomOpt).toDouble() / 100.0);
            QTimer::singleShot(300, w, [w, out] {
                w->grab().save(out);
                QApplication::exit(0);
            });
        };
        if (files.isEmpty()) {
            QTimer::singleShot(300, w, shoot);
        } else {
            // (once the workbook is read and every formula has its value; a workbook that can't be read is shot as it is)
            QObject::connect(w, &jp::CrunchWindow::calculationFinished, w, shoot);
            QObject::connect(w, &jp::CrunchWindow::loadFinished, w, [shoot](bool ok) {
                if (!ok) shoot();
            });
        }
        return app.exec();
    }
    w->setPromptForText(true);   // (a text file asks how it is read)
    if (cli.isSet(sepOpt) || cli.isSet(encOpt) || cli.isSet(decOpt)) {   // (for the files on this command line, and only them)
        jp::office::sheet::CsvImport how;
        QString why;
        auto given = [&cli](const QCommandLineOption &o) { return cli.isSet(o) ? (cli.value(o).isNull() ? QStringLiteral("") : cli.value(o)) : QString(); };   // (an empty value is given and refused)
        if (!jp::crunch::textImportFromOptions(given(sepOpt), given(encOpt), given(decOpt), &how, &why)) {
            // (a program with no console shows it in a box)
            if (isatty(fileno(stderr))) {
                fprintf(stderr, "%s\n", qPrintable(why));
            } else {
                jp::MessageBox box(QMessageBox::Warning, jp::appInfo().name, QCoreApplication::translate("Main", "The command line is not understood"), QMessageBox::Ok);
                box.setText(why);
                box.setTextFormat(Qt::PlainText);
                box.exec();
            }
            return 2;
        }
        w->setTextImport(std::make_shared<const jp::office::sheet::CsvImport>(how));
    }
    if (!start.showFirst(w, files.value(0))) return 0;
    w->show();
    jp::startupMark("window shown");
    if (files.isEmpty()) {
        w->newBlank();
    } else {
        if (!w->openFile(files.first())) w->newBlank();
        jp::startupMark("file opened");
        jp::traceDrawn(w, "file drawn");
        for (int i = 1; i < files.size(); ++i) w->openFile(files[i]);   // (each in a window of its own)
    }
    w->setTextImport(nullptr);   // (a later File > Open or a drop asks as usual)
    if (start.staged() && !files.isEmpty() && w->statusBar()->currentMessage() == jp::openingStatus(files.first())) w->statusBar()->clearMessage();
    start.finish();
    // A normal exit takes this run's automatic recovery copies with it; copies a crashed run left are offered once the window is up.
    QObject::connect(&app, &QCoreApplication::aboutToQuit, [] {
        jp::CrunchWindow::finishRecoveries();   // (a copy being written is stopped before its folder is removed)
        jp::recovery::endSession();
    });
    QTimer::singleShot(0, w, [w] { w->offerRecovery(); });
    if (cli.isSet(zoomOpt) && cli.value(zoomOpt).toDouble() > 0) w->view()->setZoom(cli.value(zoomOpt).toDouble() / 100.0);
    if (cli.isSet(stageOpt)) w->showFileScreen(cli.value(stageOpt));
    auto *up = new jp::Updater(w);
    jp::setUpdater(up);
    up->checkOnStartup();
    jp::telemetry::start(w);
    jp::grabAfterStart(w);
    return app.exec();
}

int main(int argc, char **argv)
{
    return jp::runProgram([&] { return run(argc, argv); });
}
