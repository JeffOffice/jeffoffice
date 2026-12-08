#pragma once
// Writing presentation files (the counterpart of pptximport.h): a JeffDeck
// presentation as ECMA-376 PresentationML in an OPC package, laid out as the
// presentation program lays out its own files (part names, relationship types,
// content types, and the order of every element), so that program opens the
// file without a repair prompt and shows the same slides.
//
// The package holds the presentation part, its properties parts, one theme and
// one part for each slide master, a part for each slide layout and slide, a
// notes master and a notes slide for each slide that has notes, the pictures,
// and a thumbnail of the first slide. Shapes and text come from libs/office's
// DrawingML writer; what the reader kept to write back (the theme part, a
// slide's transition and timing, the frames it can't read yet) is written as
// it was kept, except what points at parts the reader did not keep (a chart's
// data, a sound) or at shapes whose numbers the model does not keep (an
// animation's targets): that is left out, with a note. The frames come after
// the page's objects, as the reader does not keep where among them they stood.

#include "core/document.h"
#include "core/embeddedfonts.h"
#include "ole/embedobj.h"
#include "office/macroparts.h"

#include <QByteArray>
#include <optional>
#include <QString>
#include <QStringList>

namespace jp::deck {

// The three forms of the file: they differ in one content type, and in the
// ending of the file's name (.pptx, .potx, .ppsx; with macros .pptm, .potm, .ppsm). With `macros` the file is of the macro-enabled kind: the main part has that
// kind's type, and the macro project the presentation was opened with is written back as it was; without, a project is left out.
enum class PresentationKind { Presentation, Template, Show };

// The kind a file name's ending asks for (.potx a template, .ppsx a show,
// anything else a presentation).
PresentationKind kindOfFileName(const QString &path);
// Whether the ending is one of the macro-enabled kinds (.pptm, .ppsm, .potm): the same three forms, with the macro project of the file kept.
bool isMacroEnabledFileName(const QString &path);
// The macro project a presentation came from a file with (appData "macros", the bytes as they were, never read); empty for one that had none.
office::MacroProject presentationMacros(const Document &doc);
// The ending (without the dot) of a copy of the presentation that is given a name of its own (an attachment, a packed file): the one of the kind of the file it came from, and for a
// presentation that holds a macro project, which the copy keeps, the macro-enabled form of it (pptm, potm, ppsm). `filePath` is where the presentation is saved, if it is.
QString copyEnding(const Document &doc, const QString &filePath);

// The presentation as a file's bytes. Empty, with the reason in `error`, if
// it can't be written. `skipped` gets one entry for each thing left out:
// the id of an object the drawing writer has no form for yet, or a line
// saying which slide's transition, animation, or frame was left out and why.
// With `embedFonts` the file carries the program's own fonts that the text
// uses (the styles it uses, each with all its characters: "Embed fonts in the
// file"), as io/pptxfonts.h says; the fonts the file this came from carried
// are written back whatever it is, while the presentation uses them.
// With `namesOut` an Author field is written with no text (Remove personal information).
QByteArray exportPresentation(const Document &doc, QString *error = nullptr, QStringList *skipped = nullptr,
                              PresentationKind kind = PresentationKind::Presentation, bool embedFonts = false, bool macros = false, bool namesOut = false);
// What a copy of the presentation needs to be made on another thread while the window goes on being edited: taken (snapshotForExport) on the thread that owns the presentation, made into
// the file's bytes (exportSnapshot) anywhere. The same bytes exportPresentation gives for the presentation as it was when the snapshot was taken.
// Everything that the text layout or the renderer must do (the picture of the first slide) is done when the snapshot is taken: neither may be used from another thread.
struct ExportSnapshot {
    Document::Snapshot doc;
    QByteArray thumbnail;                  // the first slide's picture, as the file carries it
    QVector<EmbeddedFace> keptFonts;       // the fonts the file this came from carried
    QString filePath;                      // where the file is (a field that shows its name)
};
ExportSnapshot snapshotForExport(const Document &doc);
QByteArray exportSnapshot(const ExportSnapshot &snapshot, QString *error = nullptr, PresentationKind kind = PresentationKind::Presentation, bool embedFonts = false, bool macros = false);

// Writes the file at `path`, as its ending asks (kindOfFileName). The old
// file stays whole until the new one is complete: a full disk, a folder that
// can't be written, or a path that isn't one leave it as it was.
// With a `password` the package is protected by it (office/officecrypt.h), as a presentation program does.
bool savePresentationFile(const Document &doc, const QString &path, QString *error = nullptr, QStringList *skipped = nullptr, bool embedFonts = false, const QString &password = QString(), bool removePersonal = false, QStringList *personalProblems = nullptr);

// Embedded objects on a slide (office::ole): a picture item (the object's picture) with the object kept beside it in the page's "charts" (kind "object"), which is how a file's own objects are
// read (pptximport) and are written back, their packages byte for byte. addPageObject puts an object of ours at `rect`; null when it is not ours, has no picture, or the presentation holds as
// many objects as a file keeps (ole::limits(), over every slide). pageObjectOf reads the object of the picture `itemId` (the package and the picture the item shows); setPageObject gives it
// new bytes and a new picture, its place and size staying. A package the new bytes replace is no longer written.
ItemPtr addPageObject(Document &doc, PageBase &page, const office::ole::EmbeddedObject &object, const QRectF &rect);
std::optional<office::ole::EmbeddedObject> pageObjectOf(const Document &doc, const PageBase &page, const QString &itemId);
bool setPageObject(Document &doc, PageBase &page, const QString &itemId, const office::ole::EmbeddedObject &object);

} // namespace jp::deck
