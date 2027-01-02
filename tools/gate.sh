#!/bin/bash
# The merge gate, faster: the same builds, checks, and suites as the lead's gate, with the app-check suites split into parts that run side by side.
# Usage: tools/gate.sh <worktree> <log>        (JO_JOBS = compile jobs, JO_GATE_JOBS = suites running at once, JO_GATE_SHARDS = parts of each app-check suite)
# The biggest other suites run in JO_GATE_SPLIT parts too (their test classes, or for the two single-class ones their test functions).
# (the split of the other suites is by the times in tools/gate_times.json, tools/gate_plan.py; JO_GATE_XML=1 makes every part write QtTest XML, and tools/gate_times.py <log> --write makes that file)
# Each app-check suite (the programs named *checks) runs its three long tests in JO_GATE_SHARDS parts (JO_APPCHECK_SHARD=k/n, see tests/appchecks/appchecks.cpp);
# one more run does the rest of its tests. Every part checks its own commands, and all together check the same ones as one run does.
set -u
W=${1:?worktree}; L=${2:?log}; : > "$L"
cd "$W" || exit 1
PAR=${JO_GATE_JOBS:-16}
# (parts of each app-check suite: JO_GATE_SHARDS for all of them, or by the suite: so that no one function of a part runs long; measured Nov 27, one part of four took up to 155 s in crunchchecks)
shards_of() { if [ -n "${JO_GATE_SHARDS:-}" ]; then echo "$JO_GATE_SHARDS"; else case $1 in crunchchecks) echo 8;; writechecks) echo 6;; *) echo 5;; esac; fi; }
LONG="everyCommandOnABlankDocument everyCommandOnADocumentFromAFile commandsNeverRun screenReaderNames"
# Longest first, so the last ones to start are the short ones.
SUITES="crunchchecks writechecks crunchtests writetests officetests pubchecks deckchecks sheettests flowtests jdtests jptests odttests wmltests writefieldtests writeformulaagreetests writefiletests writetemplatetests writemarkstests writehometests writeselecttests writerepeattests writeshapeedittests writeinfotests writeinserttests writepapertests writemailtests writeodttests writerefstests writereviewtests writelangdetecttests writetabs2tests writedrawtests writetailtests writesecmovetests writeobjmenutests deckobjmenutests pubobjmenutests crunchobjmenutests exittests launchertests"
# (only the suites this tree has: a suite a later branch adds is skipped on trees without it)
HAVE=$(grep -rhoE 'add_executable\((\w+)' --include=CMakeLists.txt . | sed 's/add_executable(//' | sort -u)
SUITES=$(for s in $SUITES; do case $s in *checks) echo $s;; *) echo "$HAVE" | grep -qx "$s" && echo $s;; esac; done | tr '\n' ' ')
for c in check_layers check_translate_calls check_plurals check_plain_text check_ui_style check_third_party check_deb_copyright check_feature_counts check_ffmpeg_components check_export_macro check_threads check_disconnect check_resource_eol check_suite_lists check_svg_door; do echo "== $c: $(python3 tools/$c.py 2>&1 | tail -1)" >> "$L"; done
# (the dialog style: a problem in any app or in libs/shell or libs/page fails the gate at once, as a failed build does)
if ! UISTYLE=$(python3 tools/check_ui_style.py 2>&1); then
  echo "FAIL!  : check_ui_style: $(echo "$UISTYLE" | tail -1)" >> "$L"; echo "STYLE CHECK FAILED" >> "$L"; echo DONE >> "$L"; exit 1
fi
# (threads and the system's locale: a problem fails the gate at once, like the dialog style)
if ! THREADS=$(python3 tools/check_threads.py 2>&1); then
  echo "FAIL!  : check_threads: $(echo "$THREADS" | tail -1)" >> "$L"; echo "THREADS CHECK FAILED" >> "$L"; echo DONE >> "$L"; exit 1
fi
# (a wildcard disconnect cuts the style sheet's hold on a widget: a problem fails the gate at once)
if ! DISC=$(python3 tools/check_disconnect.py 2>&1); then
  echo "FAIL!  : check_disconnect: $(echo "$DISC" | tail -1)" >> "$L"; echo "DISCONNECT CHECK FAILED" >> "$L"; echo DONE >> "$L"; exit 1
