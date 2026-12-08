#!/usr/bin/env bash
# Builds Familiar-<version>-x86_64.AppImage in build/.
#
#   packaging/linux/build-appimage.sh
#
# Steps: release build and tests, `cmake --install` into an AppDir, then
# linuxdeploy (with its Qt plugin) bundles Qt and the other libraries, and
# appimagetool packs the AppImage. These tools are downloaded once, at pinned
# versions, into build/appimage-tools/.
#
# Qt is taken from the release preset (~/.local/opt/Qt/<version>/gcc_64);
# set QMAKE to use another one.
set -euo pipefail

repo=$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)
build="$repo/build/release"
appdir="$repo/build/AppDir"
tools="$repo/build/appimage-tools"

linuxdeploy_release=1-alpha-20251107-1
qt_plugin_release=1-alpha-20250213-1
appimagetool_release=1.9.1

# --- tools --------------------------------------------------------------------
fetch() { # <url> <file>
    if [[ ! -x "$2" ]]; then
        echo "Downloading $(basename "$2")"
        curl -sSfL -o "$2.part" "$1"
        chmod +x "$2.part"
        mv "$2.part" "$2"
    fi
}
mkdir -p "$tools"
fetch "https://github.com/linuxdeploy/linuxdeploy/releases/download/$linuxdeploy_release/linuxdeploy-x86_64.AppImage" \
    "$tools/linuxdeploy-x86_64.AppImage"
fetch "https://github.com/linuxdeploy/linuxdeploy-plugin-qt/releases/download/$qt_plugin_release/linuxdeploy-plugin-qt-x86_64.AppImage" \
    "$tools/linuxdeploy-plugin-qt-x86_64.AppImage"
fetch "https://github.com/AppImage/appimagetool/releases/download/$appimagetool_release/appimagetool-x86_64.AppImage" \
    "$tools/appimagetool-x86_64.AppImage"

# --- build and test -------------------------------------------------------------
cd "$repo"
cmake --preset release
cmake --build --preset release
ctest --preset release

# --- AppDir --------------------------------------------------------------------
rm -rf "$appdir"
cmake --install "$build" --prefix "$appdir/usr"

version=$(sed -n 's/^CMAKE_PROJECT_VERSION:STATIC=//p' "$build/CMakeCache.txt")
qt_prefix=$(sed -n 's/^CMAKE_PREFIX_PATH:[A-Z]*=//p' "$build/CMakeCache.txt")
export QMAKE="${QMAKE:-$qt_prefix/bin/qmake}"
[[ -x "$QMAKE" ]] || { echo "qmake not found at $QMAKE (set QMAKE)" >&2; exit 1; }
# `cmake --install` drops the build's library path from the binary, so
# linuxdeploy must be told where this Qt is: otherwise it bundles the
# system's Qt (an older one) instead.
qt_libs=$("$QMAKE" -query QT_INSTALL_LIBS)
export LD_LIBRARY_PATH="$qt_libs${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

# --- bundle and pack --------------------------------------------------------------
# Qt plugins: linuxdeploy-plugin-qt adds what the Qt modules need (xcb,
# input contexts, image formats, the desktop portal for native file dialogs).
# Added here: offscreen (FAMILIAR_DEBUG_GRAB). Left out: the GTK theme, which
# would bundle all of GTK for little gain (Familiar has its own look), and
# Wayland: Familiar's hotkeys and overlay work on X11 only, so on Wayland it
# runs through XWayland.
export EXTRA_PLATFORM_PLUGINS="libqoffscreen.so"
export ARCH=x86_64
# The tools are AppImages: run them without mounting (no FUSE needed).
export APPIMAGE_EXTRACT_AND_RUN=1
export PATH="$tools:$PATH"

cd "$repo/build"
rm -f Familiar-*-x86_64.AppImage
linuxdeploy-x86_64.AppImage \
    --appdir "$appdir" \
    --desktop-file "$appdir/usr/share/applications/familiar.desktop" \
    --icon-file "$appdir/usr/share/icons/hicolor/256x256/apps/familiar.png" \
    --plugin qt

# The Qt plugin adds a start script that sets QT_QPA_PLATFORMTHEME on GNOME
# and XFCE, for the GTK theme, which isn't bundled; programs Familiar starts
# would inherit it. Start Familiar directly instead.
rm -rf "$appdir/apprun-hooks" "$appdir/AppRun"
mv "$appdir/AppRun.wrapped" "$appdir/AppRun"

# The AppImage's own icon (shown by file managers): linuxdeploy picks the
# 64x64 one.
ln -sf usr/share/icons/hicolor/256x256/apps/familiar.png "$appdir/familiar.png"

# License notices of the system libraries linuxdeploy bundled: each Debian or
# Ubuntu package's copyright file, and the shared license texts those refer
# to. Qt and its ICU come from the Qt folder: THIRD_PARTY_NOTICES.md and the
# license files installed next to it cover them.
notices="$appdir/usr/share/doc/familiar/third-party"
mkdir -p "$notices/common-licenses"
for lib in "$appdir"/usr/lib/*; do
    name=$(basename "$lib")
    [[ -e "$qt_libs/$name" ]] && continue
    package=$(dpkg -S "*/$name" 2>/dev/null | grep -v '^diversion' | head -1 | cut -d: -f1)
    copyright="/usr/share/doc/$package/copyright"
    if [[ -z "$package" || ! -f "$copyright" ]]; then
        echo "No license notice found for bundled $name: add it by hand." >&2
        exit 1
    fi
    cp "$copyright" "$notices/$package.txt"
done
grep -ohE 'common-licenses/[A-Za-z0-9.+-]*[A-Za-z0-9+]' "$notices"/*.txt | sort -u |
    while read -r ref; do
        if [[ -f "/usr/share/$ref" ]]; then
            cp "/usr/share/$ref" "$notices/$ref"
        fi
    done

VERSION="$version" appimagetool-x86_64.AppImage "$appdir" "Familiar-$version-x86_64.AppImage"

echo
echo "Built $repo/build/Familiar-$version-x86_64.AppImage"
