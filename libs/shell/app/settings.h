#pragma once
// User preferences (stored with QSettings) and measurement units.

#include "core/export.h"
#include <QJsonArray>
#include <QLocale>
#include <QObject>
#include <QSettings>
#include <algorithm>
#include <QString>
#include <QStringList>

namespace jp {

enum class Unit { Inch, Centimeter, Millimeter, Point, Pica };

// The unit a region measures pages in, until Options sets one: inches where
// it measures in inches (the United States), else centimeters, as is usual.
Unit defaultUnit(const QLocale &region);

// Whether a new document starts on a Letter page in a region (the United
// States, Canada, and a few countries beside them); everywhere else on A4.
bool usesLetterPaper(const QLocale &region);

// Keeps this run's settings and data out of the person's own. Called at the start of every app's main(), once the application object is made. A run is kept apart when
// JP_SETTINGS_FOLDER is set (a test program sets it, to a folder of its own, for the programs it starts), when JP_TESTING is set, or when it is a --screenshot:
// - the settings, and the data, cache, and state folders (recovery copies, versions, templates, defaults, the crash report), are kept in that folder, or in a temporary one
//   made only then, which goes away at the end;
// - a screenshot without JP_TESTING starts from a copy of the person's settings files, so it looks as the person's program does, and what it opens or changes stays in the copy.
// A run that cannot be kept apart (no folder can be made) says so and stops with an error; it never goes on with the person's own. Any other run is not touched.
// Returns the folder used, or nothing when the run is the person's.
JO_COMMON_EXPORT QString keepSettingsApart();
// Whether keepSettingsApart() has kept this run apart (a run that is must not move or migrate the person's old files).
JO_COMMON_EXPORT bool settingsKeptApart();

// For an app that kept its settings and files under another name: copies
// the keys `to` lacks, and moves the folder unless `to` already exists.
void copyMissingSettings(const QSettings &from, QSettings &to);
bool moveDataFolder(const QString &from, const QString &to);

// Whether a setting belongs to the whole suite rather than one app: the
// theme, the language, the name and initials of the person using it, the
// updates (setup installs every app at once), the Security choices (what a file may reach out to), the speed and voice of Read Aloud, the stand-ins chosen for missing fonts, whether to send statistics,
// and the random id those statistics are sent under. Those are kept in the
// suite's own store, so a choice made in one app holds in all of them;
// everything else stays with the app (the statistics' counts too).
bool suiteWide(const QString &key);
// Copies the suite-wide settings an app kept itself (before there was a
// suite store) that the suite store doesn't have yet (setup may already have
// written the statistics choice there), the first time. The app's copies
// stay, for an older version that reads them.
void moveToSuite(QSettings &app, QSettings &suite);

// Options > Save, the same in every app: the file kind a new document is saved as (the suffix of one of the app's own kinds, such as "docx"; empty until one is chosen), the
// folder Save As and Open start in (the one Options names when it is there, else the Documents folder), and where Open starts: the default folder when one is named, else the
// folder the last file was opened from.
QString defaultSaveFormat();
// Whether a default folder can be used: one on another computer as it is given (never looked at), a local one when it is there.
bool defaultFolderUsable(const QString &folder);
QString defaultFolder();
QString openFolder();
// Where a picture is looked for: the folder the last picture came from, else the Pictures folder of this computer, and where there is none the default folder (never the folder the program was started in).
QString picturesFolder();
// The folder a picture was just taken from, kept for the next time.
void rememberPicturesFolder(const QString &picture);

// "Check spelling as you type", one choice for every app and window. Kept in the suite's store;
// the old per-app keys (JeffWrite's and JeffCrunch's) are read once, so a choice of "off" stays off.
bool spellAsYouType();
void setSpellAsYouType(bool on);
// "Detect the language as you type" (JeffWrite): a paragraph typed in another language than the document's is marked as that language. One choice for every window; on unless turned off.
bool detectLanguageAsYouType();
void setDetectLanguageAsYouType(bool on);
void migrateSpellSetting(QSettings &app, QSettings &suite);
// "Show Mini Toolbar on selection": whether the small formatting bar floats by selected text (and by cells, in JeffCrunch). One choice for every app; on unless turned off.
bool miniToolbarOnSelection();
void setMiniToolbarOnSelection(bool on);
// Tells every bar of this app, at once, when the choice changes (a bar that shows goes when it is turned off).
class JO_COMMON_EXPORT MiniToolbarSettingNotifier : public QObject {
    Q_OBJECT
public:
    static MiniToolbarSettingNotifier &get();
Q_SIGNALS:
    void changed(bool on);
};
// Tells every open window of this app, at once, when the choice changes.
class JO_COMMON_EXPORT SpellSettingNotifier : public QObject {
    Q_OBJECT
public:
    static SpellSettingNotifier &get();
Q_SIGNALS:
    void changed(bool on);
};

// Snap to Grid and Snap to Shape (an app's commands for dragging objects, kept for the person): every open window of this app hears a change at once and shows the choices as they now are.
class JO_COMMON_EXPORT ObjectSnapNotifier : public QObject {
    Q_OBJECT
public:
    static ObjectSnapNotifier &get();
Q_SIGNALS:
    void changed();
};

// How often the automatic recovery information is saved (Options > Save): every window of every app hears a change at once (see recovery::followInterval).
class JO_COMMON_EXPORT AutoRecoverNotifier : public QObject {
    Q_OBJECT
public:
    static AutoRecoverNotifier &get();
Q_SIGNALS:
    void changed(int minutes);
};

// "Check grammar as you type": the same, a second choice beside the first (libs/shell/app/grammar.h). On until it is turned off.
bool grammarAsYouType();
void setGrammarAsYouType(bool on);
// Which kinds of issue the grammar check looks for: a bit for each GrammarIssue::Kind (grammar::kindBit). Every kind but style until the person chooses (Options > Proofing >
// Grammar settings), and the same for every app and window.
quint32 grammarKinds();
void setGrammarKinds(quint32 kinds);
class JO_COMMON_EXPORT GrammarSettingNotifier : public QObject {
    Q_OBJECT
public:
    static GrammarSettingNotifier &get();
Q_SIGNALS:
    void changed(bool on);
    void kindsChanged(quint32 kinds);
};

class Settings {
public:
    static Settings &get();

