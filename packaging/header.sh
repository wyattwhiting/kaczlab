#!/bin/sh
# KaczLab: a self-contained Linux program (x86-64; glibc 2.27 or newer, i.e. Ubuntu 18.04+,
# Debian 10+, Fedora 28+, RHEL/Rocky 8+). Nothing to install: it is one native program.
#
#   sh kaczlab.run               start it (first start unpacks to ~/.local/share, ~5 s)
#   sh kaczlab.run --install     also add "KaczLab" to the applications menu
#   sh kaczlab.run --uninstall   remove the menu entry and the unpacked files
#   sh kaczlab.run --help        program options (problem size, noise, movie export, ...)
set -e
APP=kaczlab
VERSION=@VERSION@
BASE="${XDG_DATA_HOME:-$HOME/.local/share}/$APP"
DIR="$BASE/$VERSION"
SELF=$(readlink -f "$0")
BIN_DIR="$HOME/.local/bin"
APPS="${XDG_DATA_HOME:-$HOME/.local/share}/applications"
ICONS="${XDG_DATA_HOME:-$HOME/.local/share}/icons/hicolor/scalable/apps"

if [ "$1" = "--uninstall" ]; then
    rm -rf "$BASE" "$APPS/$APP.desktop" "$ICONS/$APP.svg" "$BIN_DIR/$APP.run"
    echo "Removed KaczLab from this account."
    exit 0
fi

if [ "$(uname -m)" != "x86_64" ]; then
    echo "This build is for 64-bit Intel/AMD Linux (x86_64); this machine is $(uname -m)." >&2
    exit 1
fi

if [ ! -x "$DIR/$APP/$APP" ]; then
    echo "Unpacking KaczLab (first start only) ..." >&2
    mkdir -p "$BASE"
    rm -rf "$DIR.tmp"
    mkdir -p "$DIR.tmp"
    line=$(awk '/^__ARCHIVE_BELOW__$/ { print NR + 1; exit 0 }' "$SELF")
    tail -n +"$line" "$SELF" | tar -xJf - -C "$DIR.tmp"
    rm -rf "$DIR"
    mv "$DIR.tmp" "$DIR"
    for d in "$BASE"/*; do                     # drop older unpacked versions
        [ "$d" = "$DIR" ] || rm -rf "$d"
    done
fi

if [ "$1" = "--install" ]; then
    mkdir -p "$BIN_DIR" "$APPS" "$ICONS"
    [ "$SELF" = "$BIN_DIR/$APP.run" ] || cp "$SELF" "$BIN_DIR/$APP.run"
    chmod +x "$BIN_DIR/$APP.run"
    cp "$DIR/$APP/icon.svg" "$ICONS/$APP.svg"
    cat > "$APPS/$APP.desktop" <<EOF
[Desktop Entry]
Type=Application
Name=KaczLab
Comment=Bound-Optimized Randomized Kaczmarz, animated in the domain and codomain
Exec="$BIN_DIR/$APP.run"
Icon=$APP
Terminal=false
Categories=Education;Science;Math;
EOF
    chmod +x "$APPS/$APP.desktop"
    command -v update-desktop-database >/dev/null 2>&1 && update-desktop-database "$APPS" >/dev/null 2>&1 || true
    echo "Installed: look for \"KaczLab\" in your applications menu."
    echo "(The program itself is at $BIN_DIR/$APP.run; remove with --uninstall.)"
    exit 0
fi

exec "$DIR/$APP/$APP" "$@"
exit 0
__ARCHIVE_BELOW__
