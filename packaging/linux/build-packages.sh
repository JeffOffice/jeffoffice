#!/usr/bin/env bash
# Builds the Linux packages from a finished build: a .deb of the suite
# (JeffPub, JeffDeck, and the betas that ship) and an AppImage of each app. They carry their own
# copy of Qt, so they run on any recent Debian or Ubuntu whatever Qt version
# the system has.
#
#   packaging/linux/build-packages.sh <build dir> <output dir>
#
# Needs QMAKE pointing at Qt's qmake, and linuxdeploy plus
# linuxdeploy-plugin-qt on PATH (or LINUXDEPLOY set).
set -euo pipefail
here=$(cd "$(dirname "$0")" && pwd)
src=$(cd "$here/../.." && pwd)
build=$(cd "$1" && pwd)
out=$(mkdir -p "$2" && cd "$2" && pwd)
ver=$(sed -n 's/^project(JeffPub VERSION \([0-9.]*\).*/\1/p' "$src/CMakeLists.txt")
arch=amd64
work=$(mktemp -d)
trap 'rm -rf "$work"' EXIT
ld=${LINUXDEPLOY:-linuxdeploy}
# The AppImage tool downloads its runtime file at the end of each run. APPIMAGE_RUNTIME_FILE names a kept copy of it, used instead (no download) when its SHA-256 is
# the one in packaging/linux/appimage-runtime.sha256; a copy that is not that file, or no hash on record, stops here. Without one, a run that fails on that download
# is tried again (APPIMAGE_TRIES tries, default 4, with a pause that doubles from APPIMAGE_PAUSE seconds, default 20).
if [ -n "${APPIMAGE_RUNTIME_FILE:-}" ]; then
  want=$(sed -n 's/^\([0-9a-f]\{64\}\)[[:space:]].*/\1/p' "$here/appimage-runtime.sha256" | head -n 1)
  [ -n "$want" ] || { echo "build-packages: APPIMAGE_RUNTIME_FILE is set, but packaging/linux/appimage-runtime.sha256 holds no hash to check it against" >&2; exit 1; }
  got=$(sha256sum "$APPIMAGE_RUNTIME_FILE" | cut -d' ' -f1)
  [ "$got" = "$want" ] || { echo "build-packages: $APPIMAGE_RUNTIME_FILE has SHA-256 $got, expected $want" >&2; exit 1; }
  export LDAI_RUNTIME_FILE=$APPIMAGE_RUNTIME_FILE
fi
# Runs linuxdeploy with the given arguments; see above for the tries.
run_linuxdeploy() {
  local n=1 tries=${APPIMAGE_TRIES:-4} pause=${APPIMAGE_PAUSE:-20} log
  log=$(mktemp "$work/ld.XXXXXX")
  while :; do
    if "$ld" "$@" 2>&1 | tee "$log"; then rm -f "$log"; return 0; fi
    if ! grep -q "Failed to download runtime" "$log" || [ "$n" -ge "$tries" ]; then rm -f "$log"; return 1; fi
    echo "build-packages: the AppImage runtime could not be downloaded, try $n of $tries; again in $pause seconds" >&2
    sleep "$pause"; pause=$((pause * 2)); n=$((n + 1))
  done
}
export EXTRA_QT_MODULES="svg"
# Wayland desktops, and offscreen for command-line export without a display.
export EXTRA_PLATFORM_PLUGINS="libqoffscreen.so;libqwayland.so"

# The apps in the suite's package: JeffWrite too when SHIP_WRITE is "true", and JeffCrunch when SHIP_CRUNCH is (the owner decides when each ships).
suite=(JeffPub JeffDeck)
[ "${SHIP_WRITE:-}" = true ] && suite+=(JeffWrite)
[ "${SHIP_CRUNCH:-}" = true ] && suite+=(JeffCrunch)

