#!/bin/bash
# Test of tools/ci_wait_exit.sh and the status handling of tools/ci_tests.sh with fake programs: a program that ended is never "stuck", even when its process
# is collected between the two reads that ask whether it is there (Dec 4 2026, run 47311998484); a program that is there and idle is.
#     bash tools/test_ci_wait_exit.sh [script to test]       (prints "ci_wait_exit tests: N ok, M failed"; exit 1 on a failure)
W=${1:-$(cd "$(dirname "$0")" && pwd)/ci_wait_exit.sh}
D=$(mktemp -d "${TMPDIR:-/tmp}/ciwaitexitXXXXXX"); cd "$D" || exit 2
ok=0; bad=0
chk() { if [ "$2" = "$3" ]; then ok=$((ok + 1)); else bad=$((bad + 1)); echo "FAIL $1: got '$2', want '$3'"; fi; }
export CI_EXIT_POLL=0.1 CI_EXIT_IDLE_POLLS=3 CI_EXIT_CAP_POLLS=6
run() { timeout -k 5 60 bash "$W" "$1" "$2" > "$2.out" 2>&1; echo $?; }
# ended and collected, no done file; kill -0 still says "there" (the process was collected between the kill and the read of its stat)
true & p=$!; wait $p
kill() { return 0; }; export -f kill
chk "ended between the two reads, no done file: not stuck" "$(run $p a)" 0
echo 0 > b.done
chk "ended between the two reads, done file: not stuck" "$(run $p b)" 0
chk "ended between the two reads: no STUCK line" "$(grep -c STUCK a.out b.out | tr '\n' ' ')" "a.out:0 b.out:0 "
unset -f kill
# the same through a real, ordinary end
echo 0 > c.done; true & p=$!
chk "ended after its done file: exit 0" "$(run $p c)" 0
wait $p
# there, with its done file written, using no CPU: stuck
echo 0 > d.done; sleep 60 & p=$!
chk "idle after its done file: stuck" "$(run $p d)" 1
chk "idle after its done file: says so" "$(grep -c 'STUCK AT EXIT' d.out)" 1
# (given up: it is ended, with its process tree)
chk "idle after its done file: ended by the script" "$(kill -0 $p 2>/dev/null && echo there || echo gone)" gone
wait $p 2>/dev/null
# over its time limit with no done file (a program that hangs before or during its tests): TIMED OUT, and ended with the child it started
bash -c 'sleep 61 & echo $! > child.pid; wait' & q=$!; sleep 0.5
out=$(CI_EXIT_POLL=0.2 timeout -k 5 60 bash "$W" $q e 2; echo "status $?")
chk "over its time limit: exit 1" "$(echo "$out" | tail -1)" "status 1"
chk "over its time limit: says TIMED OUT with the name" "$(echo "$out" | grep -c '^TIMED OUT: e:')" 1
chk "over its time limit: ended" "$(kill -0 $q 2>/dev/null && echo there || echo gone)" gone
chk "over its time limit: the program it started is ended too" "$(kill -0 "$(cat child.pid)" 2>/dev/null && echo there || echo gone)" gone
wait $q 2>/dev/null
# a program that ends before its limit is left alone
true & p=$!; wait $p
sleep 1 & r=$!
chk "ends inside its limit: exit 0" "$(timeout -k 5 60 bash "$W" $r f 30 >/dev/null 2>&1; echo $?)" 0
# the shared limits: a big program has more than a small one, and CI_PROGRAM_LIMIT sets both
L=$(dirname "$W")/ci_limits.sh
chk "limit of a big program" "$(bash "$L" crunchtests)" 1800
chk "limit of a small program" "$(bash "$L" pubobjmenutests)" 600
chk "limit set by the variable" "$(CI_PROGRAM_LIMIT=7 bash "$L" jptests)" 7
echo "ci_wait_exit tests: $ok ok, $bad failed"
cd / && rm -rf "$D"
[ "$bad" -eq 0 ]
