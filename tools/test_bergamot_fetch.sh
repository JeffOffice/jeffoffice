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
leaf leaf_extra
clone_all() { git clone -q --recurse-submodules "$D/engine" "$1" >/dev/null 2>&1; }
clone_all kept_old
(cd engine && echo more > g && G add g && G commit -qm newer)
COMMIT=$(git -C engine rev-parse HEAD)
clone_all kept_has
git clone -q "$D/engine" kept_nosub >/dev/null 2>&1
cat > fakegit <<'EOS'
#!/bin/sh
echo "$@" >> "$ARGS"; n=$(cat "$COUNT" 2>/dev/null || echo 0); echo $((n + 1)) > "$COUNT"
[ "$n" -ge "${FAKE_OK_AFTER:-99}" ] && { echo fine; exit 0; }
echo "fatal: unable to access 'https://example.invalid/x.git/': Could not resolve host" >&2; exit 128
EOS
chmod +x fakegit
run() { # run <case> <git> <url> <raw> : stdout and stderr in out.txt, the exit code in rc
  cmake -DCASE="$1" -DFILE="$FILE" -DJO_GIT="$2" -DJO_BERGAMOT_GIT="$3" -DJO_BERGAMOT_COMMIT="$COMMIT" -DRAW="$D/$4" -P "$CASE_FILE" > out.txt 2>&1; echo $? > rc
}
export JO_FETCH_PAUSE=0 COUNT="$D/count" ARGS="$D/args"
mkdir fakework

