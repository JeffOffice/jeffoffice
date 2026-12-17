#include "app/settings.h"
#include "app/shutdown.h"

#include "core/appinfo.h"
#include "core/remotepath.h"
#include "grammar/grammarrules.h"
#include <algorithm>

#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QLocale>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QCoreApplication>
#include <cstdio>
#include <cstdlib>
#include <memory>

namespace jp {

Settings &Settings::get()
{
    // (made with new and never deleted, see app/shutdown.h: a QSettings that is destroyed at the end of the program locks against every thread; what is changed is written by the step)
    static Settings *s = [] {
        auto *made = new Settings;
        // (written on a thread of its own and waited for at most the time given: a settings store that is locked or slow (a file on a network drive, the registry) must not keep the program from ending; when the
        // wait runs out, the thread is let go of and counted, and the program leaves without destroying statics, app/shutdown.h. The one that is waited for is the only one using the settings by then)
        addLastShutdownStep([made](int budgetMs) { return runWithinTime([made] { made->sync(); }, budgetMs) ? 0 : 1; });
        return made;
    }();
    return *s;
}

void copyMissingSettings(const QSettings &from, QSettings &to)
{
    for (const QString &key : from.allKeys())
        if (!to.contains(key)) to.setValue(key, from.value(key));
}

bool moveDataFolder(const QString &from, const QString &to)
{
    if (!QFileInfo(from).isDir() || QFileInfo::exists(to)) return false;
    QDir().mkpath(QFileInfo(to).path());
    if (QDir().rename(from, to)) return true;
    // Another drive, or a file held open: copy, and leave the old folder.
    QDirIterator it(from, QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    bool ok = QDir().mkpath(to);
    while (it.hasNext()) {
        const QFileInfo fi = it.nextFileInfo();
        const QString dest = to + QLatin1Char('/') + QDir(from).relativeFilePath(fi.filePath());
        ok = (fi.isDir() ? QDir().mkpath(dest) : QFile::copy(fi.filePath(), dest)) && ok;
    }
    return ok;
}

bool suiteWide(const QString &key)
{
    static const QStringList keys = {QStringLiteral("ui/theme"), QStringLiteral("ui/language"), QStringLiteral("user/name"),
                                     QStringLiteral("user/initials"), QStringLiteral("telemetry/enabled"), QStringLiteral("telemetry/install"),
                                     QStringLiteral("proof/checkAsYouType"), QStringLiteral("proof/checkGrammarAsYouType"), QStringLiteral("proof/grammarKinds"), QStringLiteral("speech/speed"), QStringLiteral("speech/voice"), QStringLiteral("ui/miniToolbarOnSelection")};
    return key.startsWith(QLatin1String("updates/")) || key.startsWith(QLatin1String("trust/")) || key.startsWith(QLatin1String("fonts/replace/")) || keys.contains(key);
}

void moveToSuite(QSettings &app, QSettings &suite)
{
    const QString marker = QStringLiteral("migration/suite");
    if (!app.value(marker).toBool()) {
        for (const QString &key : app.allKeys())
            if (suiteWide(key) && !suite.contains(key)) suite.setValue(key, app.value(key));
        app.setValue(marker, true);
    }
    // The statistics' install id joined the suite later (JeffDeck sends the same one), so an app that had moved its keys
    // already brings its id over now. It moves rather than copies: turning statistics off clears the suite's, and no
    // copy of the id stays where that can't reach it.
    const QString install = QStringLiteral("telemetry/install"), idMarker = QStringLiteral("migration/suiteInstall");
    if (app.value(idMarker).toBool()) return;
    if (app.contains(install)) {
        if (!suite.contains(install)) suite.setValue(install, app.value(install));
        app.remove(install);
    }
    app.setValue(idMarker, true);
}

void migrateSpellSetting(QSettings &app, QSettings &suite)
{
    const QString marker = QStringLiteral("migration/spellSetting"), key = QStringLiteral("proof/checkAsYouType");
    if (app.value(marker).toBool()) return;
    // Off in the old key of JeffCrunch or JeffWrite: off in the shared one, unless a choice was made there already.
    if (!suite.contains(key))
        for (const char *old : {"proof/spellAsYouType", "proof/asYouType"})
            if (app.contains(QLatin1String(old)) && !app.value(QLatin1String(old)).toBool()) suite.setValue(key, false);
    app.setValue(marker, true);
}

SpellSettingNotifier &SpellSettingNotifier::get()
{
    static SpellSettingNotifier *n = new SpellSettingNotifier;   // (never deleted: app/shutdown.h)
    return *n;
}

ObjectSnapNotifier &ObjectSnapNotifier::get()
{
    static ObjectSnapNotifier *n = new ObjectSnapNotifier;   // (never deleted: app/shutdown.h)
    return *n;
}

AutoRecoverNotifier &AutoRecoverNotifier::get()
{
    static AutoRecoverNotifier *n = new AutoRecoverNotifier;   // (never deleted: app/shutdown.h)
    return *n;
}

QString defaultSaveFormat() { return Settings::get().value(QStringLiteral("save/format")).toString(); }

bool defaultFolderUsable(const QString &folder)
{
    // (a folder on another computer is not looked at: that would send the person's credentials there; the file dialog says if it is gone)
    return !folder.isEmpty() && (isOnAnotherComputer(folder) || QDir(folder).exists());
}

QString defaultFolder()
{
    const QString chosen = Settings::get().value(QStringLiteral("dirs/default")).toString();
    if (defaultFolderUsable(chosen)) return chosen;
    return QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation);
}

QString openFolder()
{
    const QString chosen = Settings::get().value(QStringLiteral("dirs/default")).toString();
    if (defaultFolderUsable(chosen)) return chosen;
    return Settings::get().value(QStringLiteral("dirs/open"), defaultFolder()).toString();
}

QString picturesFolder()
{
    const QString chosen = Settings::get().value(QStringLiteral("dirs/pictures")).toString();
    if (defaultFolderUsable(chosen)) return chosen;
    const QString pictures = QStandardPaths::writableLocation(QStandardPaths::PicturesLocation);
    return !pictures.isEmpty() && QDir(pictures).exists() ? pictures : defaultFolder();
}

void rememberPicturesFolder(const QString &picture)
{
    if (!picture.isEmpty()) Settings::get().setValue(QStringLiteral("dirs/pictures"), QFileInfo(picture).absolutePath());
}

bool spellAsYouType() { return Settings::get().value(QStringLiteral("proof/checkAsYouType"), true).toBool(); }

void setSpellAsYouType(bool on)
{
    if (spellAsYouType() == on) return;
    Settings::get().setValue(QStringLiteral("proof/checkAsYouType"), on);
    Q_EMIT SpellSettingNotifier::get().changed(on);
}

bool detectLanguageAsYouType() { return Settings::get().value(QStringLiteral("proof/detectLanguage"), true).toBool(); }

void setDetectLanguageAsYouType(bool on) { Settings::get().setValue(QStringLiteral("proof/detectLanguage"), on); }

bool miniToolbarOnSelection() { return Settings::get().value(QStringLiteral("ui/miniToolbarOnSelection"), true).toBool(); }

void setMiniToolbarOnSelection(bool on)
{
    Settings::get().setValue(QStringLiteral("ui/miniToolbarOnSelection"), on);
    Q_EMIT MiniToolbarSettingNotifier::get().changed(on);
}

MiniToolbarSettingNotifier &MiniToolbarSettingNotifier::get()
{
    static MiniToolbarSettingNotifier *n = new MiniToolbarSettingNotifier;   // (never deleted: app/shutdown.h)
    return *n;
}

GrammarSettingNotifier &GrammarSettingNotifier::get()
{
    static GrammarSettingNotifier *n = new GrammarSettingNotifier;   // (never deleted: app/shutdown.h)
    return *n;
}

bool grammarAsYouType() { return Settings::get().value(QStringLiteral("proof/checkGrammarAsYouType"), true).toBool(); }

void setGrammarAsYouType(bool on)
{
    if (grammarAsYouType() == on) return;
    Settings::get().setValue(QStringLiteral("proof/checkGrammarAsYouType"), on);
    Q_EMIT GrammarSettingNotifier::get().changed(on);
}

quint32 grammarKinds() { return Settings::get().value(QStringLiteral("proof/grammarKinds"), uint(grammar::kDefaultKinds)).toUInt(); }

void setGrammarKinds(quint32 kinds)
{
    if (grammarKinds() == kinds) return;
    Settings::get().setValue(QStringLiteral("proof/grammarKinds"), uint(kinds));
    Q_EMIT GrammarSettingNotifier::get().kindsChanged(kinds);
}

Unit defaultUnit(const QLocale &region)
{
    return region.measurementSystem() == QLocale::ImperialUSSystem ? Unit::Inch : Unit::Centimeter;
}

bool usesLetterPaper(const QLocale &region)
{
    static const QList<QLocale::Territory> letter = {QLocale::UnitedStates, QLocale::Canada,     QLocale::Mexico,   QLocale::Philippines, QLocale::Colombia,
                                                     QLocale::Chile,        QLocale::Venezuela,  QLocale::CostaRica, QLocale::Guatemala,   QLocale::Panama,
                                                     QLocale::DominicanRepublic, QLocale::ElSalvador, QLocale::Nicaragua, QLocale::Honduras, QLocale::PuertoRico};
    return letter.contains(region.territory());
}

namespace {
QString keptApart;
std::unique_ptr<QTemporaryDir> temporaryRoot;   // (taken away again when the program ends)

// A run that was asked to keep apart from the person's data and cannot do it stops: it never goes on with the person's own.
[[noreturn]] void cannotKeepApart(const QString &why)
{
    std::fprintf(stderr, "Cannot keep this run's settings apart from the person's: %s\n", qPrintable(why));
    std::exit(1);
}
} // namespace

bool settingsKeptApart() { return !keptApart.isEmpty(); }

QString keepSettingsApart()
{
    if (!keptApart.isEmpty()) return keptApart;
    const bool named = qEnvironmentVariableIsSet("JP_SETTINGS_FOLDER");
    const bool testing = qEnvironmentVariableIsSet("JP_TESTING");
    const QStringList args = QCoreApplication::arguments();
    const bool shot = std::any_of(args.begin(), args.end(), [](const QString &a) { return a == QLatin1String("--screenshot") || a.startsWith(QLatin1String("--screenshot=")); });
    if (!named && !testing && !shot) return {};   // (a normal launch: no folder is made)
    QString folder = qEnvironmentVariable("JP_SETTINGS_FOLDER");
    // (the person's settings folder, found before the settings are moved: after, it would be this run's own)
    const QString real = QFileInfo(QSettings(QSettings::IniFormat, QSettings::UserScope, QStringLiteral("JeffOffice"), QStringLiteral("JeffOffice")).fileName()).absolutePath();
    if (folder.isEmpty()) {
        temporaryRoot = std::make_unique<QTemporaryDir>();
        if (!temporaryRoot->isValid()) cannotKeepApart(QStringLiteral("no temporary folder"));
        folder = temporaryRoot->path();
    }
    for (const QString &sub : {QString(), QStringLiteral("data"), QStringLiteral("cache"), QStringLiteral("state")})
        if (!QDir().mkpath(folder + (sub.isEmpty() ? QString() : QLatin1Char('/') + sub))) cannotKeepApart(QStringLiteral("cannot make ") + folder);
    // A screenshot (not a test run) starts from a copy of the person's settings files (where they are files: not the registry or the preferences), in the folder of the organization's name where Qt reads them, so the picture looks as the person's
    // program does; what the run opens or changes stays in the copy.
    if (shot && !testing && !named) {
        const QString org = QFileInfo(real).fileName();
        const QString into = folder + QLatin1Char('/') + org;
        if (!QDir().mkpath(into)) cannotKeepApart(QStringLiteral("cannot make ") + into);
        for (const QFileInfo &fi : QDir(real).entryInfoList({QStringLiteral("*.conf"), QStringLiteral("*.ini")}, QDir::Files)) QFile::copy(fi.absoluteFilePath(), into + QLatin1Char('/') + fi.fileName());
    }
#if !(defined(Q_OS_UNIX) && !defined(Q_OS_MACOS))
    QSettings::setDefaultFormat(QSettings::IniFormat);   // (where the system's own store is the registry or the preferences, the run keeps its settings in files)
#endif
    QSettings::setPath(QSettings::NativeFormat, QSettings::UserScope, folder);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, folder);
    // The data, cache, and state folders (recovery copies, versions, templates, defaults, dictionaries, the crash report, translation models) go the same way.
#if defined(Q_OS_UNIX) && !defined(Q_OS_MACOS)
    qputenv("XDG_DATA_HOME", (folder + QStringLiteral("/data")).toUtf8());
    qputenv("XDG_CACHE_HOME", (folder + QStringLiteral("/cache")).toUtf8());
    qputenv("XDG_STATE_HOME", (folder + QStringLiteral("/state")).toUtf8());
#else
    // (the system's own folders cannot be moved by the environment: Qt's test folders are named apart from the person's)
    QStandardPaths::setTestModeEnabled(true);
#endif
    keptApart = folder;
    return keptApart;
}

