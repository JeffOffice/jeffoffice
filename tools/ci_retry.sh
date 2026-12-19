#!/bin/sh
# Runs a command that fetches from the network for a workflow step, and runs it again when it fails (a package index or mirror that answers late).
#     sh tools/ci_retry.sh brew install ninja
# JO_FETCH_TRIES tries (default 4), with a pause that doubles (JO_FETCH_PAUSE seconds, default 20, then 40, then 80). The exit status is the last try's.
tries=${JO_FETCH_TRIES:-4}
pause=${JO_FETCH_PAUSE:-20}
n=1
while :; do
    "$@" && exit 0
    code=$?
    echo "ci_retry: '$*' failed (exit $code), try $n of $tries"
    if [ "$n" -ge "$tries" ]; then
        echo "::error::$* failed $tries times (last exit $code)"
        exit "$code"
    fi
    echo "ci_retry: waiting $pause seconds, then trying again"
    sleep "$pause"
    pause=$((pause * 2))
    n=$((n + 1))
done
