#pragma once
// Where a test program crashed, on Windows: every thread's stack on the error output, from the program itself, so that a crash that comes once in many runs tells its place the first time.
// QtTest has a handler of its own, which says nothing when the crashed thread has no stack left, and which a damaged heap or a second fault passes by (JeffCrunch's app checks ended twice
// with no word at all, issue 473). So this one is asked first (a vectored handler), and a thread that waits from the program's start, with a stack of its own, does the writing: nothing here
// takes memory, and what is known is written line by line, the crashed thread first.
//
// A line is "  <module> <address>", the address being the one the module was linked at, as addr2line takes it; tools/ci_tests.sh turns the lines of our own programs into function names.
// The system's own code may meet a bad address and go on (it handles it itself): a report is then followed by more tests, and is no crash. Three are written at most.

#if defined(_WIN64) && defined(__x86_64__)
#include <qt_windows.h>
#include <tlhelp32.h>

#include <cstdio>

namespace jptest::crashstack {

constexpr int kFrames = 60, kThreads = 60, kReports = 3;

struct State {
    HANDLE wake = nullptr, written = nullptr;
    DWORD writer = 0, crashed = 0, code = 0;
    CONTEXT context{};
    volatile LONG busy = 0, reports = 0;
};
inline State g;

inline void say(const char *text, int size)
{
    DWORD done = 0;
    WriteFile(GetStdHandle(STD_ERROR_HANDLE), text, DWORD(size), &done, nullptr);
}

// Whether 8 bytes can be read at `at`.
inline bool readable(DWORD64 at)
{
    MEMORY_BASIC_INFORMATION m{};
    if (at % 8 || !VirtualQuery(reinterpret_cast<const void *>(at), &m, sizeof m)) return false;
    return m.State == MEM_COMMIT && !(m.Protect & (PAGE_NOACCESS | PAGE_GUARD));
}

// The places of the stack `c` stands in, from the inside out, with the tables the compiler keeps for exceptions.
inline int walk(CONTEXT c, DWORD64 *out)
{
    int n = 0;
    while (n < kFrames && c.Rip) {
        out[n++] = c.Rip;
        const DWORD64 sp = c.Rsp;
        if (!readable(sp)) break;
        DWORD64 base = 0;
        if (PRUNTIME_FUNCTION f = RtlLookupFunctionEntry(c.Rip, &base, nullptr)) {
            PVOID data = nullptr;
            DWORD64 frame = 0;
            RtlVirtualUnwind(UNW_FLAG_NHANDLER, base, c.Rip, f, &c, &data, &frame, nullptr);
        } else {   // (a function that calls nothing: its return address is on top)
            c.Rip = *reinterpret_cast<const DWORD64 *>(sp);
            c.Rsp += 8;
        }
        if (c.Rsp <= sp) break;
    }
    return n;
}

// The address the module's file was linked at (its header in memory says where it was loaded).
inline DWORD64 linkedAt(const wchar_t *path)
{
    const HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (file == INVALID_HANDLE_VALUE) return 0;
    static char head[4096];
    DWORD got = 0;
    const BOOL ok = ReadFile(file, head, sizeof head, &got, nullptr);
    CloseHandle(file);
    if (!ok || got < sizeof(IMAGE_DOS_HEADER)) return 0;
    const LONG at = reinterpret_cast<const IMAGE_DOS_HEADER *>(head)->e_lfanew;
    if (at < 0 || DWORD(at) + sizeof(IMAGE_NT_HEADERS64) > got) return 0;
    return reinterpret_cast<const IMAGE_NT_HEADERS64 *>(head + at)->OptionalHeader.ImageBase;
}

inline void sayPlaces(const DWORD64 *pcs, int n)
{
    static wchar_t path[MAX_PATH];
    static char line[MAX_PATH + 64];
    for (int i = 0; i < n; ++i) {
        HMODULE module = nullptr;
        int size = 0;
        if (GetModuleHandleExW(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, reinterpret_cast<LPCWSTR>(pcs[i]), &module)
            && GetModuleFileNameW(module, path, MAX_PATH)) {
            path[MAX_PATH - 1] = 0;
            const wchar_t *name = path;
            for (const wchar_t *p = path; *p; ++p)
                if (*p == L'\\') name = p + 1;
            // (every place but the first is the one after a call: one less is inside the call, and so the line of it)
            const DWORD64 place = pcs[i] - (i > 0 ? 1 : 0) - reinterpret_cast<DWORD64>(module) + linkedAt(path);
            size = std::snprintf(line, sizeof line, "  %ls 0x%llx\n", name, static_cast<unsigned long long>(place));
        } else {
            size = std::snprintf(line, sizeof line, "  (no module) 0x%llx\n", static_cast<unsigned long long>(pcs[i]));
        }
        if (size > 0) say(line, size < int(sizeof line) ? size : int(sizeof line) - 1);
    }
}

inline void sayOtherThreads()
{
    const HANDLE all = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (all == INVALID_HANDLE_VALUE) return;
    static CONTEXT context;
    static DWORD64 pcs[kFrames];
    THREADENTRY32 t{};
    t.dwSize = sizeof t;
    int said = 0;
    for (BOOL more = Thread32First(all, &t); more && said < kThreads; more = Thread32Next(all, &t)) {
        if (t.th32OwnerProcessID != GetCurrentProcessId() || t.th32ThreadID == g.writer || t.th32ThreadID == g.crashed) continue;
        const HANDLE thread = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, t.th32ThreadID);
        if (!thread) continue;
        // (stopped only while its places are read: naming them can need a lock it holds)
        int n = 0;
        if (SuspendThread(thread) != DWORD(-1)) {
            context.ContextFlags = CONTEXT_FULL;
            if (GetThreadContext(thread, &context)) n = walk(context, pcs);
            ResumeThread(thread);
        }
        CloseHandle(thread);
        if (!n) continue;
        char line[64];
        say(line, std::snprintf(line, sizeof line, "another thread %lu:\n", static_cast<unsigned long>(t.th32ThreadID)));
        sayPlaces(pcs, n);
        ++said;
    }
    CloseHandle(all);
}

