#pragma once
#include <QString>

namespace jp::dict {

// The numbers that binary files hold for a language and its country, both ways, by the tags of allLanguages() ("es-VE" and 0x200A). One table: what is written is what is read.

// The number for text marked `tag`. For a tag with none of its own, that of the nearest language that has one: the dictionary it is checked by, the usual country of the language, or another
// country of it. 0 when no country of the language has a number. An empty tag is US English.
quint32 languageCode(const QString &tag);
// The tag of a number, or empty for one that is not known. (A language written in two scripts has a number for each: both are the one tag, which holds no script.)
QString languageOfCode(quint32 code);

} // namespace jp::dict
