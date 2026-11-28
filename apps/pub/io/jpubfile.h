#pragma once
// .jpub publication files: a ZIP holding document.json, the original picture
// files under images/, the small previews of pictures linked to their files
// (and kept nowhere else) under previews/, and a thumbnail of page 1.

#include "core/document.h"
#include "office/package.h"

#include <QImage>

namespace jp {

// `embedLinks`: pictures linked to their files are stored whole, for a
// publication that goes to another computer.
// `folder`, when given, is where the publication will be read from, if that is not
// where `path` is (the automatic recovery copy is read as if it were in the original's folder).
// `password`, when given, protects the file: the ZIP is written inside the compound file that holds an encrypted package (docs/jpub-format.md).
bool savePublication(const Document &doc, const QString &path, const QImage &thumbnail, QString *error, bool embedLinks = false, const QString &folder = QString(), const QString &password = QString());
// An automatic recovery copy of a publication (recovery::write), its pictures' links
// kept relative to the original's folder, where the copy is read as being
// when it is recovered.
bool saveRecoveryCopy(const Document &doc, const QString &copy, const QString &docPath, const QString &title, QString *error = nullptr);
std::unique_ptr<Document> loadPublication(const QString &path, QString *error, qint64 most = office::kMaxOpenFileBytes);   // a file over `most` is refused before it is read

// `folder` is where the bytes will be saved: linked pictures keep their paths
// relative to it (empty: the publication's own folder).
QByteArray publicationBytes(const Document &doc, const QImage &thumbnail, const QString &folder = QString(), bool embedLinks = false);
// `folder` is where the publication was read from, for finding linked pictures. With `readLinks` false no linked file is read (Options > Security): the stored copies and previews stand
// until the links are updated (Document::refreshLinks).
std::unique_ptr<Document> publicationFromBytes(const QByteArray &bytes, QString *error, const QString &folder = QString(), bool readLinks = true);

// A publication's preview for lists of files: a .jpub's thumbnail, or the
// picture a .pub file keeps in its summary (null when there is none).
QImage publicationThumbnail(const QString &path);
// The picture a .pub file's summary information (the bytes of its stream) keeps as its preview, drawn at most maxSide pixels across: null when there is none, it is not a picture of
// a kind read here, or its header declares more than a picture may have.
QImage pubPreviewFromSummary(const QByteArray &summary, int maxSide);

} // namespace jp
