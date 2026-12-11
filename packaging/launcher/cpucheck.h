// The processor test the launchers run before the toolkit's library loads (Qt stops a program that starts on a processor without SSE4.1, SSE4.2, and POPCNT, with
// no window; so does our own translation engine, built for the same level). Plain C++ with no library of ours or Qt's, compiled with the baseline flags of
// 64-bit PCs (packaging/launcher/README in cmake/launcher.cmake), so that it runs on the processors it turns away.
#pragma once

#include <stdint.h>

#if defined(__x86_64__) || defined(__i386__)
#include <cpuid.h>
#endif

namespace jolaunch {

// The features, as bits of one number (the order here is only ours: detect() maps the processor's own bits to these).
enum : uint32_t { kSse41 = 1u << 0, kSse42 = 1u << 1, kPopcnt = 1u << 2 };
constexpr uint32_t kRequired = kSse41 | kSse42 | kPopcnt;

// What the person sees. It is English only: it shows before any translation can load (the toolkit that reads them is the one that cannot start).
constexpr const char *kMessage = "JeffOffice can't run on this computer. Its processor is missing features that JeffOffice needs (SSE4.2). Processors made since about 2010 have them.";
constexpr const char *kTitle = "JeffOffice";

// The features of the processor this runs on. Other kinds of processor (ARM) have no such requirement: all are reported present.
inline uint32_t detect()
{
#if defined(__x86_64__) || defined(__i386__)
    unsigned eax = 0, ebx = 0, ecx = 0, edx = 0;
    if (!__get_cpuid(1, &eax, &ebx, &ecx, &edx)) return 0;   // no leaf 1: far older than anything we run on
    uint32_t have = 0;
    if (ecx & (1u << 19)) have |= kSse41;
    if (ecx & (1u << 20)) have |= kSse42;
    if (ecx & (1u << 23)) have |= kPopcnt;
    return have;
#else
    return kRequired;
#endif
}

// Which of the needed features are not in `have`.
constexpr uint32_t missing(uint32_t have) { return kRequired & ~have; }
constexpr bool supported(uint32_t have) { return missing(have) == 0; }

// The names of the missing features, as the toolkit writes them, into `out` (at least 32 bytes): "sse4.1 sse4.2 popcnt" for all three.
inline void missingNames(uint32_t have, char *out, unsigned size)
{
    static const struct { uint32_t bit; const char *name; } kNames[] = {{kSse41, "sse4.1"}, {kSse42, "sse4.2"}, {kPopcnt, "popcnt"}};
    unsigned n = 0;
    if (size == 0) return;
    for (const auto &f : kNames) {
        if (!(missing(have) & f.bit)) continue;
        if (n && n + 1 < size) out[n++] = ' ';
        for (const char *p = f.name; *p && n + 1 < size; ++p) out[n++] = *p;
    }
    out[n] = 0;
}

}   // namespace jolaunch
