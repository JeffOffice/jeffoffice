# Sourced by build-packages.sh (and by tools/test_ci_fetch.sh): run_linuxdeploy <linuxdeploy arguments>.
# Runs $ld. When it writes an AppImage (the arguments hold --output) and fails without leaving the AppImage file named by LDAI_OUTPUT, it is run again: its last step
# downloads the AppImage runtime, and that is what fails when the network does. At most APPIMAGE_TRIES runs (default 3; anything but a whole number of 1 or more
# counts as 1), with a pause that doubles from APPIMAGE_PAUSE seconds (default 10). Not repeated when a kept runtime file was given (LDAI_RUNTIME_FILE): nothing is downloaded.
run_linuxdeploy() {
  local n=1 tries=${APPIMAGE_TRIES:-3} pause=${APPIMAGE_PAUSE:-10} want=no a st
  case $tries in ''|*[!0-9]*) tries=1 ;; esac
  [ "$tries" -ge 1 ] 2>/dev/null || tries=1
  for a in "$@"; do [ "$a" = --output ] && want=yes; done
  while :; do
    [ "$want" = yes ] && rm -f "$LDAI_OUTPUT"
    st=0; "$ld" "$@" || st=$?
    [ "$st" -eq 0 ] && return 0
    if [ "$want" != yes ] || [ -e "$LDAI_OUTPUT" ] || [ -n "${LDAI_RUNTIME_FILE:-}" ] || [ "$n" -ge "$tries" ]; then return "$st"; fi
    echo "build-packages: linuxdeploy failed (exit $st) and wrote no AppImage, run $n of $tries; again in $pause seconds" >&2
    sleep "$pause"; pause=$((pause * 2)); n=$((n + 1))
  done
}
