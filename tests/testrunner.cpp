// main() of every test program: see testrunner.h.
#include "testrunner.h"
#include "crashstack.h"
#include "isolatesettings.h"

#include <QElapsedTimer>
#include <QFile>
#include <QMetaMethod>
#include <QtTest>

#include <algorithm>
#include <csignal>
#include <cstdio>
#include <exception>
#include <iterator>
#include <memory>
#include <string>
#include <vector>

#if defined(QT_WIDGETS_LIB)
#include <QApplication>
using TestApplication = QApplication;
#elif defined(QT_GUI_LIB)
#include <QGuiApplication>
using TestApplication = QGuiApplication;
#else
#include <QCoreApplication>
using TestApplication = QCoreApplication;
#endif

// The program's own fonts are loaded before the first test class, as every app loads them when it starts (jp::initCore). Until Nov 19 2026 only the classes that
// asked had them, and the classes after those in the same run: a class run alone, or dealt first to its part, had what the system gave, and on Windows the
// off-screen display gives no fonts at all (CrunchSpeechTests alone found no installed font there, and passed in a whole run by the classes before it).
#if (defined(QT_WIDGETS_LIB) || defined(QT_GUI_LIB)) && __has_include("core/fonts.h")
#include "core/fonts.h"
#define JP_TESTS_LOAD_FONTS 1
#endif

namespace {

struct Entry {
    std::string name;
    jptest::Factory make;
};

std::vector<Entry> &registry()
{
    static std::vector<Entry> classes;
    return classes;
}

bool startsWith(const std::string &s, const char *prefix)
{
    return s.compare(0, std::char_traits<char>::length(prefix), prefix) == 0;
}

// QtTest options that are followed by a value.
bool takesValue(const std::string &option)
{
    static const char *const names[] = {"-o", "-eventdelay", "-keydelay", "-mousedelay", "-maxwarnings", "-repeat",
                                        "-perfcounter", "-minimumvalue", "-minimumtotal", "-iterations", "-median"};
    return std::any_of(std::begin(names), std::end(names), [&](const char *n) { return option == n; });
}

// Whether the class has a test function of this name ("name" or "name:dataTag").
bool hasTestFunction(const QObject &object, const std::string &requested)
{
    const QByteArray name = QByteArray::fromStdString(requested).split(':').value(0);
    const QMetaObject *mo = object.metaObject();
    for (int i = mo->methodOffset(); i < mo->methodCount(); ++i) {
        const QMetaMethod m = mo->method(i);
        if (m.methodType() == QMetaMethod::Slot && m.parameterCount() == 0 && m.name() == name) return true;
    }
    return false;
}

// The test functions of a class, in the order they are declared: its private slots without parameters that give nothing back, but for the ones that
// set up and clean up and the ones that only give data.
std::vector<std::string> testFunctions(const QObject &object)
{
    std::vector<std::string> out;
    const QMetaObject *mo = object.metaObject();
    for (int i = mo->methodOffset(); i < mo->methodCount(); ++i) {
        const QMetaMethod m = mo->method(i);
        if (m.methodType() != QMetaMethod::Slot || m.access() != QMetaMethod::Private || m.parameterCount() != 0) continue;
        if (m.returnType() != QMetaType::Void) continue;   // (a private slot that gives something back is a helper, not a test: QtTest's own rule)
        const QByteArray n = m.name();
        if (n == "initTestCase" || n == "cleanupTestCase" || n == "init" || n == "cleanup" || n.endsWith("_data")) continue;
        out.push_back(n.toStdString());
    }
    return out;
}

// The file of a "-o file,format" (or old-style "-o file") option, or nothing when it names the screen.
std::string fileOf(const std::string &value)
{
    const size_t comma = value.rfind(',');
    const std::string file = comma == std::string::npos ? value : value.substr(0, comma);
    return file == "-" ? std::string() : file;
}

// What the program says on its way out when something ends it with abort() (a fatal message, an exception nothing caught, a failed assertion): the class and the
// test function that were running. Windows ends such a program with exit code 3 and nothing else, and what QtTest had printed to the screen can be lost with it.
const char *runningClass = "";

void sayWhereItEnded(const char *how, const char *what)
{
    const char *function = QTest::currentTestFunction();
    std::fprintf(stderr, "ENDED BY %s%s%s: test class %s, test function %s\n", how, *what ? " " : "", what, *runningClass ? runningClass : "(none yet)",
                 function ? function : "(none: the class's set-up or clean-up, or between classes)");
    std::fflush(stderr);
}

void onAbortSignal(int)
{
    sayWhereItEnded("abort()", "");
    std::signal(SIGABRT, SIG_DFL);   // (abort() goes on to end the program as it always does)
}

void onTerminate()
{
    std::string what;
    try {
        if (std::current_exception()) throw;
    } catch (const std::exception &e) {
        what = std::string("an uncaught exception: ") + e.what();
    } catch (...) {
        what = "an uncaught exception of an unknown kind";
    }
    sayWhereItEnded("std::terminate", what.c_str());
    std::abort();
}

// Every run of QtTest opens its results file anew, so each class writes a file of its own that is
// added to the one the command line named as soon as the class is done.
void append(const std::string &from, const std::string &to)
{
    QFile in{QString::fromStdString(from)};
    if (!in.open(QIODevice::ReadOnly)) return;
    QFile out{QString::fromStdString(to)};
    if (out.open(QIODevice::WriteOnly | QIODevice::Append)) out.write(in.readAll());
    in.close();
    in.remove();
}

struct Weights {
    std::string name;
    std::vector<jptest::FunctionWeight> table;
    int defaultMs;
};

std::vector<Weights> &weightTables()
{
    static std::vector<Weights> tables;
    return tables;
}

// The functions of part k of n: every n-th one in declared order, or, for a class with a weight table, dealt heaviest first to the part with the least so far
// (the lower part number on a tie; every part computes the same deal from the same list, so the parts together run each function once).
std::vector<std::string> partOf(const std::string &className, const std::vector<std::string> &all, int k, int n)
{
    std::vector<std::string> out;
    const Weights *w = nullptr;
    for (const Weights &t : weightTables()) if (t.name == className) w = &t;
    if (!w) {
        for (size_t f = 0; f < all.size(); ++f)
            if (int(f % size_t(n)) == k - 1) out.push_back(all[f]);
        return out;
    }
    std::vector<long long> weight(all.size());
    for (size_t f = 0; f < all.size(); ++f) {
        weight[f] = w->defaultMs;
        for (const jptest::FunctionWeight &fw : w->table) if (all[f] == fw.name) weight[f] = fw.ms;
    }
    std::vector<size_t> order(all.size());
    for (size_t f = 0; f < order.size(); ++f) order[f] = f;
    std::stable_sort(order.begin(), order.end(), [&](size_t a, size_t b) { return weight[a] > weight[b]; });
    std::vector<long long> sum(size_t(n), 0);
    std::vector<bool> mine(all.size(), false);
    for (size_t f : order) {
        size_t p = 0;
        for (size_t q = 1; q < sum.size(); ++q) if (sum[q] < sum[p]) p = q;
        sum[p] += weight[f];
        if (int(p) == k - 1) mine[f] = true;
    }
    for (size_t f = 0; f < all.size(); ++f) if (mine[f]) out.push_back(all[f]);   // (declared order within the part)
    return out;
}

} // namespace