# An AppDir with the given apps (JeffPub, JeffDeck, JeffWrite, JeffCrunch), the fonts and
# data they share (the dictionaries are in it), their desktop entries and icons, and the docs.
appdir() {
  local dir=$1; shift
  mkdir -p "$dir/usr/share/jeffoffice" "$dir/usr/share/doc/jeffoffice/pdfium"
  cp -r "$src/resources/fonts" "$dir/usr/share/jeffoffice/"
  # Help, the translations, the dictionaries and thesaurus (compressed: dict), and the stamp and manifest that mark them (the build's
  # data folder; its help is help.rcc, one file), which the apps read
  # from here (jp::dataFolder, ../share/jeffoffice).
  cp -rL "$build/data/." "$dir/usr/share/jeffoffice/"
  python3 "$src/tools/gen_deb_copyright.py" "$dir/usr/share/doc/jeffoffice/copyright"
  install -Dm644 "$src/README.md" "$dir/usr/share/doc/jeffoffice/README.md"
  # PDFium's license texts and those of the libraries built into it.
  cp "$src/third_party/pdfium/licenses/"* "$dir/usr/share/doc/jeffoffice/pdfium/"
  # qpdf (passwords in PDFs) and libjpeg-turbo, which it reads JPEG streams with.
  mkdir -p "$dir/usr/share/doc/jeffoffice/qpdf" "$dir/usr/share/doc/jeffoffice/libjpeg-turbo"
  cp "$src/third_party/qpdf/licenses/"* "$dir/usr/share/doc/jeffoffice/qpdf/"
  # the translation engine (Bergamot) and the parts that come with it
  mkdir -p "$dir/usr/share/doc/jeffoffice/bergamot"
  cp "$src/third_party/bergamot/licenses/"* "$dir/usr/share/doc/jeffoffice/bergamot/"
  cp "$src/third_party/libjpeg_turbo/licenses/"* "$dir/usr/share/doc/jeffoffice/libjpeg-turbo/"
  # Qt's LGPL and source offer, Lucide, and MPL texts (not the GCC runtime exception: no GCC runtime is bundled), the GPL, and the Additional Terms.
  install -Dm644 "$src/LICENSE" "$dir/usr/share/doc/jeffoffice/LICENSE"
  install -Dm644 "$src/ADDITIONAL-TERMS.md" "$dir/usr/share/doc/jeffoffice/ADDITIONAL-TERMS.md"
  mkdir -p "$dir/usr/share/doc/jeffoffice/licenses"
  for f in "$src/packaging/licenses/"*; do case $f in *GCC-RUNTIME*) ;; *) cp "$f" "$dir/usr/share/doc/jeffoffice/licenses/" ;; esac; done
  # FFmpeg's notice and license go with JeffDeck, the only app that carries FFmpeg.
  case " $* " in *" JeffDeck "*)
    mkdir -p "$dir/usr/share/doc/jeffoffice/ffmpeg"
    cp "$src/third_party/ffmpeg/licenses/"* "$dir/usr/share/doc/jeffoffice/ffmpeg/" ;;
  esac
  for name in "$@"; do
    local lower
    lower=$(echo "$name" | tr '[:upper:]' '[:lower:]')
    install -Dm755 "$build/$name" "$dir/usr/bin/$name"
    # The desktop entry runs the lower-case command: the launcher (packaging/launcher), which tests the processor and then starts the program beside it (a processor
    # without SSE4.2 gets a message instead of the toolkit's silent stop).
    [ -f "$build/launchers/$lower" ] && [ ! -L "$build/launchers/$lower" ] || { echo "build-packages: the launcher $build/launchers/$lower is missing (build the app's target; a build made with -DJO_BUILD_LAUNCHERS=OFF has none)" >&2; exit 1; }
    install -Dm755 "$build/launchers/$lower" "$dir/usr/bin/$lower"
    install -Dm644 "$here/$lower.desktop" "$dir/usr/share/applications/$lower.desktop"
    # AppStream data: software centers and the snap listing read it.
    "$here/gen-metainfo.sh" "$here/com.jeffoffice.$name.metainfo.xml" "$dir/usr/share/metainfo/com.jeffoffice.$name.metainfo.xml"
  done
  case " $* " in *" JeffPub "*)
    install -Dm644 "$src/resources/app.png" "$dir/usr/share/icons/hicolor/256x256/apps/jeffpub.png"
    install -Dm644 "$here/jeffpub-mime.xml" "$dir/usr/share/mime/packages/jeffpub.xml" ;;
  esac
  case " $* " in *" JeffDeck "*)
    install -Dm644 "$src/apps/deck/resources/app.png" "$dir/usr/share/icons/hicolor/256x256/apps/jeffdeck.png" ;;
  esac
  case " $* " in *" JeffWrite "*)
    install -Dm644 "$src/apps/write/resources/app.png" "$dir/usr/share/icons/hicolor/256x256/apps/jeffwrite.png" ;;
  esac
  case " $* " in *" JeffCrunch "*)
    install -Dm644 "$src/apps/crunch/resources/app.png" "$dir/usr/share/icons/hicolor/256x256/apps/jeffcrunch.png" ;;
  esac
}

