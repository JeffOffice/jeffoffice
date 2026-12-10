/* JeffPub addition: lets the host application supply legacy codepage
 * conversion so libmspub does not need ICU. */
#ifndef INCLUDED_LIBMSPUB_JP_HOOKS_H
#define INCLUDED_LIBMSPUB_JP_HOOKS_H

#include <cstddef>
#include <string>

namespace libmspub
{
// Decode `len` bytes in `encoding` (e.g. "windows-1251") to UTF-32. Return false if unsupported.
typedef bool (*DecodeHook)(const char *encoding, const unsigned char *data, std::size_t len, std::u32string &out);
void setDecodeHook(DecodeHook hook);
// How many formulas of custom shapes have been worked out, since the program began (a formula that is asked for again is not): a count for tests of cost.
unsigned long long calculationsDoneForTest();
// How many dates, hyperlinks, and objects set in text the spans of text have looked at since the program began (each span looks only at those over it): a count for tests of cost.
unsigned long long tokensLookedAtForTest();
// How many table cell formats (fills and rules) the table writer has looked at since the program began: a count for tests of cost.
unsigned long long tableFormatsLookedAtForTest();
// For a test: what a file's stored fonts may take while they are read (one record's bytes, all the records' bytes, how many records), or 0 for the program's own
// limit. Set before a file is read and put back to 0 after.
void setStoredFontLimitsForTest(unsigned long record, unsigned long total, unsigned records);
}

#endif
