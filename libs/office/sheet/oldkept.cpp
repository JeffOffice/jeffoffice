#include "sheet/oldkept.h"

#include "office/macroparts.h"
#include "ole/embedobj.h"

#include <QCoreApplication>
#include <QSet>

#include <functional>

namespace jp::office::sheet {

namespace {

using jp::cfb::Entry;
using jp::cfb::File;

bool isProjectName(const QString &name) { return name.compare(QLatin1String(kOldProjectStorage), Qt::CaseInsensitive) == 0; }

bool isObjectName(const QString &name)
{
    if (name.size() != 11 || !name.startsWith(QLatin1String("MBD"), Qt::CaseInsensitive)) return false;
    for (int i = 3; i < 11; ++i)
        if (!name[i].isDigit() && !(name[i].toLower() >= QLatin1Char('a') && name[i].toLower() <= QLatin1Char('f'))) return false;
    return true;
}

// The entries and the bytes of the streams under one entry (itself counted), stopping as soon as either passes what is allowed.
void measure(const File &file, int at, qint64 *entries, qint64 *bytes, qint64 mostEntries, qint64 mostBytes)
{
    if (*entries > mostEntries || *bytes > mostBytes) return;
    ++*entries;
    *bytes += file.entries[at].data.size();
    for (int c : file.entries[at].children) measure(file, c, entries, bytes, mostEntries, mostBytes);
}

int copySubtree(const File &from, int at, File *to)
{
    const int index = int(to->entries.size());
    Entry e = from.entries[at];
    const QVector<int> children = e.children;
    e.children.clear();
    to->entries << e;
    for (int c : children) {
        const int copy = copySubtree(from, c, to);
        to->entries[index].children << copy;
    }
    return index;
}

// Whether any storage under one entry (itself counted) has entries below it that the reader of compound files left out for being nested too deep.
bool anyCut(const File &file, int at)
{
    if (file.entries[at].childrenCut) return true;
    for (int c : file.entries[at].children)
        if (anyCut(file, c)) return true;
    return false;
}

} // namespace

bool OldKept::hasProject() const
{
    if (tree.entries.isEmpty()) return false;
    for (int c : tree.entries[0].children)
        if (isProjectName(tree.entries[c].name)) return true;
    return false;
}

bool isKeptStorageName(const QString &name) { return isProjectName(name); }

bool isObjectStorageName(const QString &name) { return isObjectName(name); }

qint64 objectStorageKey(const QString &name)
{
    if (!isObjectName(name)) return -1;
    bool ok = false;
    const qint64 key = name.mid(3).toLongLong(&ok, 16);
    return ok ? key : -1;
}

bool isLinkedObjectName(const QString &name)
{
    if (name.size() != 11 || !name.startsWith(QLatin1String("LNK"), Qt::CaseInsensitive)) return false;
    for (int i = 3; i < 11; ++i)
        if (!name[i].isDigit() && !(name[i].toLower() >= QLatin1Char('a') && name[i].toLower() <= QLatin1Char('f'))) return false;
    return true;
}

bool isControlsStreamName(const QString &name) { return name.compare(QLatin1String("Ctls"), Qt::CaseInsensitive) == 0; }

namespace {

// The program ID in a CompObj stream (section 2.3.7 of the object linking specification): a header of 28 bytes, the user type, the clipboard format, then a string that is the program ID. Each length is
// checked against the bytes there are; a text that is not a plausible ID (printable, at most 255 characters) is none.
QString compObjProgId(const QByteArray &d)
{
    qsizetype at = 28;
    const auto u32 = [&](qsizetype o) -> qint64 { return o >= 0 && o + 4 <= d.size() ? qint64(quint8(d[o])) | (qint64(quint8(d[o + 1])) << 8) | (qint64(quint8(d[o + 2])) << 16) | (qint64(quint8(d[o + 3])) << 24) : -1; };
    const auto skipString = [&]() -> bool {
        const qint64 n = u32(at);
        if (n < 0 || n > 65535 || at + 4 + n > d.size()) return false;
        at += qsizetype(4 + n);
        return true;
    };
    if (d.size() < 32 || !skipString()) return QString();   // (the user type)
    const qint64 clip = u32(at);
    if (clip < 0) return QString();
    if (clip == 0) at += 4;
    else if (clip == 0xFFFFFFFFLL || clip == 0xFFFFFFFELL) at += 8;
    else if (!skipString()) return QString();
    const qint64 n = u32(at);
    if (n < 2 || n > 256 || at + 4 + n > d.size()) return QString();
    QString id = QString::fromLatin1(d.constData() + at + 4, int(n)).section(QChar(0), 0, 0).trimmed();
    if (id.isEmpty() || id.size() > 255) return QString();
    for (const QChar c : id)
        if (c.unicode() < 0x20 || c.unicode() > 0x7E) return QString();
    return id;
}

} // namespace

OldObject oldObjectOf(const File &container, int at)
{
    OldObject out;
    if (at <= 0 || at >= container.entries.size() || container.entries[at].type != Entry::Storage) return out;
    qint64 entries = 0, bytes = 0;
    measure(container, at, &entries, &bytes, ole::limits().packageEntries, ole::limits().objectBytes);
    if (entries > ole::limits().packageEntries || bytes > ole::limits().objectBytes) return out;
    if (anyCut(container, at)) return out;   // (an object with part of it left out is not the object the file had)
    File file;
    const int root = copySubtree(container, at, &file);
    file.entries[root].type = Entry::Root;
    file.entries[root].name = QStringLiteral("Root Entry");
    for (int c : file.entries[root].children)
        if (file.entries[c].type == Entry::Stream && file.entries[c].name == QString(QChar(1)) + QStringLiteral("CompObj")) out.progId = compObjProgId(file.entries[c].data);
    const QByteArray made = jp::cfb::write(file);
    if (made.size() > ole::limits().objectBytes) return OldObject();
    out.bytes = made;
    return out;
}

QString macrosNotKeptText() { return QCoreApplication::translate("Sheet", "macros (they could not be kept)"); }

bool isCodeName(const QString &name)
{
    if (name.isEmpty() || name.size() > 31 || !name[0].isLetter()) return false;
    for (const QChar c : name)
        if (!c.isLetterOrNumber() && c != QLatin1Char('_')) return false;
    return true;
}

QStringList uniqueCodeNames(const QStringList &names)
{
    QStringList out;
    QSet<QString> taken;
    for (const QString &name : names) {
        if (!isCodeName(name) || taken.contains(name.toLower())) {
            out << QString();
            continue;
        }
        taken.insert(name.toLower());
        out << name;
    }
    return out;
}

std::shared_ptr<const OldKept> keepOldStorages(const File &container, QStringList *leftOut)
{
    if (container.entries.isEmpty()) return nullptr;
    auto kept = std::make_shared<OldKept>();
    Entry root;
    root.type = Entry::Root;
    root.name = QStringLiteral("Root Entry");
    kept->tree.entries << root;
    const qint64 mostEntries = ole::limits().packageEntries;
    bool told = false;
    auto say = [&]() {
        // (said once, whatever the file holds)
        if (leftOut && !told) *leftOut << macrosNotKeptText();
        told = true;
    };
    // (a name that comes twice is kept once: a file has at most one project)
    bool seen = false;
    for (int c : container.entries[0].children) {
        const Entry &e = container.entries[c];
        if (e.type != Entry::Storage || !isProjectName(e.name) || seen) continue;
        seen = true;
        qint64 entries = 0, bytes = 0;
        measure(container, c, &entries, &bytes, mostEntries, kMaxMacroPartBytes);
        // (a project is the streams its VBA storage has: one that has not them is not one a macro-enabled workbook could hold)
        bool hasStreams = false;
        for (int v : e.children) {
            if (container.entries[v].type != Entry::Storage || container.entries[v].name.compare(QLatin1String("VBA"), Qt::CaseInsensitive) != 0) continue;
            for (int d : container.entries[v].children) {
                const Entry &s = container.entries[d];
                if (s.type == Entry::Stream && !s.data.isEmpty() && (s.name.compare(QLatin1String("dir"), Qt::CaseInsensitive) == 0 || s.name.compare(QLatin1String("_VBA_PROJECT"), Qt::CaseInsensitive) == 0)) hasStreams = true;
            }
        }
        if (entries > mostEntries || bytes > kMaxMacroPartBytes || !hasStreams) {
            say();
            continue;
        }
        const int copy = copySubtree(container, c, &kept->tree);
        kept->tree.entries[0].children << copy;
    }
    if (kept->isEmpty()) return nullptr;
    return kept;
}

QByteArray oldKeptProjectFile(const OldKept &kept)
{
    if (kept.tree.entries.isEmpty()) return {};
    for (int c : kept.tree.entries[0].children) {
        if (!isProjectName(kept.tree.entries[c].name)) continue;
        File out;
        const int root = copySubtree(kept.tree, c, &out);
        out.entries[root].type = Entry::Root;
        out.entries[root].name = QStringLiteral("Root Entry");
        return jp::cfb::write(out);
    }
    return {};
}

QByteArray oldKeptToBytes(const OldKept &kept) { return kept.isEmpty() ? QByteArray() : jp::cfb::write(kept.tree); }

std::shared_ptr<const OldKept> oldKeptFromBytes(const QByteArray &bytes, QStringList *leftOut)
{
    // (a file's own copy is held to the same bounds as any: what it holds is read again as a container, and only the storages that are kept are taken)
    if (bytes.isEmpty() || bytes.size() > kMaxOldKeptBytes) return nullptr;
    File container;
    if (!jp::cfb::read(bytes, &container, nullptr)) return nullptr;
    return keepOldStorages(container, leftOut);
}

void appendOldKept(File *file, const OldKept &kept)
{
    if (kept.tree.entries.isEmpty() || file->entries.isEmpty()) return;
    for (int c : kept.tree.entries[0].children) {
        const int copy = copySubtree(kept.tree, c, file);
        file->entries[0].children << copy;
    }
}

} // namespace jp::office::sheet
