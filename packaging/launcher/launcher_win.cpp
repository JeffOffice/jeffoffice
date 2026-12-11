// The program a person starts on Windows (JeffPub.exe and its kin in the install folder): tests the processor, then runs the real program beside it (JO_LAUNCH_REAL, for
// example JeffPub-app.exe), waits for it, and ends with its exit code. On a processor the toolkit cannot run on it shows a message box instead of the silent stop the
// toolkit's DLLs would cause when they load. It imports only system DLLs and is compiled for the baseline 64-bit processor (cmake/launcher.cmake).
//
//   JO_LAUNCHER_TESTHOOK (test builds only): JO_TEST_FORCE_UNSUPPORTED=1 acts as a processor with none of the features, and JO_TEST_MESSAGE_FILE names a file the
//   message is written to in place of the box.

#include "cpucheck.h"

#include <windows.h>
#undef MessageBox

#ifndef JO_LAUNCH_REAL
#error "JO_LAUNCH_REAL (the real program's file name, as a wide string) is not set"
#endif

namespace {

constexpr UINT kExitUnsupported = 1;
constexpr UINT kExitNotStarted = 127;

const wchar_t kMessageW[] = L"JeffOffice can't run on this computer. Its processor is missing features that JeffOffice needs (SSE4.2). Processors made since about 2010 have them.";

#ifdef JO_LAUNCHER_TESTHOOK
bool writeTestMessage()
{
    wchar_t file[MAX_PATH];
    const DWORD n = GetEnvironmentVariableW(L"JO_TEST_MESSAGE_FILE", file, MAX_PATH);
    if (n == 0 || n >= MAX_PATH) return false;
    const HANDLE h = CreateFileW(file, GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD written = 0;
    WriteFile(h, jolaunch::kMessage, static_cast<DWORD>(lstrlenA(jolaunch::kMessage)), &written, nullptr);
    CloseHandle(h);
    return true;
}
#endif

void stopWith(const wchar_t *text)
{
    MessageBoxW(nullptr, text, L"JeffOffice", MB_OK | MB_ICONERROR);
}

}   // namespace

int WINAPI WinMain(HINSTANCE, HINSTANCE, LPSTR, int)
{
    uint32_t have = jolaunch::detect();
#ifdef JO_LAUNCHER_TESTHOOK
    wchar_t force[4];
    if (GetEnvironmentVariableW(L"JO_TEST_FORCE_UNSUPPORTED", force, 4) && force[0] == L'1') have = 0;
#endif
    if (!jolaunch::supported(have)) {
#ifdef JO_LAUNCHER_TESTHOOK
        if (writeTestMessage()) return static_cast<int>(kExitUnsupported);
#endif
        stopWith(kMessageW);
        return static_cast<int>(kExitUnsupported);
    }

    // The real program is in this file's folder.
    wchar_t path[MAX_PATH + 64];
    DWORD len = GetModuleFileNameW(nullptr, path, MAX_PATH);
    while (len > 0 && path[len - 1] != L'\\') --len;
    const wchar_t real[] = JO_LAUNCH_REAL;
    if (len == 0 || len + sizeof real / sizeof real[0] >= MAX_PATH + 64) {
        stopWith(L"JeffOffice can't start: it can't find its own folder. Reinstall JeffOffice.");
        return static_cast<int>(kExitNotStarted);
    }
    for (size_t i = 0; i < sizeof real / sizeof real[0]; ++i) path[len + i] = real[i];

    STARTUPINFOW si;
    GetStartupInfoW(&si);
    PROCESS_INFORMATION pi;
    // The same command line (the real program reads the files and options from it), the same console and handles.
    if (!CreateProcessW(path, GetCommandLineW(), nullptr, nullptr, TRUE, 0, nullptr, nullptr, &si, &pi)) {
        stopWith(L"JeffOffice can't start: a file of the program is missing. Reinstall JeffOffice.");
        return static_cast<int>(kExitNotStarted);
    }
    CloseHandle(pi.hThread);
    WaitForSingleObject(pi.hProcess, INFINITE);
    DWORD code = 0;
    GetExitCodeProcess(pi.hProcess, &code);
    CloseHandle(pi.hProcess);
    return static_cast<int>(code);
}
