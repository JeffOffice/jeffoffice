#!/bin/sh
# Runs apt-get for a workflow step, and runs it again if it fails (a package mirror that is syncing makes an index or a package fail to fetch for a few minutes, exit 100).
#     sh tools/ci_apt.sh update
#     sh tools/ci_apt.sh install -y ninja-build ccache
# Three tries in all, with a pause that grows (JO_APT_PAUSE seconds, default 15, then twice that) between them; every failed try's last lines are shown, and the exit status is the last
# try's when all three fail. The command is `sudo apt-get`; JO_APT_CMD names another one (the test, tools/test_ci_apt.sh, uses a fake). JO_APT_TRIES sets the number of tries.
tries=${JO_APT_TRIES:-3}
pause=${JO_APT_PAUSE:-15}
n=1
while :; do
    out=$(mktemp "${TMPDIR:-/tmp}/ci_apt.XXXXXX") || exit 1
    if [ -n "${JO_APT_CMD:-}" ]; then $JO_APT_CMD "$@" >"$out" 2>&1; else sudo apt-get "$@" >"$out" 2>&1; fi
    code=$?
    cat "$out"
    if [ "$code" -eq 0 ]; then rm -f "$out"; exit 0; fi
    echo "ci_apt: 'apt-get $*' failed (exit $code), try $n of $tries; the last lines:"
    tail -n 5 "$out" | sed 's/^/    /'
    rm -f "$out"
    if [ "$n" -ge "$tries" ]; then
        echo "::error::apt-get $* failed $tries times (last exit $code)"
        exit "$code"
    fi
    echo "ci_apt: waiting $pause seconds, then trying again"
    sleep "$pause"
    pause=$((pause * 2))
    n=$((n + 1))
done
