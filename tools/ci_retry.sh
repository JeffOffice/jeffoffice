#!/bin/sh
# Runs a command that fetches from the network for a workflow step, and runs it again when it fails (a package index or mirror that answers late).
#     sh tools/ci_retry.sh brew install ninja
# JO_FETCH_TRIES tries (default 4; anything but a whole number of 1 or more counts as 1), with a pause that doubles (JO_FETCH_PAUSE seconds, default 10, then 20, then
# 40); no pause starts after JO_FETCH_BUDGET seconds (default 480) since the script began. The exit status is the last try's. (The command's own time is not limited here.)
tries=${JO_FETCH_TRIES:-4}
case $tries in ''|*[!0-9]*) tries=1 ;; esac
[ "$tries" -ge 1 ] 2>/dev/null || tries=1
pause=${JO_FETCH_PAUSE:-10}
budget=${JO_FETCH_BUDGET:-480}
start=$(date +%s)
n=1
while :; do
    "$@" && exit 0
    code=$?
    echo "ci_retry: '$*' failed (exit $code), try $n of $tries"
    now=$(date +%s)
    if [ "$n" -ge "$tries" ] || [ $((now - start + pause)) -gt "$budget" ]; then
        echo "::error::$* failed ($n tries, last exit $code)"
        exit "$code"
    fi
    echo "ci_retry: waiting $pause seconds, then trying again"
    sleep "$pause"
    pause=$((pause * 2))
    n=$((n + 1))
done