Settings::Settings()
    // (in the system's own store: QSettings::defaultFormat() is it, except in a test run, which keeps its settings in files of its own)
    : m_s(QSettings::defaultFormat(), QSettings::UserScope, appInfo().organization, appInfo().name), m_suite(QSettings::defaultFormat(), QSettings::UserScope, appInfo().organization, QStringLiteral("JeffOffice"))
{
    moveToSuite(m_s, m_suite);
    migrateSpellSetting(m_s, m_suite);
    m_unit = Unit(m_s.value("units", int(defaultUnit(QLocale::system()))).toInt());
}

void Settings::setUnit(Unit u)
{
    m_unit = u;
    m_s.setValue("units", int(u));
}

QString Settings::unitSuffix() const
{
    switch (m_unit) {
    case Unit::Inch: return QStringLiteral("\"");
    case Unit::Centimeter: return QStringLiteral(" cm");
    case Unit::Millimeter: return QStringLiteral(" mm");
    case Unit::Point: return QStringLiteral(" pt");
    case Unit::Pica: return QStringLiteral(" pi");
    }
    return {};
}

static double perPoint(Unit u)
{
    switch (u) {
    case Unit::Inch: return 1.0 / 72.0;
    case Unit::Centimeter: return 2.54 / 72.0;
    case Unit::Millimeter: return 25.4 / 72.0;
    case Unit::Point: return 1.0;
    case Unit::Pica: return 1.0 / 12.0;
    }
    return 1.0;
}