# linuxdeploy copies Qt, its plugins and the other libraries the programs
# need (PDFium and jeffoffice-common, the code the apps share, among them) into an AppDir; with "appimage" it writes one too.
deploy() {
  local dir=$1 main=$2 output=$3; shift 3
  local exes=() modules="svg;texttospeech"
  for name in "$@"; do
    exes+=(--executable "$dir/usr/bin/$name")
    # JeffDeck plays movies and sounds through Qt Multimedia's FFmpeg
    # plugin: the plugin goes in before linuxdeploy runs, which then brings
    # the libraries it needs (FFmpeg's among them: ours, in Qt's folder). JeffPub alone gets none.
    if [ "$name" = JeffDeck ]; then
      modules="svg;multimedia;texttospeech"
      mkdir -p "$dir/usr/plugins"
      cp -r "$("$QMAKE" -query QT_INSTALL_PLUGINS)/multimedia" "$dir/usr/plugins/"
    fi
  done
  # Read Aloud speaks through Qt TextToSpeech: its plugins go in before linuxdeploy runs (it brings Qt's library). The plugin that talks to speech-dispatcher
  # opens libspeechd when it is there: that library is the system's (the .deb recommends it), never bundled, and without it the apps say "no voices".
  [ -d "$("$QMAKE" -query QT_INSTALL_PLUGINS)/texttospeech" ] || { echo "build-packages: this Qt has no texttospeech plugins (Qt TextToSpeech is not installed)" >&2; exit 1; }
  mkdir -p "$dir/usr/plugins"
  cp -r "$("$QMAKE" -query QT_INSTALL_PLUGINS)/texttospeech" "$dir/usr/plugins/"
  local lower
  lower=$(echo "$main" | tr '[:upper:]' '[:lower:]')
  ( cd "$out" && EXTRA_QT_MODULES="$modules" LDAI_OUTPUT="$main-$ver-x86_64.AppImage" run_linuxdeploy --appdir "$dir" "${exes[@]}" \
      --library "$build/_deps/pdfium/lib/libpdfium.so" --library "$build/libjeffoffice-common.so" \
      --desktop-file "$dir/usr/share/applications/$lower.desktop" \
      --icon-file "$dir/usr/share/icons/hicolor/256x256/apps/$lower.png" \
      --exclude-library "libspeechd*" --plugin qt ${output:+--output "$output"} )
  find "$dir" -name 'libspeechd*' -prune -exec rm -rf {} +   # (the library, and linuxdeploy's copy of its copyright folder)
  # JeffDeck's FFmpeg is the minimal build of tools/build_ffmpeg.sh (put in Qt's folder by tools/use_ffmpeg.sh before this runs), not
  # the full one Qt ships: a package with another one stops here.
  case " $* " in *" JeffDeck "*) sh "$src/tools/use_ffmpeg.sh" check "$dir" ;; esac
}

# 1. An AppImage of each app.
appdir "$work/JeffPub.AppDir" JeffPub
deploy "$work/JeffPub.AppDir" JeffPub appimage JeffPub
appdir "$work/JeffDeck.AppDir" JeffDeck
deploy "$work/JeffDeck.AppDir" JeffDeck appimage JeffDeck
if [ "${SHIP_WRITE:-}" = true ]; then
  appdir "$work/JeffWrite.AppDir" JeffWrite
  deploy "$work/JeffWrite.AppDir" JeffWrite appimage JeffWrite
fi
if [ "${SHIP_CRUNCH:-}" = true ]; then
  appdir "$work/JeffCrunch.AppDir" JeffCrunch
  deploy "$work/JeffCrunch.AppDir" JeffCrunch appimage JeffCrunch
fi

