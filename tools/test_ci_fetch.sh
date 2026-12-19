#!/bin/bash
# Test of tools/ci_fetch.sh and tools/ci_retry.sh (a fake curl), of packaging/linux/linuxdeploy-run.sh (a fake linuxdeploy), and of what
# packaging/linux/build-packages.sh does with a kept AppImage runtime file before it does anything else.
#     bash tools/test_ci_fetch.sh        (prints "ci_fetch tests: N ok, M failed"; exit 1 on a failure; nothing here reaches the network)
here=$(cd "$(dirname "$0")" && pwd)
D=$(mktemp -d "${TMPDIR:-/tmp}/cifetchXXXXXX"); trap 'rm -rf "$D"' EXIT; cd "$D" || exit 2
ok=0; bad=0
chk() { if [ "$2" = "$3" ]; then ok=$((ok + 1)); else bad=$((bad + 1)); echo "FAIL $1: got '$2', want '$3'"; fi; }
sha() { if command -v sha256sum >/dev/null 2>&1; then sha256sum "$1" | cut -d' ' -f1; else shasum -a 256 "$1" | cut -d' ' -f1; fi; }
cat > fakecurl <<'EOS'
#!/bin/sh
n=$(cat "$COUNT" 2>/dev/null || echo 0); echo $((n + 1)) > "$COUNT"; echo "$@" >> "$ARGS"
if [ "$n" -lt "${FAKE_FAILS:-0}" ]; then printf '%s' "${FAKE_CODE:-000}"; exit 22; fi
while [ $# -gt 0 ]; do [ "$1" = -o ] && { echo data > "$2"; }; shift; done
printf 200; exit 0
EOS
chmod +x fakecurl
export COUNT="$D/count" ARGS="$D/args" JO_FETCH_PAUSE=0 JO_FETCH_CURL="$D/fakecurl"
run() { rm -f count args out; sh "$here/ci_fetch.sh" https://example.invalid/f out > log.txt 2>&1; echo $? > rc; }
FAKE_FAILS=2 run; chk "passes on the third try" "$(cat rc) $(cat count) $(cat out)" "0 3 data"
FAKE_FAILS=99 JO_FETCH_TRIES=4 run; chk "stops after four tries" "$(cat rc) $(cat count)" "1 4"
chk "no file left behind" "$(ls out out.part 2>/dev/null | wc -l)" 0
FAKE_FAILS=0 run; chk "one try when it works" "$(cat rc) $(cat count)" "0 1"
FAKE_FAILS=99 FAKE_CODE=404 run; chk "a 404 is final" "$(cat rc) $(cat count)" "1 1"
FAKE_FAILS=99 FAKE_CODE=503 run; chk "a 503 is tried again" "$(cat rc) $(cat count)" "1 4"
FAKE_FAILS=99 JO_FETCH_TRIES=0 run; chk "tries 0 counts as 1" "$(cat count)" 1
FAKE_FAILS=99 JO_FETCH_TRIES=x run; chk "tries x counts as 1" "$(cat count)" 1
FAKE_FAILS=99 JO_FETCH_PAUSE=5 JO_FETCH_BUDGET=3 run; chk "the time budget stops the pauses" "$(cat count)" 1
FAKE_FAILS=0 run; chk "curl is given time limits" "$(grep -c -e '--connect-timeout 30' -e '--max-time 120' args)" 1
# tools/ci_retry.sh: any command, the same tries
printf '#!/bin/sh\nn=$(cat "$COUNT" 2>/dev/null || echo 0); echo $((n+1)) > "$COUNT"\n[ "$n" -lt "${FAKE_FAILS:-0}" ] && exit 7\nexit 0\n' > fakecmd; chmod +x fakecmd
rm -f count; FAKE_FAILS=1 sh "$here/ci_retry.sh" ./fakecmd > log.txt 2>&1; chk "retry: passes on the second try" "$? $(cat count)" "0 2"
rm -f count; FAKE_FAILS=99 sh "$here/ci_retry.sh" ./fakecmd > log.txt 2>&1; chk "retry: four tries, the command's own exit status" "$? $(cat count)" "7 4"
rm -f count; FAKE_FAILS=99 JO_FETCH_TRIES=0 sh "$here/ci_retry.sh" ./fakecmd > log.txt 2>&1; chk "retry: tries 0 counts as 1" "$(cat count)" 1
# packaging/linux/linuxdeploy-run.sh: a failure that leaves no AppImage is run again, a bounded number of times; nothing else is
cat > fakeld <<'EOS'
#!/bin/sh
n=$(cat "$COUNT" 2>/dev/null || echo 0); echo $((n + 1)) > "$COUNT"
if [ "$n" -lt "${FAKE_FAILS:-0}" ]; then [ -n "${FAKE_LEAVE:-}" ] && echo partial > "$LDAI_OUTPUT"; exit 1; fi
echo ok > "$LDAI_OUTPUT"; exit 0
EOS
chmod +x fakeld
. "$here/../packaging/linux/linuxdeploy-run.sh"
ld="$D/fakeld"; export LDAI_OUTPUT="$D/App.AppImage" APPIMAGE_PAUSE=0
ldrun() { rm -f count App.AppImage; run_linuxdeploy "$@" > ld.txt 2>&1; echo $? > ldrc; }
FAKE_FAILS=2 ldrun --appdir x --output appimage; chk "linuxdeploy: fails twice, passes on the third run" "$(cat ldrc) $(cat count) $(test -s App.AppImage && echo file)" "0 3 file"
FAKE_FAILS=99 ldrun --appdir x --output appimage; chk "linuxdeploy: three runs, then the failure" "$(cat ldrc) $(cat count)" "1 3"
FAKE_FAILS=99 APPIMAGE_TRIES=0 ldrun --appdir x --output appimage; chk "linuxdeploy: tries 0 counts as 1" "$(cat count)" 1
FAKE_FAILS=1 FAKE_LEAVE=1 ldrun --appdir x --output appimage; chk "linuxdeploy: a failure that left a file is final" "$(cat ldrc) $(cat count)" "1 1"
FAKE_FAILS=1 ldrun --appdir x; chk "linuxdeploy: no AppImage asked for: not repeated" "$(cat ldrc) $(cat count)" "1 1"
FAKE_FAILS=1 LDAI_RUNTIME_FILE=/x ldrun --appdir x --output appimage; chk "linuxdeploy: a kept runtime: not repeated" "$(cat ldrc) $(cat count)" "1 1"
# the kept runtime file (a copy of build-packages.sh in a small tree: it stops at the first step after the check)
mkdir -p t/packaging/linux b o; echo 'project(JeffPub VERSION 1.0 LANGUAGES CXX)' > t/CMakeLists.txt
cp "$here/../packaging/linux/build-packages.sh" "$here/../packaging/linux/linuxdeploy-run.sh" t/packaging/linux/; echo runtime > rt
good=$(sha rt)
bp() { APPIMAGE_RUNTIME_FILE="$D/rt" QMAKE=/nonexistent bash t/packaging/linux/build-packages.sh b o > bp.txt 2>&1; echo $? > bprc; }
printf '# none\n' > t/packaging/linux/appimage-runtime.sha256; bp
chk "no hash on record: said so, not used" "$(grep -c 'was not used: no hash is recorded' bp.txt)" 1
chk "no hash on record: the build goes on" "$(grep -c 'passed to the packaging tool\|expected' bp.txt)" 0
printf '%s  runtime-x86_64\n' "$(printf 'x' | sha256sum 2>/dev/null | cut -d' ' -f1)" > t/packaging/linux/appimage-runtime.sha256; bp
chk "another file than the recorded one: refused" "$(grep -c 'expected' bp.txt)" 1
printf '%s  runtime-x86_64\n' "$good" > t/packaging/linux/appimage-runtime.sha256; bp
chk "the recorded file: passed to the tool, said so" "$(grep -c 'matches the recorded hash and is passed to the packaging tool' bp.txt) $(grep -c 'expected' bp.txt)" "1 0"
echo "ci_fetch tests: $ok ok, $bad failed"
[ "$bad" -eq 0 ]
