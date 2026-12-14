#pragma once
// Compound File Binary format (the "OLE2" container that
// .pub files use): read every storage and stream with its class id, state
// bits and timestamps, and write a valid compound file back.

#include <QByteArray>
#include <QString>
#include <QStringList>
#include <QVector>

namespace jp::cfb {

struct Entry {
    enum Type { Storage = 1, Stream = 2, Root = 5 };
    Type type = Stream;
    QString name;
    QByteArray clsid;            // 16 bytes
    quint32 stateBits = 0;
    quint64 created = 0, modified = 0;
    QByteArray data;             // streams only
    QVector<int> children;       // indexes into File::entries (storages and root)
    bool childrenCut = false;    // the storage has entries below it that read() left out (it is nested past the depth read() follows)
};

struct File {
    QVector<Entry> entries;      // entries[0] is the root
    // Path lookup with '/' separators, e.g. "Quill/QuillSub/CONTENTS". -1 if absent.
    int find(const QString &path) const;
    QByteArray stream(const QString &path) const;
    bool setStream(const QString &path, const QByteArray &data);   // existing streams only
    QStringList streamPaths() const;
};

bool read(const QByteArray &bytes, File *out, QString *error = nullptr);
// The work of following sector chains on this thread since the program began, in sectors followed and table entries set aside to follow them: a count for tests of cost
// (a chain is followed once, not again for each stream that points at it).
qint64 chainWorkForTest();
// One stream ("Quill/QuillSub/CONTENTS") read straight from a file, touching
// only its sectors and the tables that find them.
QByteArray readStream(const QString &filePath, const QString &streamPath, QString *error = nullptr);
// The same for a compound file already in memory: only the tables and the stream's own sectors are looked at, and nothing of the rest is copied.
QByteArray readStream(const QByteArray &bytes, const QString &streamPath, QString *error = nullptr);
// The names of the entries directly under the root of a compound file, read from its directory alone (none for a file that is not one).
QStringList rootNames(const QString &filePath);

QByteArray write(const File &f);   // version 3 (512-byte sectors)

} // namespace jp::cfb
