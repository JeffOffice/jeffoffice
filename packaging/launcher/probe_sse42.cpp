// Compiled WITH the SSE4.2 and POPCNT flags, for the launcher's test: it proves the test's disassembly scan sees such instructions (a scan that finds nothing anywhere proves nothing).
#include <stdint.h>

extern "C" unsigned probe_count(uint64_t v) { return static_cast<unsigned>(__builtin_popcountll(v)); }

int main(int argc, char **) { return static_cast<int>(probe_count(static_cast<uint64_t>(argc))); }
