#pragma once
// The layout of the printed notes page and handout, which the Notes Master and Handout Master views edit: where the slide picture, the notes, the header, date, footer, and page
// number sit on the page, how many slides a handout holds and whether it lies across, and the page's background. Places are fractions of the page (0 to 1), so they hold for any
// paper. They are the presentation's, kept in its appData ("notesMaster", "handoutMaster") and saved in the file as the places of the notes master and the handout master.
// A presentation with none has the layout printing always had (defaultNotesMaster, defaultHandoutMaster).

#include "core/document.h"

#include <QColor>
#include <QJsonObject>
#include <QRectF>
#include <QTextCursor>
#include <QTextListFormat>
#include <QSizeF>
#include <QVector>

namespace jp::deck {

enum class NotesPart { SlideImage, Body, Header, Date, Footer, Number };

// The look of the notes' text at one outline level, as the notes master's text styles have it. What is not set (size 0, no family, no color, indent below 0) is the standard's: 12 points,
// the theme's font and color, no bullet, and an indent of half an inch for each level below the first.
struct NotesLevel {
    double size = 0;      // points
    QString family;
    QColor color;
    double indent = -1;   // points from the left edge
    QString bullet;       // the character that marks a note of this level (a list item); empty: no bullet, as the standard's
    QString bulletFont;   // the font the bullet's character is in (a symbol font has pictures there); empty: the text's own, as the standard's
    // What a file's level names rather than gives: a color of the theme (shown as the color it has in the theme, while `color` is not set; the file keeps its own reference), the theme's heading font
    // ("minor", the body font, is the standard's and left out), an automatic number (the scheme as the standard names it, "arabicPeriod", and the first number), and a picture bullet (kept as
    // the file has it; it is not drawn). A bullet of one of these kinds excludes the others: a `bullet` character replaces them.
    QColor themeColor;
    QString themeColorRef;   // how the file names it, for a style written anew: the scheme color and what is done to it ("accent2|lumMod=75000"); see cleanThemeColorRef
    QString themeFont;    // "major", or empty
    QString numbering;    // empty: not numbered
    int numberStart = 1;
    bool pictureBullet = false;
    bool isSet() const { return size > 0 || !family.isEmpty() || color.isValid() || indent >= 0 || !bullet.isEmpty() || themeColor.isValid() || !themeFont.isEmpty() || !numbering.isEmpty() || pictureBullet; }
    bool operator==(const NotesLevel &o) const;
    bool operator!=(const NotesLevel &o) const { return !(*this == o); }
};
// Real files have 9 levels; the master keeps no more.
constexpr int kNotesLevels = 9;
// A level's bullet is one character (a file's can be longer: what is past this is left off).
constexpr int kNotesBulletLength = 8;
// A numbering scheme's name (real files use under 20 characters; what is longer is left off).
constexpr int kNotesNumberingLength = 40;

// A bullet as a level holds it: no more than kNotesBulletLength UTF-16 units, cut between whole characters (a character past the basic plane takes two), and without what a file's text
// cannot hold (a control character other than tab, line feed, or carriage return, or a lone half of a pair). All else a file has there stays, as it does for a slide's bullet.
QString cleanBullet(const QString &text);

// A reference to a color of the theme as a level keeps it: the scheme color's name, then each change made to it ("tint=40000"), bounded; empty when it is not one this reads (a name or change
// that the standard does not have, or more than kNotesColorChanges changes). The color in the notes master's XML for such a reference (empty for an empty one).
constexpr int kNotesColorChanges = 8;
QString cleanThemeColorRef(const QString &ref);
QString themeColorXml(const QString &ref);

// A numbering scheme as the standard names it ("arabicPeriod"), or "arabicPeriod" for a name it does not have: what a style written anew has.
QString knownNumberingScheme(const QString &name);

// What the level shows: its own color or else the theme's, its own font or else the theme's (the presentation's heading font for "major", else its body font); invalid and empty when it has neither.
QColor shownColor(const NotesLevel &l);
QString shownFamily(const NotesLevel &l, const Document &d);
// The mark of the level's first paragraph as the notes show it: its bullet character, its first number ("1."), or empty (none, or a picture).
QString shownMarker(const NotesLevel &l);

// The character a bullet list format has (a numbered list: empty).
QString bulletCharOf(const QTextListFormat &lf);

struct NotesMaster {
    bool custom = false;   // the presentation has a layout of its own
    QRectF slideImage, body, header, date, footer, number;   // fractions of the page
    QColor background;     // invalid: the page's white
    bool frame = true;     // the slide picture is drawn with a line round it
    QVector<NotesLevel> levels;   // the text styles per outline level (at most kNotesLevels; a level past the end is the standard's)
    QRectF &part(NotesPart p);
    const QRectF &part(NotesPart p) const;
    bool operator==(const NotesMaster &o) const;
    bool operator!=(const NotesMaster &o) const { return !(*this == o); }
};

enum class HandoutPart { Area, Header, Date, Footer, Number };

struct HandoutMaster {
    bool custom = false;
    int perPage = 6;       // 1, 2, 3, 4, 6, or 9
    bool landscape = false;
    QRectF area, header, date, footer, number;   // fractions of the page; the slides fill `area`
    QColor background;
    QRectF &part(HandoutPart p);
    const QRectF &part(HandoutPart p) const;
    bool operator==(const HandoutMaster &o) const;
    bool operator!=(const HandoutMaster &o) const { return !(*this == o); }
};

// The layout printing always had, for a page of `paper` points (the notes page's slide picture is as large as the page's upper half lets it be, in the slide's shape).
NotesMaster defaultNotesMaster(const QSizeF &paper, const QSizeF &slide);
HandoutMaster defaultHandoutMaster(const QSizeF &paper);
bool isHandoutCount(int perPage);
// The places the file formats' own masters have (a master with these is the same as having none: printing keeps its layout), and whether two places are the same within `tolerance`.
NotesMaster standardNotesMaster(const QSizeF &slide);
HandoutMaster standardHandoutMaster();
bool nearly(const QRectF &a, const QRectF &b, double tolerance = 0.003);

// What the presentation has (the default for a page of `paper` when it has none).
NotesMaster notesMasterOf(const Document &d, const QSizeF &paper);
HandoutMaster handoutMasterOf(const Document &d, const QSizeF &paper);
bool hasNotesMaster(const Document &d);
bool hasHandoutMaster(const Document &d);
// Keeps the layout (no step of its own: the caller records one). Places are brought inside the page and given a least size; an odd count is brought to the nearest of 1, 2, 3, 4, 6, 9.
void setNotesMaster(Document &d, const NotesMaster &m);
void setHandoutMaster(Document &d, const HandoutMaster &m);
// How many slides a handout page holds is kept on its own (a file can say it with no handout master).
void setHandoutPerPage(Document &d, int perPage);
bool hasHandoutPerPage(const Document &d);
void clearNotesMaster(Document &d);
void clearHandoutMaster(Document &d);

// The notes of every slide take the new styles where they had the old: a run's font, size, or color, and a paragraph's indent, that were as `was` has them for their level (or not set)
// become as `now` has them; what a note set by hand stays. Returns whether any note changed.
bool carryNotesStyles(Document &d, const NotesMaster &was, const NotesMaster &now);

// Sets the text style of one outline level (0 is the first) of the notes master and carries it to the notes (carryNotesStyles). No step of its own: the caller records one.
void setNotesLevel(Document &d, int level, const NotesLevel &style);

// Words about to be typed into an empty paragraph of the notes (the caret `c` is in it): they take the notes master's style for the paragraph's level, as the notes the style was carried to have it.
void giveNotesTypedLook(const Document &d, QTextCursor &c);

// The places in points on a page of `paper`.
struct NotesPageGeometry {
    QRectF slideImage, body, header, date, footer, number;
};
NotesPageGeometry notesPageGeometry(const NotesMaster &m, const QSizeF &paper, const QSizeF &slide);

// One slide of a handout page: the cell it stands in and the room it is drawn in (as large as fits, in the slide's shape); `lines` are the lines to write on beside it (three to a page).
struct HandoutSlot {
    QRectF cell, room;
    bool lines = false;
};
struct HandoutGeometry {
    QRectF area, header, date, footer, number;
    QVector<HandoutSlot> slots;   // the slot of each slide of the page, in the order the slides go
};
HandoutGeometry handoutGeometry(const HandoutMaster &m, const QSizeF &paper, int perPage, bool horizontalOrder);
// The page of a handout: `paper` turned across when the master says so.
QSizeF handoutPaper(const HandoutMaster &m, const QSizeF &paper);

// A place read from a file or typed in, made usable: inside the page, at least half a percent each way (a NaN or infinity becomes the fallback).
QRectF sanitizedPlace(const QRectF &r, const QRectF &fallback);

// The master as the JSON in appData, and back (what is read is bounded by sanitizedPlace).
QJsonObject notesMasterJson(const NotesMaster &m);
NotesMaster notesMasterFromJson(const QJsonObject &o, const NotesMaster &fallback);
QJsonObject handoutMasterJson(const HandoutMaster &m);
HandoutMaster handoutMasterFromJson(const QJsonObject &o, const HandoutMaster &fallback);

} // namespace jp::deck
