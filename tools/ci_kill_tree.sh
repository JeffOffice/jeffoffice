#!/bin/bash
# Ends a process and everything it started: usage  ci_kill_tree.sh <pid>      (tools/ci_wait_exit.sh calls it when a program is given up)
# Linux and macOS: the whole tree gets SIGKILL at once. Windows: tools/ci_kill_tree.ps1 (three ways, the last one the system's management service, which ended a program the two
# ordinary ways could not: Dec 22 2026). Prints what it did; exit status 0 when the process is gone.
pid=$1
case $(uname -s) in
Linux | Darwin)
    tree() { local p; echo "$1"; for p in $(pgrep -P "$1" 2>/dev/null); do tree "$p"; done; }
    all=$(tree "$pid")
    # shellcheck disable=SC2086
    kill -KILL $all 2>/dev/null
    echo "ended process $pid and what it started ($(echo $all | wc -w | tr -d ' ') in all) with SIGKILL" ;;
*)
    w=$(cat /proc/"$pid"/winpid 2>/dev/null || echo "$pid")
    kill -KILL "$pid" 2>/dev/null
    T=$(command -v timeout || true)
    $T ${T:+-k 5 90} powershell -NoProfile -NonInteractive -ExecutionPolicy Bypass -File "$(cygpath -w "$(cd "$(dirname "$0")" && pwd)/ci_kill_tree.ps1" 2>/dev/null || echo "$(dirname "$0")/ci_kill_tree.ps1")" -Ids "$w" 2>&1 | tr -d '\r' ;;
esac
# (gone: not there, or there only as a zombie that its parent has yet to collect)
for _ in 1 2 3 4 5; do
    kill -0 "$pid" 2>/dev/null || exit 0
    if [ "$(uname -s)" = Linux ]; then st=$(sed 's/^.*) //' /proc/"$pid"/stat 2>/dev/null | cut -c1); else st=$(ps -o stat= -p "$pid" 2>/dev/null | cut -c1); fi
    [ "$st" = Z ] && exit 0
    sleep 1
done
echo "process $pid is STILL THERE"
exit 1
