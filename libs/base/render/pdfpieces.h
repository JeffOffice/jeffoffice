#pragma once
// What a one-page PDF (as PdfDocument::extractPage writes it: PDFium's own writing, every object in plain view, streams with a direct /Length) holds that PDFium's page objects do not show:
// tiling patterns, and the glyph procedures of Type 3 fonts. The work of drawing them is in those pieces' own content, so each piece is given a page of its own in a PDF made for the
// purpose (`synthetic`), where its objects can be counted as any page's are.

#include <QByteArray>
#include <QVector>

namespace jp {

struct PdfPieces {
    // A tiling pattern: its cell (BBox), the steps between cells, and the matrix from the pattern's space to its parent's.
    struct Tile {
        double box[4] = {0, 0, 0, 0};
        double xStep = 0, yStep = 0;
        double matrix[6] = {1, 0, 0, 1, 0, 0};
        int node = 0;
    };
    // A Type 3 font: the matrix from glyph space to text space, and the node of each glyph procedure.
    struct Font {
        double matrix[6] = {0.001, 0, 0, 0.001, 0, 0};
        QVector<int> glyphs;
    };
    // The page (node 0), each tile and each glyph procedure (each has a page of its own in `synthetic`, page `node - 1`), and the tiles and fonts each can reach through its resources (forms too).
    struct Node {
        QVector<int> tiles;
        QVector<int> fonts;
        // The objects a reader makes of its content, with those of the forms it draws (as many times as it draws them, to the depth a reader follows forms to), saturating at kMostFormObjects.
        double objects = 0;
    };
    QVector<Tile> tiles;
    QVector<Font> fonts;
    QVector<Node> nodes;
    QByteArray synthetic;
    bool tooMany = false;    // more pieces than are looked at (the rest are not counted)
    bool unreadable = false; // the file could not be read as it is written (nothing can be said of it)
};

constexpr int kMostPieces = 20000;
constexpr double kMostFormObjects = 1e15;
// How deep a reader follows forms inside forms (PDFium: 40); what is deeper is not drawn.
constexpr int kFormLevels = 40;

PdfPieces readPdfPieces(const QByteArray &onePagePdf);

} // namespace jp
