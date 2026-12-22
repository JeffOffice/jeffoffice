#!/usr/bin/env python3
"""Checks that every test program keeps its settings apart from the person's own.

A test program that has a main (QTEST_MAIN, QTEST_APPLESS_MAIN, QTEST_GUILESS_MAIN, or its own main()) under tests/, or a program of
tools/ that uses the settings or the data folders, must include tests/isolatesettings.h (directly, or through a header it includes), or be
linked together with tests/testrunner.cpp, which includes it. On Dec 8, 2026 a test program without it wrote a setting into the person's real
settings file.

A program that truly cannot be isolated goes in ALLOWED below, with the reason.

    python3 tools/check_test_isolation.py

Every such program under tests/ must also reach tests/endguard.h, the guard that ends a program whose tests have finished and that does not end (isolatesettings.h includes it). Prints each program that lacks it, with what to add, and exits 1, or prints "test isolation ok" and exits 0.
"""
import pathlib
import re
import sys

ROOT = pathlib.Path(__file__).resolve().parent.parent
HEADER = "isolatesettings.h"
# (the guard at the end of every test program, tests/endguard.h: it ends a program whose tests have finished and that does not end. tests/isolatesettings.h includes it, so a program that
# has the one has the other; the check below keeps it so, and a test program with a main of its own that reaches only the one is reported.)
GUARD = "endguard.h"

# path -> reason
ALLOWED = {
    "tests/crashtest.cpp": "crashes on purpose, so the folder the isolation makes could never be taken away again; it touches no settings or data (the report goes to the path in argv[1], not to crash.cpp's default)",
}

MAIN = re.compile(r"\bQTEST_(?:MAIN|APPLESS_MAIN|GUILESS_MAIN)\s*\(|^\s*int\s+main\s*\(", re.M)
USES = re.compile(r"QSettings|Settings::get|QStandardPaths|dataFolder\s*\(")
INCLUDE = re.compile(r'^\s*#\s*include\s+"([^"]+)"', re.M)


def read(path: pathlib.Path) -> str:
    return path.read_text(encoding="utf-8", errors="replace")


def includes_header(path: pathlib.Path, seen: set, header: str = HEADER) -> bool:
    if path in seen or not path.is_file():
        return False
    seen.add(path)
    for name in INCLUDE.findall(read(path)):
        if pathlib.PurePosixPath(name).name == header:
            return True
        for base in (path.parent, ROOT / "tests", ROOT / "tools"):
            cand = (base / name).resolve()
            if cand.is_file() and ROOT in cand.parents and includes_header(cand, seen, header):
                return True
    return False


def executables() -> list:
    # each add_executable call of the top CMakeLists.txt, whole
    return re.findall(r"(?:qt_)?add_executable\([^)]*\)", read(ROOT / "CMakeLists.txt"))


def linked_with_runner(rel: str) -> bool:
    calls = [c for c in executables() if rel in c]
    return bool(calls) and all("tests/testrunner.cpp" in c for c in calls)


def main() -> int:
    bad = []
    # the guard itself: isolatesettings.h must include it, and the shared runner must call it (it writes the file tools/ci_tests.sh waits for and arms the end of the run)
    if not includes_header(ROOT / "tests" / HEADER, set(), GUARD):
        bad.append(f"tests/{HEADER}: does not include {GUARD}: no test program is guarded against a hang at its end")
    if "endguard::finished" not in read(ROOT / "tests" / "testrunner.cpp"):
        bad.append("tests/testrunner.cpp: does not call jptest::endguard::finished(code) at the end of a run")
    # the two headers every test program includes bring in no header of the platform (<windows.h>, <qt_windows.h>, <sys/...>, <unistd.h>): the words such a header defines (MoveWindow, near, ERROR)
    # are names a test may use for its own things. Only Qt's class headers and the C++ library's (no dot in the name) are allowed; the platform's calls are looked up by name (QLibrary).
    for name in (HEADER, GUARD):
        for inc in re.findall(r"^\s*#\s*include\s*<([^>]+)>", read(ROOT / "tests" / name), re.M):
            if "." in inc or "/" in inc:
                bad.append(f"tests/{name}: includes <{inc}>, a header of the platform or of a library: every test program would get its words (MoveWindow, near, ERROR); look the call up by name with QLibrary instead")
    for sub in ("tests", "tools"):
        for path in sorted((ROOT / sub).rglob("*.cpp")):
            rel = path.relative_to(ROOT).as_posix()
            text = read(path)
            if not MAIN.search(text):
                continue
            if sub == "tools" and not USES.search(text):
                continue
            if rel in ALLOWED:
                continue
            if sub == "tests" and not linked_with_runner(rel) and not includes_header(path, set(), GUARD):
                bad.append(f'{rel}: no guard at its end (a program that hangs there holds up the job for 45 minutes); add #include "{HEADER if path.parent.name == "tests" else "../" + HEADER}", which brings tests/{GUARD}')
                continue
            if includes_header(path, set()) or linked_with_runner(rel):
                continue
            inc = "../tests/" + HEADER if sub == "tools" else (HEADER if path.parent.name == "tests" else "../" + HEADER)
            bad.append(f'{rel}: no settings isolation; add #include "{inc}" (or list it in ALLOWED of tools/check_test_isolation.py with the reason)')
    for line in bad:
        print(line)
    if bad:
        return 1
    print("test isolation ok")
    return 0


sys.exit(main())
