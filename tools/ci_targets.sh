#!/bin/bash
# Prints the CMake targets one CI job builds (.github/workflows/build.yml, the Build step), one line, for `cmake --build build --target ...`,
# or with "run" the programs it runs (the arguments of tools/ci_tests.sh).
#
#     tools/ci_targets.sh <tests|checks> [Linux|Windows|macOS] [k/n] [run]
#
# A job builds only what its later steps use; everything they pull in on the way (a test's helper programs, the libraries) comes by
# the targets' own dependencies. A program a step needs that is not listed here fails that step (tools/ci_tests.sh stops at a missing
# test program; the packaging and the PDF check stop at a missing app), so a forgotten target fails loudly. Releases (a run started by
# hand with mac_both on) build everything instead.
#
# Without k/n, the list is the whole part (our own Linux machine runs each part in one job). Windows and macOS run each part in two
# jobs, 1/2 and 2/2, which together run every program once; the lists are balanced by the seconds each program took on the hosted
# machines (Nov 15 2026, Windows): the sums are in the comments.
#
# tests:  the test programs of the Test step (tools/ci_tests.sh). jptests pulls in jpcrashtest, jpfonttest, and jpgrammarprobe, which it
#         starts, and crunchtests pulls in jeffcrunch, which it starts (add_dependencies in CMakeLists.txt). crunchtests (1004 s) runs in
#         both jobs, half of its test classes each (crunchtests:k/2). writetests (309 s) runs whole in 1/2: splitting it by test function put
#         18,000 characters of names on one line, past what xargs takes on Windows, and no part started (Nov 14 2026).
#         writereviewtests (462-566 s on our own Linux machine, against its limit of 600 s) runs in two parts, writereviewtests:1/2 and :2/2, in
#         every list: the test functions of its one class are dealt to the parts by the weights in tests/write/review_weights.inc (--part k/n of
#         tests/testrunner.cpp), and the parts took the same time (86.6 and 86.4 s of 173 on a fast machine). Part 1 runs in job 1/2 and part 2 in job 2/2
#         (job 2/2 is the longer one, so the program does not go whole into either). tools/check_suite_lists.py fails when the parts named for a system are not all there.
#         writedrawtests (216 s whole on a quiet Linux machine, passed its limit of 600 s five times in two days when the machine was busy) runs in two parts too, writedrawtests:1/2 and :2/2, in
#         every list, dealt by the weights in tests/write/draw_weights.inc; part 1 runs in job 1/2 and part 2 in job 2/2.
#         Seconds of the programs on Windows (the median of the last five green runs on main, Nov 17 2026, 44097488481 and the four before), summed (the programs
#         of a job run side by side on 4 processors, so a job takes its longest program or a quarter of its sum, whichever is more):
#           1/2: crunchtests:1/2 785, writetests 576, jdtests 450, officetests 72, wmltests, odttests, writeodttests 15: 1898
#           2/2: crunchtests:2/2 547, jptests 629 (moved here from 1/2 on Nov 17), flowtests 344 (moved here Nov 17; 204-687), sheettests 256,
#                the small write tests 100: 1876 (before the move 1/2 summed ~3200 and its Test step took 16 min, 2/2 ~950 and 9 min)
#           Nov 23: writetabs2tests, writedrawtests, writefiletests (and writeobjecttests, see below) ran in the gate and in no list here. No Windows
#           times exist yet; assumed three times the gate's local seconds (tabs2 4 s, draw 43, file 28): tabs2 12, draw 130, file 85. draw
#           goes to 1/2 (1898 + 130 = 2028), tabs2 and file to 2/2 (1876 + 97 = 1973). tools/check_suite_lists.py fails when a program of
#           CMakeLists.txt is in the gate or in a system's list and not in the others.
#           Nov 17 run 44116676147 (first with that split): 1/2 Test 7 min, 2/2 21 min. Four heavy programs at once on 4 processors slowed each
#           other (sheettests 256 -> 867 s, CrunchHostileTests 194 -> 838 s; both unchanged at 6 s locally), so flowtests went back to 1/2:
#           three heavy programs a job (1/2: crunch part 1, flowtests, writetests, jdtests; 2/2: crunch part 2, jptests, sheettests).
#           (the two parts of crunchtests are dealt equal by the weights in tools/ci_tests.sh and are not: the weights are stale, and each
#           run prints the seconds of the slowest classes to set them again)
#           Nov 19 (S22): 2/2 took 15 min, 1/2 7-8 (2/2: jptests 920 s, crunchtests:2/2 760, sheettests 739; 1/2: jdtests 505, crunchtests:1/2 503,
#           writetests 400, flowtests 382). jptests is split in two by its classes like crunchtests (ShellGrammarRulesTests alone is 388 s), one
#           part in each job, and the weights in tools/ci_tests.sh were set again from the runs' class times.
#           Undone the same day, but for the weights: a hosted job has four processors, and half of jptests is its grammar class, which starts 150
#           programs of sixteen threads each. Beside it the clock-bound tests of the other programs ran out of time (WriteTests' one-second copy on
#           main, run 44529973421; DeckLanguageTests' five-second wait with flowtests moved away, run 44537924365). The lists below are the ones that
#           ran green for weeks: 1/2 takes 7 to 8 minutes and 2/2 15 on GitHub's machines. The time is won on our own Windows machine instead
#           (.github/workflows/build.yml, JO_WINDOWS_SELF), which has sixteen processors for the same lists.
# checks: the four app-check programs of the App checks step; the four apps (the PDF check, the screenshots of the packages, the
#         installer, the .deb and AppImages, the disk image); jpubtool and jdecktool (the Windows developer-tools artifact).
#         The first job (1/2) builds the four apps and the tools and packages them, which takes it as long as the other job's checks
#         (4 apps cold: 750 s of building on Windows), so it runs only the shortest check program; the second job builds and runs the
#         other three, crunchchecks (680 s, the longest) in two parts side by side.
#           1/2: deckchecks 183 / 123
#           2/2: pubchecks 254 / 237, writechecks 308 / 291, crunchchecks:1/2 and crunchchecks:2/2 about 350 / 390 each
#           Dec 14 2026 (our own Windows machine, 16 processors, 131 tests, 5,636 s of test time): the longest of 13 parts was one of crunchchecks's three at 967 to
#           1,213 s (writechecks 300-560 s, pubchecks 255-310 s), and the step took 18-20 minutes. crunchchecks now runs in seven parts (crunchchecks:k/7), the commands dealt
#           to them by seconds (tests/appchecks/appchecks_weights.inc), and tools/ci_tests.sh runs writechecks in six and pubchecks in four; 17 long parts and three short ones for 16 processors.
set -eu
part=${1:?usage: ci_targets.sh <tests|checks> [os] [k/n] [run]}
shard=${3:-}
mode=${4:-targets}

