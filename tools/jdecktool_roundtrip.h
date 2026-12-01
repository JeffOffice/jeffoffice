#pragma once
// The digest and the labels of the open, save, and reopen check (tools/jdecktool_roundtrip.cpp), apart from the processes, so that the tests can hand them decks made in code.

#include "core/document.h"

#include <QPair>
#include <QSizeF>
#include <QString>
#include <QStringList>
#include <QVector>

namespace jp::roundtrip {

struct SlideDigest {
    bool hidden = false;
    QStringList texts;      // the words of each object, a field as its kind between two private-use marks (see shown())
    QStringList comments;   // the text of each comment and reply
    QString notes;
    int pictures = 0, tables = 0, shapes = 0, charts = 0;
    QStringList pictureKeys;   // each picture's kind and size in bytes, to say which one is gone
};
struct DeckDigest {
    QSizeF size;
    QVector<SlideDigest> slides;
    QStringList masterTextArt;   // of those, the words of Text Art (a format that cannot keep Text Art as text saves it as a picture, and tells)
    QStringList masterTexts;   // the words of the objects of the slide masters and the layouts (the sample words of placeholders left out)
    QVector<QPair<QString, int>> sections;   // name and slide count
};

DeckDigest digestOf(const Document &doc);

struct Difference {
    QString kind;   // slides, size, hidden, text, fields, tables, pictures, drawn objects, chart, comments, notes, masters, sections
    QString what;
};
struct Comparison {
    QVector<Difference> differences;   // what fell or changed (at most 50)
    QStringList rises;                 // what grew: a count that went up (not a failure)
};
Comparison compare(const DeckDigest &before, const DeckDigest &after);

// The kinds of thing a save's own list says it left out or changed (text, pictures, tables, drawn objects, comments, fields, chart, sections, ...).
QStringList kindsToldBy(const QStringList &skipped);

// The columns of a row of the table, in order.
enum Col { File, Path, Bytes, Format, Open, OpenNote, OpenNotes, Save, LeftOut, Reopen, ReopenNotes, Digest, FirstDifference, LostKinds, ToldKinds, NotToldKinds, Rises, Outcome, CpuMs, PeakMb, ColCount };
QString columnNames();   // tab-separated

// One row for a file that opened, was saved in `fmt`, and was opened again. `skipped` is the save's own list, `openNotes` and `reopenNotes` the notes of the two opens (a note the first open
// gave is not counted again at the reopen). The row has every column up to Outcome.
QStringList rowOfReopen(const QString &path, qint64 bytes, const QString &fmt, const DeckDigest &before, const Document &reopened, const QStringList &skipped, const QStringList &openNotes,
                        const QStringList &reopenNotes);

}   // namespace jp::roundtrip