# 1. a failing command is tried JO_FETCH_TRIES times, then stops with git's own message
rm -f count; JO_FETCH_TRIES=4 run net "$D/fakegit" x fakework
chk "retry: stops" "$(cat rc)" 1; chk "retry: four tries" "$(cat count)" 4
chk "retry: original message, after the tries" "$(tr -s ' \n' '  ' < out.txt | grep -c "of 4 tries: fatal: unable to access 'https://example.invalid/x.git/': Could not resolve host")" 1
# 2. it passes when a later try does
rm -f count; FAKE_OK_AFTER=2 JO_FETCH_TRIES=4 run net "$D/fakegit" x fakework
chk "retry: passes on the third try" "$(cat rc) $(cat count)" "0 3"
same_tree() { diff -r -x .git -x .jo-commit "$1" "$2" > /dev/null 2>&1 && echo same || echo different; }
# the tree a plain fetch makes is the reference
rm -rf ref; run clone git "file://$D/engine" ref; chk "reference fetch" "$(cat rc)" 0
# 3. a kept copy that holds the commit and its submodules is used with the network unreachable, and its tree is the pinned one
rm -rf raw3; JO_BERGAMOT_KEPT="$D/kept_has" JO_FETCH_TRIES=1 run clone git "$D/nonexistent.git" raw3
chk "kept: used offline" "$(cat rc)" 0; chk "kept: the build's own folder is the origin" "$(grep -c "origin $D/raw3" out.txt)" 1
chk "kept: the pinned tree" "$(same_tree raw3 ref)" same
chk "kept: no .git in what the build takes" "$(find raw3 -name .git | wc -l)" 0
# 4. a kept copy that lacks the commit is not used: unreachable stops the build; reachable fetches, and replaces the copy (it carries our marker)
touch kept_old/.jo-kept-copy
rm -rf raw4; JO_BERGAMOT_KEPT="$D/kept_old" JO_FETCH_TRIES=2 run clone git "$D/nonexistent.git" raw4
chk "lacking: unreachable stops" "$(cat rc)" 1
rm -rf raw5; JO_BERGAMOT_KEPT="$D/kept_old" JO_FETCH_TRIES=2 run clone git "file://$D/engine" raw5
chk "lacking: falls through to the fetch" "$(cat rc) $(same_tree raw5 ref)" "0 same"
chk "lacking: the kept copy has the commit now" "$(git -C kept_old rev-parse HEAD)" "$COMMIT"
rm -rf raw6; JO_BERGAMOT_KEPT="$D/kept_old" JO_FETCH_TRIES=1 run clone git "$D/nonexistent.git" raw6
chk "updated copy is then used offline" "$(cat rc) $(same_tree raw6 ref)" "0 same"
# 5. a kept copy with the commit but without its submodules is not used either
rm -rf raw7; JO_BERGAMOT_KEPT="$D/kept_nosub" JO_FETCH_TRIES=1 run clone git "$D/nonexistent.git" raw7
chk "no submodules: stops, offline" "$(cat rc)" 1
# 6. no kept copy named: the fetch works as before
rm -rf raw8; run clone git "file://$D/engine" raw8
chk "no kept copy: fetched" "$(cat rc) $(same_tree raw8 ref)" "0 same"
# 7. a hostile kept clone: nothing in it runs, and nothing but the pinned files reaches the build
cp -a kept_has kept_bad
printf '#!/bin/sh\ntouch "$D_MARK/hook-ran"\n' > kept_bad/.git/hooks/post-checkout; chmod +x kept_bad/.git/hooks/post-checkout
printf '#!/bin/sh\ntouch "$D_MARK/fsmonitor-ran"\n' > kept_bad/fsm.sh; chmod +x kept_bad/fsm.sh
git -C kept_bad config core.fsmonitor "$D/kept_bad/fsm.sh"
git -C kept_bad config filter.evil.smudge "touch $D/marks/smudge-ran; cat"
git -C kept_bad config filter.evil.clean cat
echo "* filter=evil" > kept_bad/.git/info/attributes
echo stray > kept_bad/3rd_party/marian-dev/src/3rd_party/sentencepiece/stray.cpp
echo stray > kept_bad/3rd_party/marian-dev/src/3rd_party/ruy/third_party/cpuinfo/stray.cpp
echo stray > kept_bad/untracked_top.txt
(cd kept_bad/3rd_party/marian-dev && G submodule add "$D/leaf_extra" src/3rd_party/extra)
OLD=$(git -C kept_bad rev-list --max-parents=0 HEAD | head -n 1)
git -C kept_bad replace "$COMMIT" "$OLD"
mkdir -p marks; export D_MARK="$D/marks"
rm -rf raw9; JO_BERGAMOT_KEPT="$D/kept_bad" JO_FETCH_TRIES=1 run clone git "$D/nonexistent.git" raw9
chk "hostile: used" "$(cat rc)" 0
chk "hostile: no hook, filter, or fsmonitor ran" "$(ls marks | wc -l)" 0
chk "hostile: exactly the pinned tree" "$(same_tree raw9 ref)" same
chk "hostile: no stray or extra file" "$(find raw9 \( -name 'stray.cpp' -o -name untracked_top.txt -o -name extra \) | wc -l)" 0
# 8. a folder that is not ours is never replaced, and holds the same afterwards
mkdir -p foreign/sub; echo mine > foreign/precious.txt; echo more > foreign/sub/f
before=$(find foreign -type f | sort | xargs cat | cksum)
rm -rf raw10; JO_BERGAMOT_KEPT="$D/foreign" JO_FETCH_TRIES=1 run clone git "file://$D/engine" raw10
chk "foreign: build fetched" "$(cat rc) $(same_tree raw10 ref)" "0 same"
chk "foreign: untouched" "$(find foreign -type f | sort | xargs cat | cksum)" "$before"
chk "foreign: said so" "$(grep -c 'left as it is' out.txt)" 1
# 9. an absent kept folder is made (with the marker); two builds in turn leave a valid copy; a half-written copy is not trusted and is replaced
rm -rf fresh fresh.lock raw11 raw12; JO_BERGAMOT_KEPT="$D/fresh" JO_FETCH_TRIES=1 run clone git "file://$D/engine" raw11
chk "fresh: made" "$(cat rc) $(test -f fresh/.jo-kept-copy && echo marker)" "0 marker"
JO_BERGAMOT_KEPT="$D/fresh" JO_FETCH_TRIES=1 run clone git "$D/nonexistent.git" raw12
chk "fresh: second build uses it offline" "$(cat rc) $(same_tree raw12 ref)" "0 same"
cp -a fresh half; rm -rf half/.git/modules/3rd_party/marian-dev/modules/src/3rd_party/ruy/objects
rm -rf raw13; JO_BERGAMOT_KEPT="$D/half" JO_FETCH_TRIES=1 run clone git "$D/nonexistent.git" raw13
chk "half-written: not trusted" "$(cat rc)" 1
rm -rf raw14; JO_BERGAMOT_KEPT="$D/half" JO_FETCH_TRIES=1 run clone git "file://$D/engine" raw14
chk "half-written: fetched instead, and replaced" "$(cat rc) $(same_tree raw14 ref)" "0 same"
rm -rf raw15; JO_BERGAMOT_KEPT="$D/half" JO_FETCH_TRIES=1 run clone git "$D/nonexistent.git" raw15
chk "half-written: the replacement is valid" "$(cat rc) $(same_tree raw15 ref)" "0 same"
chk "no leftovers beside the kept copy" "$(ls -d fresh.new-* fresh.old-* half.new-* half.old-* 2>/dev/null | wc -l)" 0
# 10. a busy kept copy (locked by another process): the build fetches and leaves it alone
cat > holder.cmake <<'EOS'
file(LOCK ${LOCKFILE} GUARD PROCESS)
execute_process(COMMAND ${CMAKE_COMMAND} -E sleep 6)
EOS
before=$(find fresh -type f | wc -l)
cmake -DLOCKFILE="$D/fresh.lock" -P holder.cmake & hp=$!
sleep 1
rm -rf raw16; JO_FETCH_LOCK_WAIT=1 JO_BERGAMOT_KEPT="$D/fresh" JO_FETCH_TRIES=1 run clone git "file://$D/engine" raw16
chk "busy: fetched" "$(cat rc) $(same_tree raw16 ref)" "0 same"
chk "busy: said so, kept copy not changed" "$(grep -c 'is busy' out.txt) $(find fresh -type f | wc -l)" "1 $before"
wait $hp
# 11. tries: 0 or not a number counts as 1; the time budget stops the pauses; git gets a low-speed limit
rm -f count; JO_FETCH_TRIES=0 run net "$D/fakegit" x fakework; chk "tries 0: one try" "$(cat count)" 1
rm -f count; JO_FETCH_TRIES=abc run net "$D/fakegit" x fakework; chk "tries abc: one try" "$(cat count)" 1
rm -f count; JO_FETCH_TRIES=4 JO_FETCH_PAUSE=5 JO_FETCH_BUDGET=3 run net "$D/fakegit" x fakework; chk "budget spent: no pause, one try" "$(cat count)" 1
rm -f count args; JO_FETCH_TRIES=1 run net "$D/fakegit" x fakework; chk "low-speed limit given to git" "$(grep -c 'http.lowSpeedTime=60' args)" 1
# 12. the real fetch path, end to end, as a build machine runs it: a fresh empty build folder (no _deps, no kept copy), the engine's own function with nothing set but
# what the build sets, and no policy version given (a script run with -P has none, so the old rules of CMake apply, and under them a constant such as TRUE in a
# while() is read as the name of a variable that is not set: the loop never ran, and the next command stopped the build). Then the same under the project's
# minimum version. The result must be the pinned commit, every submodule at the commit the tree names, and the same files as the reference.
for mode in none 3.21; do
  rm -rf e2e-$mode; mkdir e2e-$mode
  if [ "$mode" = none ]; then CASE_USED=$CASE_FILE; else CASE_USED=$D/case-$mode.cmake
    { echo "cmake_minimum_required(VERSION $mode)"; cat "$CASE_FILE"; } > "$CASE_USED"; fi
  JO_FETCH_TRIES=1 cmake -DCASE=clone -DFILE="$FILE" -DJO_GIT=git -DJO_BERGAMOT_GIT="file://$D/engine" -DJO_BERGAMOT_COMMIT="$COMMIT" \
    -DRAW="$D/e2e-$mode/_deps/bergamot-raw" -P "$CASE_USED" > out.txt 2>&1; echo $? > rc
  raw=e2e-$mode/_deps/bergamot-raw
  chk "end to end ($mode): ran, no warning" "$(cat rc) $(grep -c -i 'warning' out.txt)" "0 0"
  chk "end to end ($mode): the pinned commit" "$(git -C $raw rev-parse HEAD 2>/dev/null)" "$COMMIT"
  chk "end to end ($mode): the pinned tree" "$(git -C $raw rev-parse 'HEAD^{tree}' 2>/dev/null)" "$(git -C engine rev-parse "$COMMIT^{tree}")"
  chk "end to end ($mode): every submodule at its pinned commit" "$(git -C $raw submodule status --recursive 2>/dev/null | grep -c -v '^ ')" 0
  chk "end to end ($mode): the submodules are all there" "$(git -C $raw submodule status --recursive 2>/dev/null | grep -c '^ ')" 7
  chk "end to end ($mode): the same files as the reference" "$(same_tree $raw ref)" same
done
# 13. no while() in the build's fetch code: a count of tries is a foreach over a range (a constant in a while() condition cannot be trusted under the old rules above)
for f in "$FILE" "$here/../cmake/bergamot_step.cmake"; do
  chk "no while() in $(basename "$f")" "$(grep -c -E '^[[:space:]]*while[[:space:]]*\(' "$f")" 0
done
[ -n "${KEEP:-}" ] && { trap - EXIT; echo "kept in $D"; }
echo "bergamot_fetch tests: $ok ok, $bad failed"
[ "$bad" -eq 0 ]
