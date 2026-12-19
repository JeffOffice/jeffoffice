#!/bin/sh
# Downloads a file for a workflow step, and tries again when the download fails (a release page that answers late, a connection that drops).
#     sh tools/ci_fetch.sh <url> <output file>
# JO_FETCH_TRIES tries (default 4; anything but a whole number of 1 or more counts as 1), with a pause that doubles (JO_FETCH_PAUSE seconds, default 10, then 20, then
# 40). A try that cannot connect in 30 seconds, moves under 1000 bytes a second for 30 seconds, or takes 2 minutes in all is ended. No pause starts after
# JO_FETCH_BUDGET seconds (default 480) since the script began, so a download that fails anyway costs 10 minutes at most. A server's answer of 403, 404, or 410
# is final and is not tried again. A server's error page is never kept as the file (curl -f), and a failed try's partial file is removed. The exit status is 1
# when the download failed.
url=${1:?usage: ci_fetch.sh <url> <output file>}
out=${2:?usage: ci_fetch.sh <url> <output file>}
tries=${JO_FETCH_TRIES:-4}
case $tries in ''|*[!0-9]*) tries=1 ;; esac
[ "$tries" -ge 1 ] 2>/dev/null || tries=1
pause=${JO_FETCH_PAUSE:-10}
budget=${JO_FETCH_BUDGET:-480}
start=$(date +%s)
n=1
while :; do
    code=$(${JO_FETCH_CURL:-curl} -fsSL --connect-timeout 30 --speed-limit 1000 --speed-time 30 --max-time 120 -o "$out.part" -w '%{http_code}' "$url")
    status=$?
    if [ "$status" -eq 0 ]; then mv "$out.part" "$out"; exit 0; fi
    rm -f "$out.part"
    echo "ci_fetch: $url failed (curl $status, answer $code), try $n of $tries"
    case $code in 403|404|410) echo "::error::$url answered $code: not tried again"; exit 1 ;; esac
    now=$(date +%s)
    if [ "$n" -ge "$tries" ] || [ $((now - start + pause)) -gt "$budget" ]; then
        echo "::error::$url could not be downloaded ($n tries)"
        exit 1
    fi
    echo "ci_fetch: waiting $pause seconds, then trying again"
    sleep "$pause"
    pause=$((pause * 2))
    n=$((n + 1))
done
