#!/bin/bash
# Runs the test programs side by side for CI, as many at once as the machine has processors, each with its own results file
# (<part>-results.txt), then prints each one's results in turn. A program that crashed (no QtTest totals line) is run again
# under the system's debugger, alone, for the stack. The exit status is 0 only when every program passed.
#
#     tools/ci_tests.sh jptests officetests sheettests ...
#     tools/ci_tests.sh crunchtests:1/2 flowtests ...     (a program named <program>:k/n runs only part k of n, see below)
#
# The longest programs go first, so the side-by-side runs finish together. With CI_SPLIT=n (a machine with many processors), the
# biggest programs run in n parts at once, as tools/gate.sh splits them: an app-check program (*checks) runs its three long checks in
# n parts (JO_APPCHECK_SHARD=k/n; n is 7 for crunchchecks, 6 for writechecks, 4 for pubchecks, CI_SPLIT for the others: the commands are dealt to the
# parts by the seconds they took, tests/appchecks/appchecks_weights.inc) and one more part for the rest of its checks, started last; crunchtests, sheettests, jdtests, and jptests run their
# test classes in n parts. All the parts together run what one run does.
#
# <program>:k/n is for a program shared by two CI jobs (each job names its own part, .github/workflows/build.yml, tools/ci_targets.sh): an
# app-check program runs its three long checks for part k of n (JO_APPCHECK_SHARD=k/n), and part n also runs the rest of its checks; the
# test classes of crunchtests, sheettests, jdtests, and jptests are dealt out to the n parts by their weights below (the heaviest class
# first, to the part with the least so far), so that the parts take about the same time. Every part computes the same deal from the
# same program, so all the parts together run each class once. A class not in the table weighs 1; a stale weight only unbalances the parts.
set -u

ext=""; [ "${RUNNER_OS:-}" = "Windows" ] && ext=".exe"

# Seconds of the test classes that take the longest (Windows, the larger of main runs 44448516425 and 44436758934, Nov 19 2026; S22), for dealing the classes of a
# program to its parts. Before Nov 19 they were from Nov 14 and stale:
# on Nov 15 the two parts of crunchtests, dealt equal by these, took 266 s and 738 s on Windows (run 43728103514). Every run now prints the 12 slowest classes of each
# part ("<part> CLASSTIME <class> <seconds>", from JP_CLASS_TIMES, tests/testrunner.cpp): take the weights from there.
WEIGHTS="CrunchWindowTests=146 CrunchStructModelTests=122 CrunchReviewTests=94 CrunchViewEditTests=93 CrunchTablesTests=88 CrunchBarcodeTests=78
CrunchTextBoxTests=70 CrunchPrintTests=58 CrunchCellsTests=52 CrunchEditTests=41 CrunchHostileTests=36 CrunchPivotTests=32 CrunchFindTests=30
CrunchChartTests=29 CrunchDrawingTests=28 CrunchFormulasTests=28 CrunchXlsTests=27 CrunchKeepTests=25 CrunchSortTests=20 CrunchProofTests=15
CrunchFormatUiTests=13 CrunchNotesTests=11 CrunchOpsTests=11 CrunchTabs2Tests=9
SheetEvalTests=118 SheetStructureTests=40 SheetCalculationTests=18 SheetPivotTests=17 SheetOdsChartTests=13 SheetCryptTests=13
DeckTableLimitsTests=77 DeckReviewTests=55 DeckTableTests=51 DeckThemeTests=32 DeckFileTests=28 DeckOdpTests=26 DeckMediaTests=20 DeckMasterTests=18
ShellGrammarRulesTests=388 ShellPackAndGoTests=175 PubCommentTests=76 PubCommandsTests=44 PubPictureTests=26 PubFileTests=20 PubFindTests=19
PubExportTests=18 PubObjectsTests=17 PubTextTests=17 PubWindowTests=16 ShellIsolationTests=10"
# Until the weights are set again, the last part of a program is dealt this much less (as if it already held it): the parts of crunchtests took 266 s and 738 s (Nov 15).
LAST_PART_HOLDS=0   # (150 until Nov 19, while the weights were stale)