jptest::WeightsRegistrar::WeightsRegistrar(const char *className, const FunctionWeight *weights, int count, int defaultMs)
{
    weightTables().push_back({className, std::vector<FunctionWeight>(weights, weights + count), defaultMs});
}

jptest::Registrar::Registrar(const char *name, Factory make)
{
    registry().push_back({name, make});
}

int main(int argc, char *argv[])
{
    // (the file tools/ci_tests.sh waits for: taken out of the environment at once, so that a program this one starts, a test's child run of itself, does not write it too: Nov 23 2026 on the Mac the
    // child of CrunchStructModelTests wrote it in the middle of the run, and the run was taken for one that had ended)
    // (taken out of the environment, and written, by tests/endguard.h when the run is over: it ends a program that does not end)
    // A test function that runs every command of an app takes minutes, and on a loaded machine (a build running beside it) longer than QtTest's five: a slow run is not a hung one.
    if (!qEnvironmentVariableIsSet("QTEST_FUNCTION_TIMEOUT")) qputenv("QTEST_FUNCTION_TIMEOUT", "1500000");
    std::set_terminate(onTerminate);
    std::signal(SIGABRT, onAbortSignal);
    jptest::crashstack::install();
    std::vector<Entry> &classes = registry();
    std::sort(classes.begin(), classes.end(), [](const Entry &a, const Entry &b) { return a.name < b.name; });

    // Our own options first; the rest are QtTest's.
    std::vector<std::string> chosen, rest{argv[0]};
    bool list = false;
    // --part k/n: part k of n of every class's test functions (the k-th, the n+k-th, and so on), for a program of one big class that a machine with many
    // processors runs in n parts side by side (tools/ci_tests.sh). The names never go on a command line, which on Windows is too short for them.
    int partK = 0, partN = 0;
    for (int i = 1; i < argc; ++i) {
        const std::string a = argv[i];
        if (a == "--classes") list = true;
        else if (a == "--class" && i + 1 < argc) chosen.push_back(argv[++i]);
        else if (startsWith(a, "--class=")) chosen.push_back(a.substr(8));
        else if (a == "--part" && i + 1 < argc) {
            if (std::sscanf(argv[++i], "%d/%d", &partK, &partN) != 2 || partN < 1 || partK < 1 || partK > partN) {
                std::fprintf(stderr, "--part takes k/n with k from 1 to n\n");
                return 1;
            }
        }
        else rest.push_back(a);
    }
    if (list) {
        for (const Entry &c : classes) std::printf("%s\n", c.name.c_str());
        return 0;
    }
    for (const std::string &name : chosen) {
        if (std::none_of(classes.begin(), classes.end(), [&](const Entry &c) { return c.name == name; })) {
            std::fprintf(stderr, "Unknown test class: %s (--classes lists them)\n", name.c_str());
            return 1;
        }
    }

    std::vector<char *> restArgv;
    for (std::string &s : rest) restArgv.push_back(s.data());
    restArgv.push_back(nullptr);
    int restArgc = int(rest.size());
    TestApplication app(restArgc, restArgv.data());
    app.setAttribute(Qt::AA_Use96Dpi, true);
#ifdef JP_TESTS_LOAD_FONTS
    jp::initCore();
#endif

    // What QtTest was asked for: its options, the functions to run, and the results files.
    std::vector<std::string> options, functions;
    std::vector<std::string> results;   // the files of the -o options
    for (int i = 1; i < restArgc; ++i) {
        const std::string a = restArgv[i];
        if (a.empty() || a[0] != '-') {
            functions.push_back(a);
            continue;
        }
        options.push_back(a);
        if (takesValue(a) && i + 1 < restArgc) {
            std::string value = restArgv[++i];
            if (a == "-o") {
                const std::string file = fileOf(value);
                if (!file.empty()) {
                    results.push_back(file);
                    QFile truncate{QString::fromStdString(file)};
                    truncate.open(QIODevice::WriteOnly | QIODevice::Truncate);
                    value = file + ".part" + value.substr(file.size());
                }
            }
            options.push_back(value);
        }
    }
    const bool helpOnly = std::find(options.begin(), options.end(), "-help") != options.end();

    int failures = 0;
    std::vector<std::string> failed;
    std::vector<bool> found(functions.size(), functions.empty());
    for (const Entry &c : classes) {
        if (!chosen.empty() && std::find(chosen.begin(), chosen.end(), c.name) == chosen.end()) continue;
        runningClass = c.name.c_str();
        std::unique_ptr<QObject> object(c.make());
        std::vector<std::string> args{rest[0]};
        args.insert(args.end(), options.begin(), options.end());
        bool any = functions.empty();
        for (size_t f = 0; f < functions.size(); ++f) {
            if (!hasTestFunction(*object, functions[f])) continue;
            args.push_back(functions[f]);
            found[f] = true;
            any = true;
        }
        if (!any) continue;
        if (partN > 1 && functions.empty()) {
            const std::vector<std::string> all = testFunctions(*object);
            const size_t before = args.size();
            for (const std::string &name : partOf(c.name, all, partK, partN)) args.push_back(name);
            if (args.size() == before) continue;   // (nothing of this class is in this part)
        }
        std::vector<char *> cargv;
        for (std::string &s : args) cargv.push_back(s.data());
        cargv.push_back(nullptr);
        QElapsedTimer classClock;
        classClock.start();
        const int code = QTest::qExec(object.get(), int(args.size()), cargv.data());
        // (JP_CLASS_TIMES: the seconds of each class, which tools/ci_tests.sh prints, for the weights it deals the classes by)
        if (qEnvironmentVariableIsSet("JP_CLASS_TIMES")) std::fprintf(stderr, "CLASSTIME %s %lld\n", c.name.c_str(), static_cast<long long>(classClock.elapsed() / 1000));
        object.reset();
        runningClass = "";
        for (const std::string &file : results) append(file + ".part", file);
        if (code != 0) {
            failures += code > 0 ? code : 1;
            failed.push_back(c.name);
        }
        if (helpOnly) break;
    }
    for (size_t f = 0; f < functions.size(); ++f) {
        if (found[f]) continue;
        std::fprintf(stderr, "Unknown test function: '%s'\n", functions[f].c_str());
        ++failures;
    }
    // (a test run never changes the person's real settings)
    if (!jptest::settingsStayInTheRunsFolder()) {
        std::fprintf(stderr, "FAIL: the run touched the person's real settings\n");
        ++failures;
    }
    if (!failed.empty()) {
        std::fprintf(stderr, "Failed test classes:");
        for (const std::string &name : failed) std::fprintf(stderr, " %s", name.c_str());
        std::fprintf(stderr, "\n");
    }
    // (tools/ci_tests.sh waits for the file this writes, and for the program to end after it; a program still there after JP_END_WAIT_MS is ended, tests/endguard.h)
    const int code = std::min(failures, 127);
    jptest::endguard::finished(code);
    return code;
}