double Settings::toUnit(double pt) const { return pt * perPoint(m_unit); }
double Settings::fromUnit(double v) const { return v / perPoint(m_unit); }

QString Settings::format(double pt, int decimals) const
{
    QString n = QString::number(toUnit(pt), 'f', decimals);
    if (n.contains('.')) { while (n.endsWith('0')) n.chop(1); if (n.endsWith('.')) n.chop(1); }
    // with the computer's own decimal mark, as the number boxes beside it show theirs
    return n.replace(QLatin1Char('.'), QLocale().decimalPoint()) + unitSuffix();
}

QString Settings::formatPair(double x, double y) const
{
    const QString between = QLocale().decimalPoint() == QStringLiteral(",") ? QStringLiteral("; ") : QStringLiteral(", ");
    return format(x) + between + format(y);
}

bool Settings::parse(const QString &text, double *pt) const
{
    static const QRegularExpression re(QStringLiteral("^\\s*(-?[0-9]*\\.?[0-9]+)\\s*(\"|in|inch|inches|cm|mm|pt|pi|px)?\\s*$"),
                                       QRegularExpression::CaseInsensitiveOption);
    // the computer's decimal mark or a period, whichever was typed
    QString t = text;
    const QString mark = QLocale().decimalPoint();
    if (mark != QStringLiteral(".")) t.replace(mark, QStringLiteral("."));
    const auto m = re.match(t);
    if (!m.hasMatch()) return false;
    const double v = m.captured(1).toDouble();
    const QString u = m.captured(2).toLower();
    Unit unit = m_unit;
    if (u == "\"" || u.startsWith("in")) unit = Unit::Inch;
    else if (u == "cm") unit = Unit::Centimeter;
    else if (u == "mm") unit = Unit::Millimeter;
    else if (u == "pt") unit = Unit::Point;
    else if (u == "pi") unit = Unit::Pica;
    else if (u == "px") { *pt = v * 0.75; return true; }
    *pt = v / perPoint(unit);
    return true;
}