# A program the build did not make (a CI part builds only the targets in tools/ci_targets.sh) stops everything here, by name.
missing=0
for A in "$@"; do N=${A%%:*}; [ -x "build/$N$ext" ] || { echo "ci_tests.sh: build/$N$ext was not built (is its target in tools/ci_targets.sh?)" >&2; missing=1; }; done
[ "$missing" -eq 0 ] || exit 2
jobs=$(nproc 2>/dev/null || sysctl -n hw.ncpu 2>/dev/null || echo 2)
split=${CI_SPLIT:-1}
LONG="everyCommandOnABlankDocument everyCommandOnADocumentFromAFile commandsNeverRun screenReaderNames"
# (the parts of an app-check program on a machine with many processors: Windows, Dec 14 2026, 131 tests and 5,636 s in 13 parts; one crunchchecks part of three took
# 967 to 1,213 s, the others 240 to 560 s. About 5,700 s over 16 processors is 355 s a part: crunchchecks 2,255 s in 7, writechecks 2,200 s in 6, pubchecks 1,225 s in 4.)
check_parts() { case $1 in crunchchecks) echo 7 ;; writechecks) echo 6 ;; pubchecks) echo 4 ;; *) echo "$split" ;; esac; }

# The parts: one line each, "<part> <program> <shard or -> <arguments...>".
parts=$(mktemp)
# (the rest of an app-check program is short: its line goes last, so that the long parts start first)
rests=$(mktemp)
for A in "$@"; do
    N=${A%%:*}; P=build/$N$ext
    if [ "$N" != "$A" ]; then
        # A named part: k of n.
        k=${A#*:}; n=${k#*/}; k=${k%/*}
        case $N in
        *checks)
            echo "$N.part$k $N $k/$n $LONG" >> "$parts"
            if [ "$k" -eq "$n" ]; then
                rest=$(QT_QPA_PLATFORM=offscreen "$P" -functions 2>/dev/null | sed 's/()$//' | grep -vxF "$(echo $LONG | tr ' ' '\n')" | grep -vxE 'initTestCase|cleanupTestCase' | tr '\n' ' ')
                echo "$N.rest $N - $rest" >> "$rests"
            fi ;;
        crunchtests|sheettests|jdtests|jptests)
            args=$(QT_QPA_PLATFORM=offscreen "$P" --classes 2>/dev/null | awk -v k="$k" -v n="$n" -v hold="$LAST_PART_HOLDS" -v w="$(echo $WEIGHTS)" '
                BEGIN { m = split(w, a, /[ \n]+/); for (i = 1; i <= m; i++) { split(a[i], kv, "="); wt[kv[1]] = kv[2] } }
                NF { c[++t] = $0; v[t] = ($0 in wt) ? wt[$0] : 1 }
                END {
                    if (n > 1) sum[n] = hold
                    # (heaviest first, ties in the order of the list; each to the part with the least so far, the lower part number on a tie)
                    for (i = 1; i <= t; i++) { best = 0; for (j = 1; j <= t; j++) if (!done[j] && (best == 0 || v[j] > v[best])) best = j; done[best] = 1
                        p = 1; for (q = 2; q <= n; q++) if (sum[q] < sum[p]) p = q
                        sum[p] += v[best]; if (p == k) printf "--class %s ", c[best] }
                }')
            [ -n "$args" ] && echo "$N.part$k $N - $args" >> "$parts" ;;
        *) echo "ci_tests.sh: $N cannot run in parts" >&2; exit 2 ;;
        esac
        continue
    fi
    if [ "$split" -le 1 ]; then echo "$N $N -" >> "$parts"; continue; fi
    case $N in
    *checks)
        cp_n=$(check_parts "$N")
        for k in $(seq 1 "$cp_n"); do echo "$N.part$k $N $k/$cp_n $LONG" >> "$parts"; done
        rest=$(QT_QPA_PLATFORM=offscreen "$P" -functions 2>/dev/null | sed 's/()$//' | grep -vxF "$(echo $LONG | tr ' ' '\n')" | grep -vxE 'initTestCase|cleanupTestCase' | tr '\n' ' ')
        echo "$N.rest $N - $rest" >> "$rests" ;;
    crunchtests|sheettests|jdtests|jptests)
        # (dealt by the weights, as the halves above are: taking every n-th class in the order of the list gave parts of 370, 274, 253, and 205 seconds
        # for crunchtests on our Windows machine, Nov 19 2026)
        list=$(QT_QPA_PLATFORM=offscreen "$P" --classes 2>/dev/null)
        for k in $(seq 1 "$split"); do
            args=$(echo "$list" | awk -v k="$k" -v n="$split" -v w="$(echo $WEIGHTS)" '
                BEGIN { m = split(w, a, /[ \n]+/); for (i = 1; i <= m; i++) { split(a[i], kv, "="); wt[kv[1]] = kv[2] } }
                NF { c[++t] = $0; v[t] = ($0 in wt) ? wt[$0] : 1 }
                END {
                    for (i = 1; i <= t; i++) { best = 0; for (j = 1; j <= t; j++) if (!done[j] && (best == 0 || v[j] > v[best])) best = j; done[best] = 1
                        p = 1; for (q = 2; q <= n; q++) if (sum[q] < sum[p]) p = q
                        sum[p] += v[best]; if (p == k) printf "--class %s ", c[best] }
                }')
            [ -n "$args" ] && echo "$N.part$k $N - $args" >> "$parts"
        done ;;
    # (flowtests is one big class: the program itself takes every n-th test function of it, --part k/n in tests/testrunner.cpp; its test names on a
    # command line ran past what xargs takes on Windows, Nov 14 2026. writetests is one big class too and still runs whole: with the shared runner
    # eight of its spelling tests failed on our Linux CI machines, in parts, though not on the lead machine, and why is not yet known; Nov 19 2026.)
    flowtests)
        for k in $(seq 1 "$split"); do echo "$N.part$k $N - --part $k/$split" >> "$parts"; done ;;
    *) echo "$N $N -" >> "$parts" ;;
    esac