    Unit unit() const { return m_unit; }
    void setUnit(Unit u);
    QString unitSuffix() const;
    double toUnit(double pt) const;
    double fromUnit(double v) const;
    QString format(double pt, int decimals = 3) const;   // "8.125\"", trailing zeros dropped
    QString formatPair(double x, double y) const;        // "1\", 1.25\"" ("1\"; 1,25\"" where the decimal mark is a comma)
    bool parse(const QString &text, double *pt) const;   // accepts any unit suffix

    QStringList recentFiles() const;
    void addRecentFile(const QString &path);
    void removeRecentFile(const QString &path);
    QStringList pinnedFiles() const;
    void setPinned(const QString &path, bool pinned);

    // Page sizes the user created: each {"name", "setup" (a page setup)}.
    QJsonArray customPageSizes() const;
    void setCustomPageSizes(const QJsonArray &sizes);

    // From the app's store, or the suite's for a suite-wide key.
    QVariant value(const QString &key, const QVariant &def = QVariant()) const { return store(key).value(key, def); }
    void setValue(const QString &key, const QVariant &v) { store(key).setValue(key, v); }
    void remove(const QString &key) { store(key).remove(key); }

    // Writes what's pending and reads what another app changed meanwhile
    // (a choice made in one stays unseen by a running other until then).
    void sync() { m_s.sync(); m_suite.sync(); }

    QString userName() const;
    int autoRecoverMinutes() const { return std::clamp(m_s.value("save/autoRecoverMinutes", 10).toInt(), 1, 120); }   // (the range Options offers: a hand-edited value never overflows a timer)
    double nudge() const { return m_s.value("edit/nudge", 9.0).toDouble(); }   // points (0.125 in)

private:
    Settings();
    QSettings &store(const QString &key) { return suiteWide(key) ? m_suite : m_s; }
    const QSettings &store(const QString &key) const { return suiteWide(key) ? m_suite : m_s; }
    QSettings m_s;       // this app's
    QSettings m_suite;   // the whole suite's
    Unit m_unit = Unit::Inch;
};

} // namespace jp