fi
# (the picture compare helpers use sees one changed pixel, a changed block, other sizes, and alpha: a compare that says "same" for pictures that differ fails the gate at once)
if ! PICCMP=$(python3 -I tools/test_compare_pictures.py 2>&1); then
  echo "FAIL!  : test_compare_pictures: $(echo "$PICCMP" | tail -1)" >> "$L"; echo "PICTURE COMPARE TEST FAILED" >> "$L"; echo DONE >> "$L"; exit 1
fi
# (the retries and kept copies of what the build fetches: tested with local repositories and a fake curl, nothing reaches the network)
if ! FETCHT=$(bash tools/test_bergamot_fetch.sh 2>&1 && bash tools/test_ci_fetch.sh 2>&1 && bash tools/test_ci_wait_exit.sh 2>&1); then
  echo "FAIL!  : fetch tests: $(echo "$FETCHT" | tail -1)" >> "$L"; echo "FETCH TESTS FAILED" >> "$L"; echo DONE >> "$L"; exit 1
fi
# (a test program CMake defines that the gate or a CI system does not run: a problem fails the gate at once)
if ! SLISTS=$(python3 tools/check_suite_lists.py 2>&1); then
  echo "FAIL!  : check_suite_lists: $(echo "$SLISTS" | tail -1)" >> "$L"; echo "SUITE LISTS CHECK FAILED" >> "$L"; echo DONE >> "$L"; exit 1
fi
# (a test program that does not keep its settings apart from the person's own: a problem fails the gate at once)
if ! ISOL=$(python3 tools/check_test_isolation.py 2>&1); then
  echo "FAIL!  : check_test_isolation: $(echo "$ISOL" | tail -1)" >> "$L"; echo "TEST ISOLATION CHECK FAILED" >> "$L"; echo DONE >> "$L"; exit 1
fi
echo "== hex escapes: $(git diff origin/main...HEAD 2>/dev/null | grep -cE '^\+.*\\x[0-9A-Fa-f]{2}[0-9A-Fa-f]')" >> "$L"
if ! JO_JOBS=${JO_JOBS:-12} sh /home/user/code/jeffpub79/.claude/agents-kit/wtbuild.sh $SUITES > "$L.build" 2>&1; then
  tail -15 "$L.build" >> "$L"; echo "BUILD FAILED" >> "$L"; exit 1