done

cat "$rests" >> "$parts"; rm -f "$rests"
# (xargs -L takes a line that ends in a blank as going on to the next one)
# (not sed -i: macOS's sed reads the next argument as a backup suffix, leaves the blanks, and a part's line runs on into the next one's)
sed 's/[[:space:]]*$//' "$parts" > "$parts.trim" && mv "$parts.trim" "$parts"
# shellcheck disable=SC2016
xargs -P "$jobs" -L 1 bash -c 'id=$1; prog=$2; shard=$3; shift 3; started=$(date +%s)
    if [ "$shard" != "-" ]; then export JO_APPCHECK_SHARD=$shard; fi
    # (a home folder of its own for each part, as tools/gate.sh gives its parts: the four parts of writetests, side by side in one home, changed the
    # spelling choices of one another and eight tests failed on Linux; Nov 19 2026. macOS keeps its one home: a program there asks the system, not HOME.
    # No apostrophe in these lines: they are inside the quoted script that xargs runs.)
    h="$PWD/.part-home/$id"; mkdir -p "$h"
    case "$(uname -s)" in
    Linux) export HOME="$h" XDG_CONFIG_HOME="$h/.config" XDG_DATA_HOME="$h/.local/share" XDG_CACHE_HOME="$h/.cache" ;;
    esac
    # (Windows and macOS: no variable moves the data and cache folders there, Qt asks the system and ignores APPDATA, LOCALAPPDATA, and HOME. Each test program
    # isolates itself: tests/isolatesettings.h turns on Qt test mode and names the process uniquely, and the folders are taken away at exit.)
    export JP_CLASS_TIMES=1
    # (a program that has finished its run, and written <part>.done (JP_DONE_FILE, tests/testrunner.cpp), and then uses no CPU for a long time is stuck at exit: tools/ci_wait_exit.sh
    # prints what it is doing and gives it up, where a step that waits for it waits for the 45 minutes of the step, and the program, which nothing ends, keeps the Qt folders files; Nov 23 2026,
    # Azure runner, run 45275261813. A slow exit that is still working is waited for.)
    rm -f "$id.done"; export JP_DONE_FILE="$PWD/$id.done"
    "build/$prog'"$ext"'" "$@" -v1 -o "$id-results.txt,txt" -o -,txt > "$id.log" 2>&1 &
    pid=$!
    # (the real status of the program is collected with wait on every path where it is gone, and is the code of the part; 97 = given up at exit, with a zero status. Many test programs
    # (QTEST_MAIN) never write a done file, so a missing one with status 0 is no failure, Dec 4 2026)
    # (a program has a time limit by its name, tools/ci_limits.sh: one that has not ended when it has passed is ended with its process tree and fails as TIMED OUT: <program>, the others go on)
    if bash tools/ci_wait_exit.sh "$pid" "$id" "$(bash tools/ci_limits.sh "$prog")" > "$id.stuck" 2>&1; then wait "$pid"; echo $? > "$id.code"
    else cat "$id.stuck" >> "$id.log"; c=$(cat "$id.done" 2>/dev/null); echo $(( ${c:-0} == 0 ? 97 : c )) > "$id.code"; fi
    echo "$id finished in $(( $(date +%s) - started )) s"' _ < "$parts"

