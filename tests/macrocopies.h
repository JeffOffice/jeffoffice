#pragma once
// What the tests of "a kept macro project is in every copy" share: a project made here (never a file made by another program), and the check that a package holds it as it was.

#include "office/macroparts.h"
#include "office/package.h"

#include <QApplication>
#include <QByteArray>
#include <QDialog>
#include <QDir>
#include <QLabel>
#include <QStandardPaths>
#include <QString>
#include <QStringList>
#include <QTimer>
#include <QtTest>

#include <functional>

namespace jptest {

// Bytes that must come back as they went: they begin as a compound file does, and are not one.
inline QByteArray macroProjectBytes() { return QByteArray("\xD0\xCF\x11\xE0 macro project bytes that must come back as they went \x00\x01\x02\xFF", 60); }

// The package holds the project byte for byte, with the type of a project, a link from the main part, and the main part's macro-enabled type; returns what is wrong, empty when nothing is.
inline QString macroProjectProblem(const QByteArray &zip, const QString &projectPart)
{
    jp::office::Package p;
    QString why;
    if (!p.read(zip, &why)) return QStringLiteral("not a package: ") + why;
    if (!p.hasPart(projectPart)) return QStringLiteral("no project part ") + projectPart;
    if (p.part(projectPart) != macroProjectBytes()) return QStringLiteral("the project's bytes changed");
    if (p.contentType(projectPart) != QLatin1String("application/vnd.ms-office.vbaProject")) return QStringLiteral("the project's type is ") + p.contentType(projectPart);
    if (p.relationshipsOfType(p.mainPart(), QStringLiteral("/vbaProject")).isEmpty()) return QStringLiteral("the main part does not link to the project");
    if (!jp::office::isMacroMainType(p.contentType(p.mainPart()))) return QStringLiteral("the main part is the plain kind: ") + p.contentType(p.mainPart());
    return QString();
}

// The copies that Version History's "open a copy" made of kept versions: the files in the program's cache folder for them that end in `ending` (with the dot).
inline QStringList versionCopiesEndingIn(const QString &ending)
{
    QStringList out;
    const QString dir = QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/versions");
    for (const QFileInfo &f : QDir(dir).entryInfoList(QDir::Files))
        if (f.fileName().endsWith(ending)) out << f.absoluteFilePath();
    return out;
}

// Runs `openBox` (which opens the Make an Email box and returns when it closes), looks every 20 ms for the box, reads the note about macros it shows (empty when the note is hidden), and
// closes the box with Cancel. False when no box with the note label was seen.
inline bool emailBoxMacrosNote(const std::function<void()> &openBox, QString *shown)
{
    bool seen = false;
    QTimer poll;
    poll.setInterval(20);
    QObject::connect(&poll, &QTimer::timeout, &poll, [&] {
        for (QWidget *top : QApplication::topLevelWidgets()) {
            auto *d = qobject_cast<QDialog *>(top);
            auto *note = d ? d->findChild<QLabel *>(QStringLiteral("emailMacrosNote")) : nullptr;
            if (!note) continue;
            seen = true;
            *shown = note->isVisibleTo(d) ? note->text() : QString();
            poll.stop();
            d->reject();
            return;
        }
    });
    poll.start();
    openBox();
    return seen;
}

} // namespace jptest
