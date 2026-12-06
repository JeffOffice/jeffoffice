#pragma once
// What an old binary workbook holds that this program does not read but keeps as bytes, to write back when the workbook is saved as an old binary workbook again (and, for the macro project, as a
// macro-enabled workbook): the macro project's storage and the storages of the objects embedded in the sheets. Nothing in them is read, shown, or run; the program only knows their names.
//
// The bounds are the ones kept content has already: the project is a part of at most kMaxMacroPartBytes (macroparts.h, as in a macro-enabled workbook); the objects are admitted by an
// ole::ObjectBudget (at most Limits::objects, each at most Limits::objectBytes, together at most Limits::totalBytes), and one storage has at most Limits::packageEntries entries. A project or an
// object over a bound is left out whole, and the notes say so; nothing is half kept.

#include "io/cfb.h"

#include <QByteArray>
#include <QStringList>

#include <memory>

namespace jp::office::sheet {

struct OldKept {
    jp::cfb::File tree;   // entries[0] is a root that has the kept storages as its children

    bool hasProject() const;
    int objectCount() const;   // the storages of embedded objects
    bool isEmpty() const { return tree.entries.size() <= 1; }
};

// The part a copy in the older form is made through holds them (see SaveChanges::keepOldStorages): a compound file of the kept storages, named from the workbook part by a relationship of our own
// that no other program is given and that a plain save does not write.
constexpr char kOldKeptRelationship[] = "urn:jeffoffice:names:extension:1.0/oldStorages";
constexpr char kOldKeptContentType[] = "application/vnd.jeffoffice.old-storages";

// The storage of the macro project in an old binary workbook.
constexpr char kOldProjectStorage[] = "_VBA_PROJECT_CUR";

// The macro project and the embedded objects of a compound file, as storages, within the bounds above (null if there are none). What was left out, in words, is added to `leftOut` if given.
std::shared_ptr<const OldKept> keepOldStorages(const jp::cfb::File &container, QStringList *leftOut = nullptr);
// Whether a name under the root of a compound file is one of the storages kept (the project, or an embedded object: "MBD" and eight hexadecimal digits).
bool isKeptStorageName(const QString &name);

// The project as the file of a macro-enabled workbook holds it (a compound file whose root is the project's storage); empty if there is none.
QByteArray oldKeptProjectFile(const OldKept &kept);

// The kept storages as one compound file, for carrying them through the workbook form a copy is made in, and back (null for bytes that are not such a file, hold none, or are over the bounds).
QByteArray oldKeptToBytes(const OldKept &kept);
std::shared_ptr<const OldKept> oldKeptFromBytes(const QByteArray &bytes, QStringList *leftOut = nullptr);

// Puts the kept storages under the root of a compound file being written (each as it was: names, class ids, and every stream's bytes).
void appendOldKept(jp::cfb::File *file, const OldKept &kept);

} // namespace jp::office::sheet