# (macOS has no timeout command; Homebrew's coreutils name it gtimeout; without either, the debugger runs unbounded under the step's own time limit)
T=$(command -v timeout || command -v gtimeout || true)

code=0
while read -r ID N SHARD ARGS; do
    P=build/$N$ext
    ncode=$(cat "$ID.code" 2>/dev/null || echo 1)
    echo "--- $ID-results.txt"; cat "$ID-results.txt" 2>/dev/null || echo "(no results file: the program did not start)"
    echo "$ID exit code: $ncode"
    # (the seconds of each test class, to deal the classes by: WEIGHTS below)
    grep -a '^CLASSTIME ' "$ID.log" 2>/dev/null | tr -d '\r' | sort -k3 -n -r | head -12 | sed "s/^/$ID /"
    if [ "$ncode" -ne 0 ]; then echo "--- $ID.log (the end)"; tail -60 "$ID.log"; fi
    # (the program was given up on: its name on a line of its own, for whoever reads the job's summary)
    if grep -aq '^TIMED OUT: ' "$ID.log" 2>/dev/null; then echo "TIMED OUT: $N (part $ID)"; fi
    # (macOS test job only, JO_RETRY_ONCE=1: a program that failed runs ONE more time; passing the second time lists its first failures as RETRIED-PASSED
    # lines for the landing tools and the job summary, tools/ci_retry_once.sh)
    if [ "$ncode" -ne 0 ] && [ "${JO_RETRY_ONCE:-}" = 1 ]; then
        # shellcheck disable=SC2086
        bash tools/ci_retry_once.sh "$ID" "$P" "$SHARD" $ARGS
        ncode=$(cat "$ID.code" 2>/dev/null || echo 1)
        [ "$ncode" -eq 0 ] && continue
    fi
    # A crash: a nonzero exit with no failed test in the totals (QtTest exits with the number of failures; a program of several classes
    # prints a totals line for each class that finished, so a totals line alone doesn't say the program did). The stack of the first
    # crash is in the log; a crash can depend on the tests before it, so the part runs again as it did.
    failed=$(grep -oE 'Totals: [0-9]+ passed, [0-9]+ failed' "$ID-results.txt" 2>/dev/null | awk '{s += $4} END {print s + 0}')
    # (not for a program that was given up at exit: it ran to its end, and the debugger would wait for the same hang)
    if [ "$ncode" -ne 0 ] && [ "$failed" -eq 0 ] && ! grep -aqE 'STUCK AT EXIT|^TIMED OUT: ' "$ID.log" 2>/dev/null; then
        echo "--- stack of the crash of $ID"
        if [ "$SHARD" != "-" ]; then export JO_APPCHECK_SHARD=$SHARD; else unset JO_APPCHECK_SHARD; fi
        # shellcheck disable=SC2086
        if [ "${RUNNER_OS:-}" = "macOS" ]; then
            $T ${T:+900} lldb --batch -o run -k "thread backtrace all -c 30" -- "$P" -silent $ARGS 2>&1 | tail -120
        else
            G=gdb
            if [ "${RUNNER_OS:-}" = "Windows" ]; then G="$(cygpath -u "$IQTA_TOOLS")/mingw1310_64/bin/gdb.exe"; fi
            $T ${T:+900} "$G" -q -batch -ex run -ex "thread apply all bt 30" --args "$P" -silent $ARGS 2>&1 | grep -v '^\[' | tail -120
        fi
    fi
    if [ "$code" -eq 0 ]; then code=$ncode; fi
done < "$parts"
rm -f "$parts"
exit $code
