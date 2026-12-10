#pragma once
// Imports .pub files through libmspub.

#include "core/document.h"
#include "office/embeddedfonts.h"
#include "office/package.h"

#include <QStringList>

namespace librevenge { class RVNGPropertyList; }

namespace jp {

struct PubImportReport {
    int pages = 0;
    int textBoxes = 0, pictures = 0, shapes = 0, tables = 0;
    int linkedChains = 0;
    int attachedEnds = 0;   // connector ends attached to objects
    int inlineObjects = 0;  // objects set in text
    int fileStories = 0, fileRecords = 0;   // stories with text and top-level shape records the file holds, whether or not any reached a page
    QStringList fontsUsed;
    QStringList warnings;
    // The fonts the file carries (EmbeddedFonts::use makes them the publication's own while it is open); none unless the import succeeded.
    QVector<office::EmbeddedFace> embeddedFaces;
    // How many stored-font records the reader handed over and how many bytes of font they held (what it was held to before the importer's own limits).
    int fontRecordsSeen = 0;
    qint64 fontBytesSeen = 0;
};

// A font the file carries, as libmspub hands it over (the name, and the Embedded OpenType as base64 in "office:binary-data"): taken by `intake`
// within its limits (a part is not even decoded from its text when the intake has no room for it). True when the text was decoded.
bool takePubEmbeddedFont(office::EmbeddedFaceIntake &intake, const librevenge::RVNGPropertyList &p);

// Makes the fonts a .pub carries the publication's own while it exists, and keeps them for a .pub save to write back: what every way of opening a .pub does after
// importPublisherFile (the window, the command-line tool).
void keepStoredFonts(Document &doc, PubImportReport &report);

bool isPublisherFile(const QByteArray &head);
std::unique_ptr<Document> importPublisher(const QByteArray &data, QString *error, PubImportReport *report = nullptr);
std::unique_ptr<Document> importPublisherFile(const QString &path, QString *error, PubImportReport *report = nullptr, qint64 most = office::kMaxOpenFileBytes);
// A Publisher date and time format (Windows' letters) as Qt's QDateTime
// writes it, for a "datetime:" field.
QString pubDateFormat(QString f);
// Where a picture is drawn, in its frame's coordinates: the whole picture
// around the frame, trimmed by its crops (fractions of the picture, from the
// top, bottom, left, and right). A picture used as a fill (a page's
// background, a shape filled with one) is drawn 2.5 points past the shape on
// every side before the crops trim it.
QRectF pubPictureRect(const QSizeF &frame, double top, double bottom, double left, double right, bool pictureFill);

} // namespace jp
