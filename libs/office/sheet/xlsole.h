#pragma once
// The embedded objects of a workbook of the old binary form, as the reader of a sheet is given them (sheet/xlsdrawing.h, sheet/xls.h): the storage of each, kept by the number its name gives.

#include <QByteArray>
#include <QHash>
#include <QString>

namespace jp::office::sheet {

// The storage of an embedded object as the bytes of a compound file of its own, and the program ID it is to be written with. The reader of the workbook finds them in the file's container
// (sheetreader.cpp) and gives them to a sheet's read; only objects whose storage is in the map are made objects of the drawing.
struct XlsOleStorage {
    QByteArray bytes;
    QString progId;
};
using XlsOleStorages = QHash<quint32, XlsOleStorage>;

} // namespace jp::office::sheet