case "$part/$shard" in
tests/)
    runs="flowtests crunchtests jdtests writetests writereviewtests:1/2 writereviewtests:2/2 writelangdetecttests writeinfotests writehometests writeselecttests writerepeattests writeshapeedittests writeinserttests writepapertests sheettests jptests officetests wmltests odttests writeodttests writerefstests writemailtests writefieldtests writeformulaagreetests writetabs2tests writetailtests writesecmovetests writedrawtests:1/2 writedrawtests:2/2 writefiletests writetemplatetests writemarkstests writeobjmenutests deckobjmenutests pubobjmenutests crunchobjmenutests exittests launchertests" ;;
# (our own Windows machine: the whole part in one job, and JeffDeck's checks with it, which GitHub's job that packages and signs the installer ran until
# Nov 19 2026: 5 of that job's 14 minutes, the longest of a run)
tests/ours)
    runs="flowtests crunchtests jdtests writetests writereviewtests:1/2 writereviewtests:2/2 writelangdetecttests writeinfotests writehometests writeselecttests writerepeattests writeshapeedittests writeinserttests writepapertests sheettests jptests officetests wmltests odttests writeodttests writerefstests writemailtests writefieldtests writeformulaagreetests writetabs2tests writetailtests writesecmovetests writedrawtests:1/2 writedrawtests:2/2 writefiletests writetemplatetests writemarkstests deckchecks writeobjmenutests deckobjmenutests pubobjmenutests crunchobjmenutests exittests launchertests" ;;
tests/1/2)
    runs="crunchtests:1/2 flowtests writetests writereviewtests:1/2 jdtests officetests wmltests odttests writeodttests writedrawtests:1/2" ;;
tests/2/2)
    runs="crunchtests:2/2 jptests sheettests writereviewtests:2/2 writelangdetecttests writeinfotests writehometests writeselecttests writerepeattests writeshapeedittests writeinserttests writepapertests writerefstests writemailtests writefieldtests writeformulaagreetests writetabs2tests writefiletests writetemplatetests writemarkstests writetailtests writesecmovetests writedrawtests:2/2 writeobjmenutests deckobjmenutests pubobjmenutests crunchobjmenutests exittests launchertests" ;;
checks/)
    runs="crunchchecks writechecks pubchecks deckchecks"
    extra="jeffpub jeffdeck jeffwrite jeffcrunch jpubtool jdecktool" ;;
checks/1/2)
    runs="deckchecks"
    extra="jeffpub jeffdeck jeffwrite jeffcrunch jpubtool jdecktool" ;;
checks/2/2)
    runs="crunchchecks:1/7 crunchchecks:2/7 crunchchecks:3/7 crunchchecks:4/7 crunchchecks:5/7 crunchchecks:6/7 crunchchecks:7/7 writechecks pubchecks"
    extra="" ;;
# (GitHub's Windows job that packages and signs, while our own Windows machine runs deckchecks: it builds the apps and the tools and runs no check program)
checks/pack)
    runs=""
    extra="jeffpub jeffdeck jeffwrite jeffcrunch jpubtool jdecktool" ;;
tests/*|checks/*) echo "ci_targets.sh: unknown shard '$shard'" >&2; exit 2 ;;
*) echo "ci_targets.sh: unknown part '$part'" >&2; exit 2 ;;
esac

case $mode in
run) echo $runs ;;
targets) { for r in $runs; do echo "${r%%:*}"; done | awk '!seen[$0]++' | tr '\n' ' '; echo "${extra:-}"; } | sed 's/^ *//;s/ *$//' ;;
*) echo "ci_targets.sh: unknown mode '$mode'" >&2; exit 2 ;;
esac
