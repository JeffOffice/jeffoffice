// The program a person starts on Linux (the desktop entry's command, jeffpub and its kin): tests the processor, then becomes the real program that sits beside it
// (exec: no second process). On a processor the toolkit cannot run on it says why instead of letting the toolkit abort with no window. It uses only the C library, and is
// compiled for the baseline 64-bit processor (cmake/launcher.cmake).
//
//   JO_LAUNCH_REAL    the real program's file name, beside this one (set by CMake: JeffPub)
//   JO_LAUNCHER_TESTHOOK (test builds only): JO_TEST_FORCE_UNSUPPORTED=1 in the environment acts as a processor with none of the features, and
//                        JO_TEST_DIALOG_SECONDS=<n> shortens how long a message window is waited for

#include "cpucheck.h"

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>

#ifndef JO_LAUNCH_REAL
#error "JO_LAUNCH_REAL (the real program's file name) is not set"
#endif

namespace {

constexpr int kExitUnsupported = 1;
constexpr int kExitNotStarted = 127;
// A message window waits for a click, but no longer than this (a tool that hangs on a broken display must not hold a person's start forever), and one that ends sooner than
// kShownMs without a good status did not show (it could not open the display, or is not installed).
constexpr long kDialogSeconds = 600;
constexpr long kShownMs = 1000;
long g_dialogSeconds = kDialogSeconds;   // (set once at the start of main, in a test build only; no other thread exists)

long nowMs()
{
    timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return t.tv_sec * 1000L + t.tv_nsec / 1000000L;
}

// Runs a tool with its output discarded. Returns true when it showed the message: it ended with status 0, or after at least kShownMs (a person closed the window).
bool runTool(const char *const *argv, long limitSeconds)
{
    const long start = nowMs();
    const pid_t pid = fork();
    if (pid < 0) return false;
    if (pid == 0) {
        const int null = open("/dev/null", O_RDWR);
        if (null >= 0) {
            dup2(null, 0);
            dup2(null, 1);
            dup2(null, 2);
        }
        execvp(argv[0], const_cast<char *const *>(argv));
        _exit(kExitNotStarted);
    }
    int status = 0;
    for (;;) {
        const pid_t r = waitpid(pid, &status, WNOHANG);
        if (r == pid) break;
        if (r < 0 && errno != EINTR) return false;
        if (nowMs() - start > limitSeconds * 1000L) {
            kill(pid, SIGKILL);
            waitpid(pid, &status, 0);
            return false;
        }
        const timespec pause = {0, 50 * 1000 * 1000};
        nanosleep(&pause, nullptr);
    }
    if (WIFEXITED(status) && WEXITSTATUS(status) == 0) return true;
    return WIFEXITED(status) && WEXITSTATUS(status) != kExitNotStarted && nowMs() - start >= kShownMs;
}

// A window, with what this desktop has, each tried only if it is installed and the display is there; the sentence is on the terminal first, always.
void showWindow()
{
    const char *display = getenv("DISPLAY");
    const char *wayland = getenv("WAYLAND_DISPLAY");
    if ((!display || !*display) && (!wayland || !*wayland)) return;
    const char *const zenity[] = {"zenity", "--error", "--title", jolaunch::kTitle, "--width", "420", "--text", jolaunch::kMessage, nullptr};
    const char *const kdialog[] = {"kdialog", "--title", jolaunch::kTitle, "--error", jolaunch::kMessage, nullptr};
    const char *const xmessage[] = {"xmessage", "-center", "-title", jolaunch::kTitle, "-buttons", "OK", "-default", "OK", jolaunch::kMessage, nullptr};
    const char *const notify[] = {"notify-send", "--urgency=critical", jolaunch::kTitle, jolaunch::kMessage, nullptr};
    const char *const *const tools[] = {zenity, kdialog, xmessage, notify};
    for (const char *const *tool : tools) {
        // (a notification is not waited for: it ends at once; the others wait for a click)
        if (runTool(tool, tool == notify ? 10 : g_dialogSeconds)) return;
    }
}

int refuse(uint32_t have)
{
    char names[32];
    jolaunch::missingNames(have, names, sizeof names);
    fprintf(stderr, "%s\nMissing processor features: %s\n", jolaunch::kMessage, names);
    fflush(stderr);
    showWindow();
    return kExitUnsupported;
}

// The real program is beside this file (the file this process runs, not a link to it).
int start(int argc, char **argv)
{
    (void)argc;
    char path[4096];
    const ssize_t n = readlink("/proc/self/exe", path, sizeof path - 1);
    size_t len = n > 0 ? static_cast<size_t>(n) : 0;
    if (len == 0 && argv[0] && strchr(argv[0], '/')) {   // no /proc: the way this was started
        len = strlen(argv[0]);
        if (len >= sizeof path) len = 0; else memcpy(path, argv[0], len);
    }
    while (len > 0 && path[len - 1] != '/') --len;
    const char real[] = JO_LAUNCH_REAL;
    if (len == 0 || len + sizeof real >= sizeof path) {
        fprintf(stderr, "JeffOffice can't start: it can't find its own folder. Reinstall JeffOffice.\n");
        return kExitNotStarted;
    }
    memcpy(path + len, real, sizeof real);
    execv(path, argv);
    fprintf(stderr, "JeffOffice can't start: %s did not open (%s). Reinstall JeffOffice.\n", path, strerror(errno));
    return kExitNotStarted;
}

}   // namespace

int main(int argc, char **argv)
{
    uint32_t have = jolaunch::detect();
#ifdef JO_LAUNCHER_TESTHOOK
    const char *force = getenv("JO_TEST_FORCE_UNSUPPORTED");
    if (force && force[0] == '1') have = 0;
    const char *seconds = getenv("JO_TEST_DIALOG_SECONDS");
    if (seconds && atol(seconds) > 0) g_dialogSeconds = atol(seconds);
#endif
    if (jolaunch::supported(have)) return start(argc, argv);
    return refuse(have);
}
