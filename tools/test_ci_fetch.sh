#!/bin/bash
# Test of tools/ci_fetch.sh (a fake curl), and of the checks packaging/linux/build-packages.sh makes of a kept AppImage runtime file before it does anything else.
#     bash tools/test_ci_fetch.sh        (prints "ci_fetch tests: N ok, M failed"; exit 1 on a failure; nothing here reaches the network)
here=$(cd "$(dirname "$0")" && pwd)
D=$(mktemp -d "${TMPDIR:-/tmp}/cifetchXXXXXX"); trap 'rm -rf "$D"' EXIT; cd "$D" || exit 2
ok=0; bad=0
chk() { if [ "$2" = "$3" ]; then ok=$((ok + 1)); else bad=$((bad + 1)); echo "FAIL $1: got '$2', want '$3'"; fi; }
cat > fakecurl <<'EOS'
#!/bin/sh
n=$(cat "$COUNT" 2>/dev/null || echo 0); echo $((n + 1)) > "$COUNT"
[ "$n" -lt "${FAKE_FAILS:-0}" ] && exit 22
while [ $# -gt 0 ]; do [ "$1" = -o ] && { echo data > "$2"; }; shift; done
exit 0
EOS
chmod +x fakecurl
export COUNT="$D/count" JO_FETCH_PAUSE=0 JO_FETCH_CURL="$D/fakecurl"
run() { rm -f count out; sh "$here/ci_fetch.sh" https://example.invalid/f out > log.txt 2>&1; echo $? > rc; }
FAKE_FAILS=2 run; chk "passes on the third try" "$(cat rc) $(cat count) $(cat out)" "0 3 data"
FAKE_FAILS=99 JO_FETCH_TRIES=4 run; chk "stops after four tries" "$(cat rc) $(cat count)" "1 4"
chk "no file left behind" "$(ls out out.part 2>/dev/null | wc -l)" 0
FAKE_FAILS=0 run; chk "one try when it works" "$(cat rc) $(cat count)" "0 1"
# tools/ci_retry.sh: any command, the same tries
printf '#!/bin/sh\nn=$(cat "$COUNT" 2>/dev/null || echo 0); echo $((n + 1)) > "$COUNT"\n[ "$n" -lt "${FAKE_FAILS:-0}" ] && exit 7\nexit 0\n' > fakecmd; chmod +x fakecmd
rm -f count; FAKE_FAILS=1 sh "$here/ci_retry.sh" ./fakecmd > log.txt 2>&1; chk "retry: passes on the second try" "$? $(cat count)" "0 2"
rm -f count; FAKE_FAILS=99 sh "$here/ci_retry.sh" ./fakecmd > log.txt 2>&1; chk "retry: four tries, the command's own exit status" "$? $(cat count)" "7 4"
# the kept runtime file: checked against the hash on record before use (a copy of the script in a small tree, which stops at the first step after the check)
mkdir -p t/packaging/linux b o; echo 'project(JeffPub VERSION 1.0 LANGUAGES CXX)' > t/CMakeLists.txt
cp "$here/../packaging/linux/build-packages.sh" t/packaging/linux/; echo runtime > rt
good=$(sha256sum rt | cut -d' ' -f1)
bp() { APPIMAGE_RUNTIME_FILE="$D/rt" QMAKE=/nonexistent bash t/packaging/linux/build-packages.sh b o > bp.txt 2>&1; echo $? > bprc; }
printf '# none\n' > t/packaging/linux/appimage-runtime.sha256; bp
chk "kept runtime, no hash on record: refused" "$(cat bprc) $(grep -c 'holds no hash' bp.txt)" "1 1"
printf '%s  runtime-x86_64\n' "$(printf 'x' | sha256sum | cut -d' ' -f1)" > t/packaging/linux/appimage-runtime.sha256; bp
chk "kept runtime, another file: refused" "$(cat bprc) $(grep -c 'expected' bp.txt)" "1 1"
printf '%s  runtime-x86_64\n' "$good" > t/packaging/linux/appimage-runtime.sha256; bp
chk "kept runtime, the recorded file: accepted" "$(grep -c 'holds no hash\|expected' bp.txt)" 0
echo "ci_fetch tests: $ok ok, $bad failed"
[ "$bad" -eq 0 ]
