#pragma once
// A workbook in the old binary format (BIFF8, the form of 1997 to 2003, BIFF5, the form of 1993 to 1995, and BIFF3 and BIFF4, the single sheets of 1991 to 1992), read into the same model the XML reader fills: the sheets' names and
// states, the strings, the styles, the defined names, and each sheet's cells, formulas (turned back into text), merged ranges, sizes, and view. The stream of a
// workbook is a string of records, each a number, a length, and that many bytes; a record that is too long for its length is continued in the records that follow it.
// The sheets are found by their place in the stream and read one at a time when asked for, as the XML reader does. Every length and count a file gives is checked
// against the bytes there are and against the limits, nothing recurses, and nothing is made in the size a file claims before the bytes for it are seen.
//
// The charts of a BIFF8 workbook are read into the chart model (sheet/xlschart.h), and written as charts when the workbook is saved as the XML form. The pictures of a BIFF8 sheet are read (sheet/xlsdrawing.h) into the sheet's importedDrawing. Not read (kept out of the way, and
// said so by skipped()): the parts of a chart the model does not hold, the other drawn objects (text boxes, shapes, lines, form controls), pivot tables, the notes of a workbook of the earlier forms (the later form's are read), and the macros of a workbook. A workbook that is encrypted
// is refused.

#include "sheet/sheetreader.h"
#include "sheet/xlsdrawing.h"
#include "sheet/xlsformula.h"

#include <QByteArray>
#include <QStringList>

#include <functional>
#include <memory>
#include <vector>

namespace jp::office::sheet {

// True if the bytes begin as a compound file (the container the old format lives in): the signature of 8 bytes.
bool startsCompoundFile(const QByteArray &head);

// Open and Repair of an .xls file whose container is damaged (cut short, or its tables of sectors broken): the workbook's stream is read through the container if that can be done, and
// else found by its own records, at the start of the first stream that reads as a workbook. The result is the stream alone (it opens as the forms before BIFF5 do), empty with `error` set if
// none is found. `notes` says in words what was done and what may be missing. The file is looked through once, and at most 64 places are tried.
struct XlsSalvageWork;   // (xlssalvagework.h: counters a test passes in to see how much work was done)
QByteArray salvageXlsStream(const QByteArray &file, const Limits &limits, QStringList *notes, QString *error, XlsSalvageWork *work = nullptr);

class XlsBook {
public:
    // Reads the workbook stream's globals: fills `info` (sheets, names, date system, how it calculates, the view), `shared`, and `styles`. False, with a message, if the
    // stream is not a workbook, is encrypted, or is past a limit. `hasMacros` says the container held a macro project.
    static std::shared_ptr<const XlsBook> open(const QByteArray &stream, bool hasMacros, const Limits &limits, WorkbookInfo *info, SharedStrings *shared, Styles *styles,
                                               QString *error);

    // Reads sheet `index` into `out` (cleared first). True if all of its records were read; else `out` has what came before the problem and out->error says what it was.
    // `storages`, if given, are the embedded objects of the file (sheet/xlsdrawing.h): a picture that shows one of them is made an object of the sheet's drawing too.
    bool readSheet(int index, const Limits &limits, const std::function<bool(qint64)> &progress, Sheet *out, const XlsOleStorages *storages = nullptr) const;

    // Where a substream of the workbook (the globals, or sheet `index`) ends: with its own end of file record (Whole), or the stream stops first (CutShort), or its first record is not
    // where the workbook says (Missing). Unchecked if `*work` (records it may still walk, counted down) ran out first.
    enum class End { Whole, CutShort, Missing, Unchecked };
    End globalsEnd(qint64 *work) const { return endAt(0, work); }
    // The offset where the last substream that ends whole (the globals, or a sheet at the place the globals give) ends, 0 if none does; `*work` as above.
    qsizetype wholeEnd(qint64 *work) const;
    End sheetEnd(int index, qint64 *work) const { return index >= 0 && index < m_places.size() ? endAt(m_places[index].offset, work) : End::Missing; }

    // What the file holds that is not read, in words ("charts", "pictures and other drawing objects", ...), for the person to be told.
    QStringList skipped() const { return m_skipped; }
    // Whether a chart of the file is a surface chart, which is read as another kind (columns) and is told apart from what is left out.
    bool surfaceCharts() const { return m_surfaceCharts; }
    // 4 for BIFF3 and BIFF4 (one sheet to a workbook), 5 for BIFF5, 8 for BIFF8.
    int version() const { return m_biff; }
    // The charts read from sheet `index` at the open (their number is known before the sheet is read).
    // Whether sheet `index` has pictures that were read (shown, and written to the XML form: they are the sheet's importedDrawing).
    // (the pictures and the text boxes: the sheet's drawn objects that are read)
    bool hasPictures(int index) const { return index >= 0 && ((index < m_pictures.size() && !m_pictures[index].isEmpty()) || (index < m_textBoxes.size() && !m_textBoxes[index].isEmpty())); }
    // The characters of text boxes that were made into text at the open (the work the reading of their words did).
    qint64 textBoxCharsDecoded() const { return m_boxCharsDecoded; }
    // The embedded objects the pictures show (each storage's number and the class the object record gives), and the objects of the kinds this program only tells of (links, controls, data in the
    // controls stream).
    // Each with the picture its first picture shows (the bytes and extension as the file had them).
    struct EmbeddedRef {
        quint32 key = 0;
        QString className;
        XlsPictureStore::Picture picture;
    };
    QVector<EmbeddedRef> embeddedObjects() const;
    qint64 otherObjects() const { return m_oleOther; }
    int chartCount(int index) const { return index >= 0 && index < m_charts.size() ? int(m_charts[index].size()) : 0; }
    // The other workbooks the formulas read, in the order the formulas number them ("[1]", "[2]"): each one's address (empty if it is not a file's address) and the sheets it lists.
    std::vector<ExternalLinkInfo> links() const;

private:
    XlsBook() = default;
    friend class XlsGlobals;
    friend class XlsSheetReader;

    End endAt(qsizetype offset, qint64 *work, qsizetype *endOut = nullptr) const;

    struct Place {
        qsizetype offset = -1;
        int type = 0;   // the substream type: 0x10 a worksheet, 0x40 a macro sheet, 0x20 a chart, 0x06 a module
    };
    QByteArray m_data;
    int m_biff = 8;
    int m_codepage = 1252;
    QVector<Place> m_places;
    QStringList m_skipped;
    bool m_surfaceCharts = false;
    QVector<QVector<ImportedChart>> m_charts;   // by the sheet's place: the charts read at the open
    QVector<QVector<XlsSheetPicture>> m_pictures;          // by the sheet's place: its pictures, in the order they are drawn
    QVector<QVector<XlsPictureStore::Picture>> m_media;    // by the sheet's place: the pictures they show, each once
    QVector<QVector<XlsTextBox>> m_textBoxes;              // by the sheet's place: its text boxes that the drawing reader makes boxes of
    XlsTextBoxContext m_boxContext;
    qint64 m_boxCharsDecoded = 0;
    qint64 m_oleOther = 0;
    XlsContext m_cx;
    QVector<FontSpec> m_fonts;   // the fonts as the model numbers them (and the file does), for the runs of formatting in the texts of cells
    qint64 m_sharedStringCount = 0;
    qsizetype m_xfCount = 0;   // the cell formats of the file (the places of the first and the 16th are exchanged: see mapXf)
};

} // namespace jp::office::sheet