fi
cd build || exit 1
# (the program with the translator left out still compiles: the files that differ, syntax only)
echo "== translate off: $(python3 ../tools/check_translate_off.py . 2>&1 | tail -1)" >> "$L"
T=$(mktemp -d)
run() {  # run <log> <suite> <shard or ""> [functions...]
  local log=$1 s=$2 shard=$3; shift 3
  mkdir -p "$T/$log/.config"
  ( [ -n "$shard" ] && export JO_APPCHECK_SHARD=$shard
    # (output capped: a crashing test can make QtTest's crash handler print "Received signal" without end; one filled the disk on Nov 8)
    HOME=$T/$log XDG_CONFIG_HOME=$T/$log/.config QT_QPA_PLATFORM=offscreen JP_NO_TELEMETRY=1 JO_REQUIRE_ODF_VALIDATE=1 timeout -k 10 "$(bash "$W/tools/ci_limits.sh" "$s")" systemd-run --user --scope -p MemoryMax=12G -q ./$s ${JO_GATE_XML:+-o "$L.$log.xml,xml" -o "-,txt"} "$@" 2>&1 | head -c 200M > "$L.$log"
    # (124 = the limit of tools/ci_limits.sh passed and the program was ended: a failure that names it, and the others go on)
    [ "${PIPESTATUS[0]}" = 124 ] && echo "FAIL!  : TIMED OUT: $s" >> "$L.$log" ) &
}
wait_slot() { while [ "$(jobs -rp | wc -l)" -ge "$PAR" ]; do sleep 1; done; }
SPLIT=${JO_GATE_SPLIT:-4}
# Suites that run their test classes in JO_GATE_SPLIT parts (--class, round robin over the sorted list), and suites of one big class that run their test functions in parts.
CLASS_SPLIT="crunchtests sheettests jdtests jptests"
FUNC_SPLIT="writetests flowtests writereviewtests writedrawtests"
# A part's items come from tools/gate_plan.py. If it fails, or its parts together do not hold every item once, the gate stops: tests are never skipped without a word.
planfail() { echo "GATE PLAN FAILED: $*" | tee -a "$L" >&2; wait; echo DONE >> "$L"; exit 1; }
plan_parts() {  # plan_parts <suite> <kind> <items...>: sets PARTS_ARGS_1..n (the items of each part, one per line); fails loudly
  local s=$1 kind=$2; shift 2
  local want=$# got=0 k out
  [ "$want" -gt 0 ] || planfail "$s has no $kind to run"
  for k in $(seq 1 "$SPLIT"); do
    out=$(python3 "$W/tools/gate_plan.py" "$s" "$kind" "$SPLIT" "$k" "$@") || planfail "gate_plan.py failed for $s part $k"
    [ -n "$out" ] || { [ "$want" -lt "$SPLIT" ] || planfail "gate_plan.py printed nothing for $s part $k"; }
    got=$((got + $(printf '%s' "$out" | grep -c .)))
    eval "PART_$k=\$out"
  done
  [ "$got" -eq "$want" ] || planfail "the parts of $s hold $got of its $want $kind"
}
for s in $SUITES; do
  case $s in
    *checks)
      SHARDS=$(shards_of "$s")
      for k in $(seq 1 "$SHARDS"); do wait_slot; run "$s.part$k" "$s" "$k/$SHARDS" $LONG; done
      REST=$(QT_QPA_PLATFORM=offscreen ./$s -functions 2>/dev/null | sed 's/()$//' | grep -vxF "$(echo $LONG | tr ' ' '\n')" | tr '\n' ' ')
      wait_slot; run "$s.rest" "$s" "" $REST ;;
    *)
      if echo " $CLASS_SPLIT " | grep -q " $s "; then
        CL=$(QT_QPA_PLATFORM=offscreen ./$s --classes 2>/dev/null)
        plan_parts "$s" classes $CL
        for k in $(seq 1 "$SPLIT"); do
          eval "items=\$PART_$k"
          ARGS=$(printf '%s\n' "$items" | awk 'NF {printf "--class %s ", $0}')
          [ -n "$ARGS" ] && { wait_slot; run "$s.part$k" "$s" "" $ARGS; }
        done
      elif echo " $FUNC_SPLIT " | grep -q " $s "; then
        FL=$(QT_QPA_PLATFORM=offscreen ./$s -functions 2>/dev/null | sed 's/()$//' | grep -vxE 'initTestCase|cleanupTestCase')
        plan_parts "$s" functions $FL
        for k in $(seq 1 "$SPLIT"); do
          eval "items=\$PART_$k"
          ARGS=$(printf '%s\n' "$items" | tr '\n' ' ')
          [ -n "${ARGS// }" ] && { wait_slot; run "$s.part$k" "$s" "" $ARGS; }
        done
      else
        wait_slot; run "$s" "$s" ""
      fi ;;
  esac
done
wait
for s in $SUITES; do
  fs=$(ls "$L.$s" "$L.$s".part* "$L.$s.rest" 2>/dev/null); n=1; extra=0
  case $s in
    *checks) SHARDS=$(shards_of "$s"); n=$(echo $fs | wc -w); extra=$((2 * (n - 1) + $(echo $LONG | wc -w) * (SHARDS - 1))) ;;
    *) if echo " $FUNC_SPLIT " | grep -q " $s "; then n=$(echo $fs | wc -w); extra=$((2 * (n - 1))); fi ;;
  esac
  echo "== $s: $(grep -hE '^FAIL' $fs | head -3 | tr '\n' ' ')$(cat $fs | awk -v x=$extra -v n=$n '/^Totals/{p+=$2;f+=$4;c++} END{printf "%d classes, %d passed, %d failed", c/n,p-x,f}')" >> "$L"
done
rm -rf "${T:?}"
# (Linux: the build installed into a temporary prefix: every library resolves there, and each app starts and finds Help and its translations)
echo "== $(bash "$W/tools/check_packaged_layout.sh" "$W/build" 2>&1 | tail -4 | tr '\n' ' ')" >> "$L"
echo DONE >> "$L"
