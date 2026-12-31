#pragma once
// Keeps the shared library of saved blocks (where a person's own equations live) in a folder of a test's own, and puts back what was set before, never the person's real folder:
// the folder every test begins in is one made once for the program, so the "previous" path is always a temporary one. Every test that builds an equation gallery menu or saves an
// equation makes one of these first.

#include "io/blocklibrary.h"

#include <QTemporaryDir>

struct OwnGalleryFolder {
    // (a temporary folder of the whole program, in which the library is kept until a test gives it another)
    static QString &redirected()
    {
        static QTemporaryDir base;
        static QString path = [] {
            const QString p = base.filePath(QStringLiteral("base.jblocks"));
            jp::BlockLibrary::setSharedPath(p);
            return p;
        }();
        return path;
    }
    QTemporaryDir dir;
    QString previous;
    OwnGalleryFolder() : previous(redirected())
    {
        redirected() = file();
        jp::BlockLibrary::setSharedPath(file());
    }
    ~OwnGalleryFolder()
    {
        redirected() = previous;
        jp::BlockLibrary::setSharedPath(previous);
    }
    QString file() const { return dir.filePath(QStringLiteral("own.jblocks")); }
};
