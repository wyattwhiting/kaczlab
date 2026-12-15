#!/bin/sh
# Build kaczlab: one native binary that runs on x86-64 Linux with glibc 2.27 or newer.
#
# Needs: git, python3 (to fetch the zig compiler with pip, unless `zig` is on PATH) and the X11
# headers (Debian/Ubuntu: sudo apt install libx11-dev libxrandr-dev libxinerama-dev
# libxcursor-dev libxi-dev libgl-dev). zig targets an old glibc, so the result is portable.
#
#   ./build.sh            -> ./kaczlab
#   ./build.sh run        -> also ./kaczlab.run (self-extracting, with --install)
set -e
cd "$(dirname "$0")"

if command -v zig >/dev/null 2>&1; then
    ZIG="zig"
else
    [ -x .zig/bin/python ] || { python3 -m venv .zig && .zig/bin/pip install -q ziglang; }
    ZIG=".zig/bin/python -m ziglang"
fi
CC="$ZIG cc -target x86_64-linux-gnu.2.27"

# raylib 5.5 (zlib licence), built once; patched so a failed window opening is reported, not a crash
if [ ! -f obj/libraylib.a ]; then
    [ -d third_party/raylib ] || git clone -q --depth 1 --branch 5.5 https://github.com/raysan5/raylib.git third_party/raylib
    python3 - <<'EOF'
p = "third_party/raylib/src/rcore.c"
s = open(p).read()
old = "    InitPlatform();\n"
new = "    if (InitPlatform() != 0) { TRACELOG(LOG_WARNING, \"SYSTEM: Failed to initialize Platform\"); return; }\n"
if old in s:
    open(p, "w").write(s.replace(old, new, 1))
EOF
    mkdir -p obj/raylib
    for f in rcore rshapes rtextures rtext rmodels utils rglfw; do
        $CC -c -O2 -w -DPLATFORM_DESKTOP -DGRAPHICS_API_OPENGL_33 -D_GLFW_X11 \
            -Ithird_party/raylib/src/external/glfw/include -idirafter /usr/include third_party/raylib/src/$f.c -o obj/raylib/$f.o &
    done
    wait
    $ZIG ar rcs obj/libraylib.a obj/raylib/*.o
fi

# src/core (no raylib), src/render, src/view, src/app; objects are named obj/<dir>_<file>.o
CFLAGS="-O2 -std=gnu11 -Wall -Wno-missing-braces -Wno-unused-function -Isrc -Ithird_party/raylib/src -DFONT_DIR=\"$(pwd)/assets/fonts\""
objs=""
for src in src/*/*.c; do
    d=$(basename "$(dirname "$src")"); o="obj/${d}_$(basename "$src" .c).o"
    $CC $CFLAGS -c "$src" -o "$o" &
    objs="$objs $o"
done
wait
$CC -O2 $objs obj/libraylib.a -lm -ldl -lpthread -s -o kaczlab
echo "built ./kaczlab ($(du -h kaczlab | cut -f1))"

if [ "$1" = "run" ]; then
    tmp=$(mktemp -d)
    mkdir "$tmp/kaczlab"
    cp kaczlab packaging/icon.svg "$tmp/kaczlab/"
    (cd "$tmp" && tar --owner=0 --group=0 --sort=name -cf - kaczlab | xz -9e > payload.tar.xz)
    v=$(sha256sum "$tmp/payload.tar.xz" | cut -c1-12)
    sed "s/@VERSION@/$v/" packaging/header.sh > kaczlab.run
    cat "$tmp/payload.tar.xz" >> kaczlab.run
    rm -rf "$tmp"
    echo "built ./kaczlab.run ($(du -h kaczlab.run | cut -f1))"
fi
