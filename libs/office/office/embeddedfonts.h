#pragma once
// The fonts a document file carries, for every program (ECMA-376: a presentation's ppt/fonts, a word processing document's word/fonts). A file may hold
// the fonts its text is set in so it looks the same on a computer that lacks them. Reading one makes its font
// available to that document while it is open, and to nothing else: the
// font is added to the font database from memory (never installed, never
// written to disk) under a private family name of its own, and the
// document's aliases say which family each of its runs that names
// the font is to be drawn with (LayoutEnv::familyAliases). Another
// document, a menu, or the program's own text never meets the font, so a
// file's embedded "Arial" can't be what every request for Arial gets, and two
// documents that carry different fonts under one name don't clash. The
// font goes when the last document that carries it does, and with the program
// at the latest: it is never in a file of the computer's, so nothing is left behind
// by a crash. A font the computer already has under that name is left be (the computer's own is
// used).
//
// What a file carries that the program can't write itself (a font it has no
// copy of) is kept with the document, as the part's own bytes, and
// written back while the document uses that font.

#include "core/sfnt.h"

#include <QByteArray>
#include <QByteArrayView>
#include <QHash>
#include <QString>
#include <QVector>

namespace jp::office {

// The four styles a file names a family in: regular, bold, italic, and bold italic.
enum FontSlot { RegularSlot = 0, BoldSlot = 1, ItalicSlot = 2, BoldItalicSlot = 3 };
inline FontSlot fontSlot(bool bold, bool italic) { return FontSlot((bold ? 1 : 0) | (italic ? 2 : 0)); }

// A font in a file is shown while the document is open unless its license is the restricted one (embedding any copy of it is not allowed):
// preview and print, editable, and installable all let it be drawn.
inline bool fontMayBeShown(const FontFileInfo &info) { return (info.fsType & 0x000E) != 0x0002; }

// How a .pub file holds a stored font: the font table's entry around the font's block, as the file has them (the bytes before the block in the entry's body,
// the block's id, type, and length, and the bytes after it), so that a save writes the entry back byte for byte.
struct PartFrame {
    QByteArray before, head, after;
    int entryType = 0;
};

// One face of an embedded font as the file lists it.
struct EmbeddedFace {
    QString typeface;             // the file's name for the family
    QString panose;               // a presentation's panose, pitchFamily, and charset as written, to write them back
    int pitchFamily = 0;
    int charset = 0;
    FontSlot slot = RegularSlot;
    QByteArray part;              // the font part as the file has it (an EOT, usually compressed), kept to be written back
    QByteArray font;              // the font file inside it, when it could be read (empty after use() takes it)
    FontFileInfo info;
    bool forbidden = false;       // the font's license does not let any copy of it be embedded: `part` is kept as it came, but the font is never drawn with (`font` is empty)
    bool hasFrame = false;        // a .pub's stored font: `frame` is what is around it in the file
    PartFrame frame;
};

// What one document may carry in fonts (the defaults are the limits every reader holds a file to; a test may lower them).
struct EmbeddedFontLimits {
    int faces = kMaxEmbeddedFonts;                     // faces taken
    int tried = 4 * kMaxEmbeddedFonts;                 // parts looked at, taken or not (a file of thousands of damaged parts is not decoded part by part)
    qint64 partBytes = kMaxEmbeddedFontBytes + 65536;  // one part as the file has it (a wrapper's header comes on top of the font)
    qint64 totalBytes = kMaxEmbeddedFontsTotal;        // what is held at most: the parts and the fonts made whole, counted together
    bool keepParts = true;                             // keep each part as the file has it, to write it back (a reader that never writes it back turns this off)
    bool keepForbidden = false;                        // keep a part whose license forbids embedding too (as it came, never drawn with), for a format that writes every part back as it was
    int nameChars = 255;                               // a typeface name is cut to this
};

// Takes the font parts of a file one at a time (an Embedded OpenType, compressed or not, or a bare font file), holding the file to the limits above: no part is
// looked at once the count is used up, none is copied before its size is checked, and the work is the work of the parts taken. A part that can't be used is
// left out, with the reason kept for the person; a font whose license forbids embedding is left out too, never drawn with and never kept to be written back.
class EmbeddedFaceIntake {
public:
    explicit EmbeddedFaceIntake(const EmbeddedFontLimits &limits = EmbeddedFontLimits()) : m_limits(limits) {}
    // `slot` is the style the file gives the part (0 to 3), or -1 to take it from the font itself.
    // `frame` is what a .pub holds around the part, kept with the face.
    void add(const QString &typeface, int slot, QByteArrayView part, const PartFrame *frame = nullptr);
    // Asked before a part of about `bytes` is made ready (decoded from text, say): false when the count is used up, too many parts were tried, or the part
    // would pass what may be held. The part is then to be left alone, and the person is told as add() would tell.
    bool wouldTake(qint64 bytes);
    // The faces taken, with what couldn't be taken said in `notes`.
    QVector<EmbeddedFace> take(QStringList *notes);
    // For a test: how many parts were decoded (looked at past the limits), and how many bytes the faces taken hold (parts and fonts).
    int decodedCount() const { return m_decoded; }
    qint64 heldBytes() const { return m_total + m_whole; }
    // How many faces are held now (a part that was left out is not one).
    int faceCount() const { return int(m_faces.size()); }
    // Whether a part was left out because the count was used up (more parts may follow that were never looked at).
    bool countUsedUp() const { return m_tooMany || m_tooManyTried; }

private:
    EmbeddedFontLimits m_limits;
    QVector<EmbeddedFace> m_faces;
    qint64 m_total = 0, m_whole = 0;
    int m_unusable = 0, m_forbidden = 0, m_decoded = 0, m_tried = 0;
    bool m_tooMany = false, m_tooManyTried = false, m_tooLarge = false;
    QString m_firstReason;
};

// The fonts added for the documents that are open, by document (any address that is the document's own and stays while it is open).
class EmbeddedFonts {
public:
    // Adds the fonts of the faces that were read, under private family names, and keeps the faces for writing back. Gives the aliases for the document: each family
    // (lower-cased) the faces are for and the private family its font was added under. The faces of a family the computer has are kept but not added.
    static QHash<QString, QString> use(const void *owner, QVector<EmbeddedFace> faces);
    // The document has been closed or replaced: its fonts go, unless another document carries the same font. (A page document releases its own when it is destroyed.)
    static void release(const void *owner);
    // The faces a document was read with, for writing back (without the fonts' data).
    static QVector<EmbeddedFace> facesOf(const void *owner);
    // How many fonts are added to the font database now.
    static int addedFontCount();
    // For a test: the most bytes of fonts use() held to name one family since the last call (it is reset by the call).
    static qint64 mostBytesHeldForTest();
};

} // namespace jp::office
