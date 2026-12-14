#pragma once
// A paper size that a printer gave is kept to a quarter of a point when it is chosen (printerpapers.cpp). A file kind that writes sizes in rounded inches or centimeters holds such a size to
// within a thousandth of a point only if it writes four decimals: a size that is within a hundredth of a point of a quarter point is written so (any other size, such as A4's 841.8898, is
// written as it always was). Nothing is rounded when a file is read.

#include <cmath>

namespace jp {

constexpr double kPaperQuantum = 0.25;   // points
inline bool nearQuarterPoint(double points)
{
    return std::abs(points - std::round(points / kPaperQuantum) * kPaperQuantum) < 0.005;
}

} // namespace jp
