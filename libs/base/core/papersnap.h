#pragma once
// A paper size that a printer or a person gave to a quarter of a point stays that exactly through a file kind that writes it in rounded inches or centimeters (an OpenDocument file
// writes four decimals: 0.0014 point at the most): a size read from such a file that is within a hundredth of a point of a quarter point is that quarter point. Any other size, such as
// A4's 841.8898, is left as it was read.

#include <cmath>

namespace jp {

constexpr double kPaperQuantum = 0.25;   // points
inline double snapToQuarterPoint(double points)
{
    const double q = std::round(points / kPaperQuantum) * kPaperQuantum;
    return std::abs(points - q) < 0.005 ? q : points;
}

} // namespace jp