inline DWORD WINAPI write(void *)
{
    static DWORD64 pcs[kFrames];
    while (WaitForSingleObject(g.wake, INFINITE) == WAIT_OBJECT_0) {
        char line[128];
        say(line, std::snprintf(line, sizeof line, "\nCRASH 0x%lx in thread %lu:\n", static_cast<unsigned long>(g.code), static_cast<unsigned long>(g.crashed)));
        sayPlaces(pcs, walk(g.context, pcs));
        sayOtherThreads();
        say("END OF CRASH\n", 13);
        SetEvent(g.written);
    }
    return 0;
}

inline LONG CALLBACK onException(EXCEPTION_POINTERS *e)
{
    const DWORD code = e->ExceptionRecord->ExceptionCode;
    switch (code) {
    case EXCEPTION_ACCESS_VIOLATION:
    case EXCEPTION_STACK_OVERFLOW:
    case EXCEPTION_ILLEGAL_INSTRUCTION:
    case EXCEPTION_PRIV_INSTRUCTION:
    case EXCEPTION_INT_DIVIDE_BY_ZERO:
    case EXCEPTION_IN_PAGE_ERROR:
    case 0xC0000374:   // (a damaged heap)
        break;
    default:
        return EXCEPTION_CONTINUE_SEARCH;   // (a C++ exception among them)
    }
    if (GetCurrentThreadId() == g.writer || InterlockedCompareExchange(&g.busy, 1, 0) != 0) return EXCEPTION_CONTINUE_SEARCH;
    if (InterlockedIncrement(&g.reports) <= kReports) {
        g.code = code;
        g.crashed = GetCurrentThreadId();
        g.context = *e->ContextRecord;
        SetEvent(g.wake);
        WaitForSingleObject(g.written, 20000);   // (a report that cannot be finished does not keep the program)
    }
    InterlockedExchange(&g.busy, 0);
    return EXCEPTION_CONTINUE_SEARCH;
}

inline void install()
{
    g.wake = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    g.written = CreateEventW(nullptr, FALSE, FALSE, nullptr);
    if (!g.wake || !g.written) return;
    const HANDLE thread = CreateThread(nullptr, 0, write, nullptr, 0, &g.writer);
    if (!thread) return;
    CloseHandle(thread);
    ULONG spare = 64 * 1024;   // (what is left of this thread's stack for the handler when it has run out)
    SetThreadStackGuarantee(&spare);
    AddVectoredExceptionHandler(1, onException);
}

} // namespace jptest::crashstack

#else

namespace jptest::crashstack {
inline void install() {}   // (QtTest's own handler prints the stack there)
} // namespace jptest::crashstack

#endif
