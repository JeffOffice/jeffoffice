#!/bin/bash
# Test of cmake/bergamot_fetch.cmake (the network steps of the translation engine's source) with small local repositories laid out as the engine's are, and a fake git.
#     bash tools/test_bergamot_fetch.sh        (prints "bergamot_fetch tests: N ok, M failed"; exit 1 on a failure; nothing here reaches the network)
# BERGAMOT_FETCH_FILE names another copy of the file to test (the test of the test: a copy with its retries or checks taken out must fail).
here=$(cd "$(dirname "$0")" && pwd)
FILE=${BERGAMOT_FETCH_FILE:-$here/../cmake/bergamot_fetch.cmake}
CASE_FILE=$here/test_bergamot_fetch.cmake
D=$(mktemp -d "${TMPDIR:-/tmp}/bgfetchXXXXXX"); trap 'rm -rf "$D"' EXIT; cd "$D" || exit 2
ok=0; bad=0
chk() { if [ "$2" = "$3" ]; then ok=$((ok + 1)); else bad=$((bad + 1)); echo "FAIL $1: got '$2', want '$3'"; fi; }
export GIT_AUTHOR_NAME=t GIT_AUTHOR_EMAIL=t@example.com GIT_COMMITTER_NAME=t GIT_COMMITTER_EMAIL=t@example.com
export GIT_CONFIG_COUNT=1 GIT_CONFIG_KEY_0=protocol.file.allow GIT_CONFIG_VALUE_0=always GIT_CONFIG_GLOBAL=/dev/null GIT_CONFIG_SYSTEM=/dev/null
G() { git -c init.defaultBranch=main "$@" >/dev/null 2>&1; }
leaf() { mkdir -p "$1" && (cd "$1" && G init -q && echo "$1" > f && G add f && G commit -qm init); }
# the engine's layout: marian-dev (intgemm, ruy with cpuinfo, sentencepiece, simd_utils) and ssplit-cpp below the engine
for r in cpuinfo intgemm sentencepiece simd_utils ssplit; do leaf $r; done
leaf ruy; (cd ruy && G submodule add "$D/cpuinfo" third_party/cpuinfo && G commit -qm sub)
leaf marian; (cd marian && for m in intgemm ruy sentencepiece simd_utils; do G submodule add "$D/$m" src/3rd_party/$m; done && G commit -qm subs)
leaf engine; (cd engine && G submodule add "$D/marian" 3rd_party/marian-dev && G submodule add "$D/ssplit" 3rd_party/ssplit-cpp && G commit -qm subs)
clone_all() { git clone -q --recurse-submodules "$D/engine" "$1" >/dev/null 2>&1; }
clone_all kept_old
(cd engine && echo more > g && G add g && G commit -qm newer)
COMMIT=$(git -C engine rev-parse HEAD)
clone_all kept_has
git clone -q "$D/engine" kept_nosub >/dev/null 2>&1
cat > fakegit <<'EOS'
#!/bin/sh
n=$(cat "$COUNT" 2>/dev/null || echo 0); echo $((n + 1)) > "$COUNT"
[ "$n" -ge "${FAKE_OK_AFTER:-99}" ] && { echo fine; exit 0; }
echo "fatal: unable to access 'https://example.invalid/x.git/': Could not resolve host" >&2; exit 128
EOS
chmod +x fakegit
run() { # run <case> <git> <url> <raw> : stdout and stderr in out.txt, the exit code in rc
  cmake -DCASE="$1" -DFILE="$FILE" -DJO_GIT="$2" -DJO_BERGAMOT_GIT="$3" -DJO_BERGAMOT_COMMIT="$COMMIT" -DRAW="$D/$4" -P "$CASE_FILE" > out.txt 2>&1; echo $? > rc
}
export JO_FETCH_PAUSE=0 COUNT="$D/count"
mkdir fakework

# 1. a failing command is tried JO_FETCH_TRIES times, then stops with git's own message
rm -f count; JO_FETCH_TRIES=4 run net "$D/fakegit" x fakework
chk "retry: stops" "$(cat rc)" 1; chk "retry: four tries" "$(cat count)" 4
chk "retry: original message, after the tries" "$(tr -s ' \n' '  ' < out.txt | grep -c "in 4 tries: fatal: unable to access 'https://example.invalid/x.git/': Could not resolve host")" 1
# 2. it passes when a later try does
rm -f count; FAKE_OK_AFTER=2 JO_FETCH_TRIES=4 run net "$D/fakegit" x fakework
chk "retry: passes on the third try" "$(cat rc) $(cat count)" "0 3"
# 3. a kept copy that holds the commit and its submodules is used with the network unreachable
rm -rf raw3; JO_BERGAMOT_KEPT="$D/kept_has" JO_FETCH_TRIES=1 run clone git "$D/nonexistent.git" raw3
chk "kept: used offline" "$(cat rc)" 0; chk "kept: it is the origin" "$(grep -c "origin $D/kept_has" out.txt)" 1
chk "kept: at the pin" "$(grep -c "head $COMMIT" out.txt)" 1
chk "kept: marian's file there" "$(test -f kept_has/3rd_party/marian-dev/src/3rd_party/ruy/third_party/cpuinfo/f && echo yes)" yes
# 4. a kept copy that lacks the commit is not used: with the network unreachable the build stops, with it reachable the source is fetched, and the copy is updated
rm -rf raw4; JO_BERGAMOT_KEPT="$D/kept_old" JO_FETCH_TRIES=2 run clone git "$D/nonexistent.git" raw4
chk "lacking: unreachable stops" "$(cat rc)" 1; chk "lacking: not used" "$(grep -c "origin $D/kept_old" out.txt)" 0
rm -rf raw5; JO_BERGAMOT_KEPT="$D/kept_old" JO_FETCH_TRIES=2 run clone git "file://$D/engine" raw5
chk "lacking: falls through to the fetch" "$(cat rc) $(grep -c "origin $D/raw5" out.txt)" "0 1"
chk "lacking: fetched the pin" "$(grep -c "head $COMMIT" out.txt)" 1
chk "lacking: the kept copy now has the commit" "$(git -C kept_old rev-parse HEAD)" "$COMMIT"
chk "lacking: and its submodules" "$(test -f kept_old/3rd_party/marian-dev/src/3rd_party/ruy/third_party/cpuinfo/f && echo yes)" yes
rm -rf raw6; JO_BERGAMOT_KEPT="$D/kept_old" JO_FETCH_TRIES=1 run clone git "$D/nonexistent.git" raw6
chk "updated copy is then used offline" "$(cat rc) $(grep -c "origin $D/kept_old" out.txt)" "0 1"
# 5. a kept copy with the commit but without its submodules is not used either
rm -rf raw7; JO_BERGAMOT_KEPT="$D/kept_nosub" JO_FETCH_TRIES=1 run clone git "$D/nonexistent.git" raw7
chk "no submodules: stops, offline" "$(cat rc)" 1
# 6. no kept copy named: the fetch works as before
rm -rf raw8; run clone git "file://$D/engine" raw8
chk "no kept copy: fetched" "$(cat rc) $(grep -c "head $COMMIT" out.txt)" "0 1"
[ -n "${KEEP:-}" ] && { trap - EXIT; echo "kept in $D"; }
echo "bergamot_fetch tests: $ok ok, $bad failed"
[ "$bad" -eq 0 ]
