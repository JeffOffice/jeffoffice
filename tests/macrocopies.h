#pragma once
// What the tests of "a kept macro project is in every copy" share: a project made here (never a file made by another program), and the check that a package holds it as it was.

#include "office/macroparts.h"
#include "office/package.h"

#include <QByteArray>
#include <QString>
#include <QtTest>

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

} // namespace jptest
