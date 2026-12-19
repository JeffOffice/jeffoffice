#!/bin/sh
# Downloads a file for a workflow step, and tries again when the download fails (a release page that answers late, a connection that drops).
#     sh tools/ci_fetch.sh <url> <output file>
# JO_FETCH_TRIES tries (default 4), with a pause that doubles (JO_FETCH_PAUSE seconds, default 20, then 40, then 80). A server's error page is never kept as the file
# (curl -f), and a failed try's partial file is removed. The exit status is 1 when every try failed.
url=${1:?usage: ci_fetch.sh <url> <output file>}
out=${2:?usage: ci_fetch.sh <url> <output file>}
tries=${JO_FETCH_TRIES:-4}
pause=${JO_FETCH_PAUSE:-20}
n=1
while :; do
    if ${JO_FETCH_CURL:-curl} -fsSL -o "$out.part" "$url"; then mv "$out.part" "$out"; exit 0; fi
    rm -f "$out.part"
    echo "ci_fetch: $url failed, try $n of $tries"
    if [ "$n" -ge "$tries" ]; then
        echo "::error::$url could not be downloaded in $tries tries"
        exit 1
    fi
    echo "ci_fetch: waiting $pause seconds, then trying again"
    sleep "$pause"
    pause=$((pause * 2))
    n=$((n + 1))
done
