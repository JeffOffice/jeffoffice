#pragma once
// Opening the file a person was shown. A place that was approved for reading is only a name (the full path with links worked out); the system follows whatever is at that name at the moment of
// the open. openApprovedFile opens the place without following a link at its end, then checks that what was opened is still that place, and every reader of an approved place reads from the
// one handle it gives, never by name again.

#include "core/export.h"

#include <QFile>
#include <QString>
#include <functional>

namespace jp {

// The place a path names: the folder and the file with every link worked out (a file that is not there: its folder is worked out, and the name kept). Empty for an empty path or a folder.
JO_COMMON_EXPORT QString approvedPlaceOf(const QString &path);

// What a person is told when the place is not what was shown any more.
JO_COMMON_EXPORT QString approvedFileChangedMessage();

// Opens `place` (as approvedPlaceOf gave it) for reading in `file`. Refused, with the reason in `why`, when it is not a file, is not there, or is no longer that very place: a link at its end,
// a folder on the way that is a link to another one now, or another file by the identity the system gives (device and file number; on Windows the volume and file index, and the final path).
JO_COMMON_EXPORT bool openApprovedFile(const QString &place, QFile *file, QString *why = nullptr);

// A test stands in between the check of a place and its open (set to an empty function: nothing is called). Called with the place, on the thread that reads.
JO_COMMON_EXPORT void setBeforeApprovedOpen(const std::function<void(const QString &place)> &hook);

} // namespace jp