# 2. The .deb: both apps under /opt/jeffoffice, their commands in /usr/bin,
#    and the desktop entries, icons and file type where the desktop finds them.
appdir "$work/suite" "${suite[@]}"
deploy "$work/suite" JeffPub "" "${suite[@]}"
deb=$work/deb
mkdir -p "$deb/opt/jeffoffice" "$deb/usr/bin" "$deb/DEBIAN"
cp -a "$work/suite/usr/." "$deb/opt/jeffoffice/"
# (the lower-case launchers stay in bin: /usr/bin/jeffpub and its kin point at them, and each starts the program beside it)
mkdir -p "$deb/usr/share"
mv "$deb/opt/jeffoffice/share/applications" "$deb/opt/jeffoffice/share/icons" "$deb/opt/jeffoffice/share/mime" "$deb/opt/jeffoffice/share/metainfo" "$deb/usr/share/"
mkdir -p "$deb/usr/share/doc"
mv "$deb/opt/jeffoffice/share/doc/jeffoffice" "$deb/usr/share/doc/"
ln -s /opt/jeffoffice/bin/jeffpub "$deb/usr/bin/jeffpub"
ln -s /opt/jeffoffice/bin/jeffdeck "$deb/usr/bin/jeffdeck"
[ "${SHIP_WRITE:-}" = true ] && ln -s /opt/jeffoffice/bin/jeffwrite "$deb/usr/bin/jeffwrite"
[ "${SHIP_CRUNCH:-}" = true ] && ln -s /opt/jeffoffice/bin/jeffcrunch "$deb/usr/bin/jeffcrunch"
# The apt repository's public key, and the scripts that add the repository on install (as the install guide
# does, unless it's already there or refused in /etc/default/jeffoffice) and take it away on purge.
install -m 0644 "$here/jeffoffice-apt.gpg" "$deb/opt/jeffoffice/share/jeffoffice-apt.gpg"
install -m 0755 "$here/deb-postinst" "$deb/DEBIAN/postinst"
install -m 0755 "$here/deb-postrm" "$deb/DEBIAN/postrm"
size=$(du -sk "$deb" | cut -f1)
# The suite's package replaces JeffPub's own (jeffpub, through 0.6.11), and
# that one's before it (jeffpub79, through 0.5.0).
# JeffDeck's movies and sounds: Qt Multimedia needs PulseAudio's client library (libpulse0), and its FFmpeg plugin the X11 client
# libraries it links (libxext6, libxrandr2, libxrender1) and libdrm2, which linuxdeploy leaves to the system (as it does the other X11
# and graphics libraries above). FFmpeg's own libraries, Qt's Quick and Qml (the plugin links them), and the rest are bundled.
cat > "$deb/DEBIAN/control" <<CONTROL
Package: jeffoffice
Version: $ver
Section: editors
Priority: optional
Architecture: $arch
Installed-Size: $size
Depends: libc6 (>= 2.35), ca-certificates, libstdc++6, libgl1, libegl1, libfontconfig1, libfreetype6, libdbus-1-3, libxkbcommon0, libxkbcommon-x11-0, libx11-6, libx11-xcb1, libxcb1, libxcb-cursor0, libxcb-icccm4, libxcb-image0, libxcb-keysyms1, libxcb-randr0, libxcb-render-util0, libxcb-shape0, libxcb-xinerama0, libxcb-xkb1, libwayland-client0, libwayland-cursor0, libwayland-egl1, libglib2.0-0 | libglib2.0-0t64, libpulse0, libxext6, libxrandr2, libxrender1, libdrm2
Recommends: speech-dispatcher, libspeechd2
Conflicts: jeffpub, jeffpub79
Replaces: jeffpub, jeffpub79
Provides: jeffpub, jeffpub79
Maintainer: JeffOffice LLC <https://github.com/JeffOffice/jeffoffice>
Homepage: https://github.com/JeffOffice/jeffoffice
Description: Free, open-source office suite
 JeffOffice is a free, open-source office suite. JeffPub lays out flyers,
 newsletters, brochures and cards, with templates, mail merge and PDF
 export, and opens .pub files. JeffDeck makes and shows presentations, and
 opens .pptx, .ppt and .odp files. JeffWrite (a beta) writes documents,
 and opens .docx, .doc, .rtf, and .odt files. JeffCrunch (a beta) makes
 spreadsheets, and opens .xlsx, .xls, .ods, and .csv files.
CONTROL
dpkg-deb --build --root-owner-group "$deb" "$out/jeffoffice_${ver}_${arch}.deb"
ls -la "$out"
