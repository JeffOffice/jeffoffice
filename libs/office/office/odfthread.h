#pragma once
// How the OpenDocument files keep a conversation of comments, for the text and the spreadsheet forms alike. The standard has no place for a reply or for a resolved comment; the form
// other office suites write is two attributes of the comment's own office:annotation, in their extension namespace (the one JeffWrite declares as "loext"):
//
//   loext:parent-name   the office:name of the annotation this one replies to
//   loext:resolved      "true" on a resolved comment (the first comment of a conversation carries it)
//
// A reply names its parent by that name, so a comment that is replied to has an office:name. What a file's names say is not trusted: see parentsOf.

#include <QString>

#include <vector>

namespace jp::office::odfthread {

constexpr char kNamespace[] = "urn:org:documentfoundation:names:experimental:office:xmlns:loext:1.0";
// The most characters of a name that are read (the names of a real file are a few characters; a longer one names no comment).
constexpr int kMaxNameChars = 256;

// What one comment of a file says about its place in a conversation.
struct Link {
    QString name;     // its office:name
    QString parent;   // the office:name it replies to (empty for none)
    bool resolved = false;
};

// The attributes to write on an annotation, with a blank before each ("" for a comment that is no reply and is not resolved, so that such a file is written as it always was).
// `parent` is written as given: the caller passes the name of a comment it writes.
QString attributes(const QString &parent, bool resolved);
// Whether a loext:resolved value says "yes" (true or 1).
bool isResolved(const QString &value);
// For each comment, the place (in `links`) of the comment it replies to, or -1 for a top one. A parent that names no comment, names the comment itself, or is part of a loop of replies
// makes the comment a top one; where two comments have one name, the first is the one a reply names. Time grows with the number of comments.
std::vector<int> parentsOf(const std::vector<Link> &links);

} // namespace jp::office::odfthread