QStringList Settings::recentFiles() const { return m_s.value("recent").toStringList(); }

QJsonArray Settings::customPageSizes() const
{
    return QJsonDocument::fromJson(m_s.value("pageSizes/custom").toByteArray()).array();
}

void Settings::setCustomPageSizes(const QJsonArray &sizes)
{
    m_s.setValue("pageSizes/custom", QJsonDocument(sizes).toJson(QJsonDocument::Compact));
}

void Settings::addRecentFile(const QString &path)
{
    QStringList l = recentFiles();
    l.removeAll(path);
    l.prepend(path);
    const int keep = std::clamp(m_s.value("recentCount", 25).toInt(), 0, 50);   // (the range the Options box allows: a hand-edited file may hold any number)
    while (l.size() > keep) l.removeLast();
    m_s.setValue("recent", l);
}

void Settings::removeRecentFile(const QString &path)
{
    QStringList l = recentFiles();
    l.removeAll(path);
    m_s.setValue("recent", l);
}

QStringList Settings::pinnedFiles() const { return m_s.value("pinned").toStringList(); }

void Settings::setPinned(const QString &path, bool pinned)
{
    QStringList l = pinnedFiles();
    l.removeAll(path);
    if (pinned) l.prepend(path);
    m_s.setValue("pinned", l);
}

QString Settings::userName() const
{
    QString n = value(QStringLiteral("user/name")).toString();
    if (n.isEmpty()) n = qEnvironmentVariable("USER", qEnvironmentVariable("USERNAME"));
    return n;
}

} // namespace jp
