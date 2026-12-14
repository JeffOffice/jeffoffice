#pragma once
// What an old binary workbook holds that this program does not read but keeps as bytes, to write back when the workbook is saved as an old binary workbook again (and as a macro-enabled
// workbook): the macro project's storage. Nothing in it is read, shown, or run; the program only knows its name and that it has the streams a project has. (The storages of the objects embedded in
// the sheets are not kept: they are told, by name only, as not kept, until they can be written with the records that place them on the sheets.)
//
// The bounds are the ones kept content has already: the project is a part of at most kMaxMacroPartBytes (macroparts.h, as in a macro-enabled workbook), and its storage has at most
// ole::Limits::packageEntries entries. A project over a bound, or that has not the streams of a project, is left out whole, and the notes say so; nothing is half kept.

#include "io/cfb.h"
#include "office/macroparts.h"

#include <QByteArray>
#include <QStringList>

#include <memory>

namespace jp::office::sheet {

struct OldKept {
    jp::cfb::File tree;   // entries[0] is a root that has the kept storage as its child

    bool hasProject() const;
    bool isEmpty() const { return tree.entries.size() <= 1; }
};

// The part a copy in the older form is made through holds it (see SaveChanges::keepOldStorages): a compound file of the kept storage, named from the workbook part by a relationship of our own
// that no other program is given and that a plain save does not write. It is read only by a workbook the copy step made in this program (Workbook::readOldStorages), never from a file a person opens.
constexpr char kOldKeptRelationship[] = "urn:jeffoffice:names:extension:1.0/oldStorages";
constexpr char kOldKeptContentType[] = "application/vnd.jeffoffice.old-storages";
// The most the part may come to once inflated: the project (at most kMaxMacroPartBytes) with the sectors and the directory of a compound file around it, which never double it.
constexpr qint64 kMaxOldKeptBytes = 2 * kMaxMacroPartBytes;

// The storage of the macro project in an old binary workbook.
constexpr char kOldProjectStorage[] = "_VBA_PROJECT_CUR";

// The macro project of a compound file, as its storage, within the bounds above (null if there is none). What was left out, in words (once), is added to `leftOut` if given.
std::shared_ptr<const OldKept> keepOldStorages(const jp::cfb::File &container, QStringList *leftOut = nullptr);
// Whether a name under the root of a compound file is the storage kept (the project's).
bool isKeptStorageName(const QString &name);
// Whether a name under the root of a compound file is an embedded object's ("MBD" and eight hexadecimal digits): these are only counted, to be told.
bool isObjectStorageName(const QString &name);
// The number a root entry's name gives an embedded object ("MBD" and eight hexadecimal digits), -1 for any other name; and whether a name is a linked object's ("LNK" and eight digits) or the controls
// stream ("Ctls"): neither is carried, they are only counted, to be told.
qint64 objectStorageKey(const QString &name);
bool isLinkedObjectName(const QString &name);
bool isControlsStreamName(const QString &name);

// One embedded object's storage as the object part of a file of the newer form holds it: a compound file whose root is the storage (with its class), and the program ID its CompObj stream gives
// (empty if none). Empty bytes if the storage is past the object core's bounds (its entries, the bytes of its streams, the size of the file made), or is not a storage. `at` is the storage's place among
// the container's entries.
struct OldObject {
    QByteArray bytes;
    QString progId;
};
OldObject oldObjectOf(const jp::cfb::File &container, int at);

// The words for a macro project that is not kept.
QString macrosNotKeptText();

// Whether a text may be the code name of the workbook or of a sheet in a macro project (a name of at most 31 letters, digits, and underscores that begins with a letter), and a list of code names
// (the workbook's first, then the sheets') with each one that is not a name, or that comes twice (in capitals or not), left empty: the first of them stays.
bool isCodeName(const QString &name);
QStringList uniqueCodeNames(const QStringList &names);

// The project as the file of a macro-enabled workbook holds it (a compound file whose root is the project's storage); empty if there is none.
QByteArray oldKeptProjectFile(const OldKept &kept);

// The kept storage as one compound file, for carrying it through the workbook form a copy is made in, and back (null for bytes that are not such a file, hold none, or are over the bounds).
QByteArray oldKeptToBytes(const OldKept &kept);
std::shared_ptr<const OldKept> oldKeptFromBytes(const QByteArray &bytes, QStringList *leftOut = nullptr);

// Puts the kept storage under the root of a compound file being written (as it was: names, class ids, and every stream's bytes).
void appendOldKept(jp::cfb::File *file, const OldKept &kept);

} // namespace jp::office::sheet
