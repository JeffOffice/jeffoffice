#pragma once
// Layout and Design tabs' work on a section's properties: columns (with their widths and the line between), line numbers, and the lines round the pages. Each function changes a
// SectionProps (what the file keeps), the way the file states it; applyToSections puts a change on a section or on all of them as one step of the history.

#include "core/writedoc.h"

#include <QColor>
#include <QVector>
#include <functional>

namespace jp::write {

// What the Columns dialog shows of a section, in points.
struct ColumnSetup {
    int count = 1;
    bool equal = true;               // equal widths: `space` between them
    double space = 36;
    QVector<double> widths, spaces;   // when not equal: each column's width, and the space after it (the last one's is not used)
    bool line = false;               // a line between the columns
    bool operator==(const ColumnSetup &o) const { return count == o.count && equal == o.equal && space == o.space && widths == o.widths && spaces == o.spaces && line == o.line; }
};
constexpr int kMostColumnsSet = 32;   // the most columns the dialog sets: as many as a page holds (flow::kMostColumns), so that a file's own number is never cut down

ColumnSetup columnSetupOf(const office::wml::SectionProps &props);
// The columns of the setup, held to what a page holds (1 to kMostColumns columns, spaces and widths not negative). Unequal widths are as many as columns, or equal ones.
ColumnSetup normalized(ColumnSetup setup);
void setColumnSetup(office::wml::SectionProps *props, const ColumnSetup &setup);

// How a section's lines are numbered: nothing, or counted by `countBy`, from `start`, beginning again by `restart`.
struct LineNumberSetup {
    int countBy = 0, start = 1;
    double distance = 0;               // from the text, in points (0: the usual)
    enum class Restart { EachPage, EachSection, Continuous } restart = Restart::EachPage;
    bool operator==(const LineNumberSetup &o) const { return countBy == o.countBy && start == o.start && distance == o.distance && restart == o.restart; }
};
LineNumberSetup lineNumbersOf(const office::wml::SectionProps &props);
void setLineNumbers(office::wml::SectionProps *props, const LineNumberSetup &setup);

// The lines round the pages: one kind of line on any of the four sides.
struct PageBorderSetup {
    bool top = false, left = false, bottom = false, right = false;
    QString style = QStringLiteral("single");   // single, double, dotted, dashed, thick (or a 3-D kind a file names: threeDEmboss, threeDEngrave, outset, inset)
    bool shadow = false;                       // a bar of shadow along the bottom and right sides
    bool threeD = false;                       // the style is one of the 3-D kinds
    double width = 0.5;                        // points
    QColor color{Qt::black};
    double space = 24;                         // from the edge, points
    bool fromPage = false;                     // measured from the edge of the page, else from the text
    QString display = QStringLiteral("all");   // all, firstPage, or notFirstPage
    // What the file has on each side, as it wrote it (top, left, bottom, right), for what a dialog leaves as it was: a kind it cannot show, a side's own width, distance, and color.
    QString sideAttributes[4];
    // What the person changed, where the dialog is made from a file's borders that differ or are of a kind it has no name for: only those are written to the sides; the rest is each side's own.
    bool styleChanged = true, widthChanged = true, colorChanged = true, spaceChanged = true, shadowChanged = true;
    QString shadowMark;                        // the color and reach of a file's shadow (our mark on the borders' start, "RRGGBB across down"), kept while the shadow stays on
    bool kindHidden = false;                   // the kind of line is one the dialog's Style box has no name for, or the sides differ in it
    bool any() const { return top || left || bottom || right; }
    // Whether a shadow with the sides given is seen: its reach (down and across unless the file's mark says otherwise) has a side with a line to fall beside.
    bool shadowShows(bool onTop, bool onLeft, bool onBottom, bool onRight) const;
};
PageBorderSetup pageBordersOf(const office::wml::SectionProps &props);
void setPageBorders(office::wml::SectionProps *props, const PageBorderSetup &setup);

// Runs `change` on the properties of the section (the one at `section`, or every one) as one step; returns how many sections it changed.
int applyToSections(WriteDoc &doc, int section, bool whole, const std::function<void(office::wml::SectionProps *)> &change);

} // namespace jp::write
