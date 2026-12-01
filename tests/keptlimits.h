#pragma once
// For the tests of what charts keep beside them (core/chartobject.h): lowers the limits so that no test builds megabytes, and puts them back when the test ends.
#include "core/chartobject.h"

struct KeptLimitsLowered {
    explicit KeptLimitsLowered(int workbooks = 0, qint64 bytes = 0, int parts = 0, qint64 workbook = 0) { jp::setKeptChartLimitsForTest(workbooks, bytes, parts, workbook); }
    ~KeptLimitsLowered() { jp::setKeptChartLimitsForTest(); }
    KeptLimitsLowered(const KeptLimitsLowered &) = delete;
    KeptLimitsLowered &operator=(const KeptLimitsLowered &) = delete;
};
