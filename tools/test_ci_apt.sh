#!/bin/sh
# Test of tools/ci_apt.sh with fake commands: one that fails twice and then passes, one that always fails, and one that passes at once.
#     sh tools/test_ci_apt.sh        (prints "ci_apt tests: N ok, M failed"; exit 1 on a failure)
W=$(cd "$(dirname "$0")" && pwd)/ci_apt.sh
t=$(mktemp -d) || exit 1
ok=0; bad=0
check() { if [ "$2" = "$3" ]; then ok=$((ok + 1)); else bad=$((bad + 1)); echo "FAIL: $1: wanted '$3', got '$2'"; fi; }
export TMPDIR=$t JO_APT_PAUSE=0
cat > "$t/flaky" <<'F'
#!/bin/sh
n=$(cat "$TMPDIR/count" 2>/dev/null || echo 0); n=$((n + 1)); echo $n > "$TMPDIR/count"
echo "args: $*" >> "$TMPDIR/args"
if [ "$n" -lt "${FAIL_UNTIL:-3}" ]; then echo "E: File has unexpected size (try $n). Mirror sync in progress?"; exit 100; fi
echo "done"; exit 0
F
cat > "$t/never" <<'F'
#!/bin/sh
n=$(cat "$TMPDIR/count" 2>/dev/null || echo 0); echo $((n + 1)) > "$TMPDIR/count"
echo "E: Failed to fetch"; exit 100
F
chmod +x "$t/flaky" "$t/never"
# fails twice, passes the third time
rm -f "$t/count" "$t/args"; JO_APT_CMD="$t/flaky" FAIL_UNTIL=3 sh "$W" install -y ninja-build > "$t/out" 2>&1; check "flaky exit" "$?" 0
check "flaky tries" "$(cat "$t/count")" 3
check "flaky args kept" "$(sort -u "$t/args")" "args: install -y ninja-build"
grep -q "Mirror sync" "$t/out"; check "failure text shown" "$?" 0
# always fails: three tries, non-zero exit (the command's own), the last error shown
rm -f "$t/count"; JO_APT_CMD="$t/never" sh "$W" update > "$t/out" 2>&1; check "never exit" "$?" 100
check "never tries" "$(cat "$t/count")" 3
grep -q "Failed to fetch" "$t/out"; check "last error shown" "$?" 0
# passes at once: one try
rm -f "$t/count"; JO_APT_CMD="$t/flaky" FAIL_UNTIL=1 sh "$W" update > "$t/out" 2>&1; check "fine exit" "$?" 0
check "fine tries" "$(cat "$t/count")" 1
# the pause grows: 1 s then 2 s with a pause of 1
rm -f "$t/count"; s=$(date +%s); JO_APT_PAUSE=1 JO_APT_CMD="$t/never" sh "$W" update > /dev/null 2>&1; e=$(date +%s)
[ $((e - s)) -ge 3 ]; check "pause grows (at least 3 s)" "$?" 0
rm -rf "$t"
echo "ci_apt tests: $ok ok, $bad failed"
[ "$bad" -eq 0 ]
