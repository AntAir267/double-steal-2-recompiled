#!/bin/bash
# tools/release/build.sh TARGET STAGE: Double-S.T.E.A.L 2's hook for the AntTools packager (release/README.md).
# Translates default.xbe with the very tools the download carries (tools/translate.py on the kit's Python and
# Capstone), builds the runtime in the SteamOS build's container (container/Containerfile, Ubuntu 24.04), and
# writes STAGE/bundle and STAGE/launcher. The packager adds Python, Capstone, Zig and the licences, and checks
# it all. The players' translation must come to the same thing (tools/GEN_SHA256): the runtime's hooks are
# compiled against the declarations the translator writes.
set -euo pipefail
export LC_ALL=C
[ "$1" = linux ] || { echo "build.sh: only linux so far"; exit 2; }
STAGE=$2
K=$ANT_RELKIT
Z=$ANT_REL_ZIG
SDL3=$K/sdl3-rel
PREFIX=$ANT_REL_PREFIX_MAP
XR=third_party/antbox
IMAGE=localhost/ds2-build:24.04
SDL2=third_party/sdl2-rel/lib/libSDL2-2.0.so.0
[ -f "$ANT_REL_GAME_FILES/default.xbe" ] || { echo "no default.xbe in $ANT_REL_GAME_FILES"; exit 1; }
[ -f "$SDL2" ] || { echo "no $SDL2"; exit 1; }
podman image exists "$IMAGE" || { echo "no $IMAGE here: podman build -t $IMAGE -f container/Containerfile container"; exit 1; }

B=$STAGE/bundle
L=$B/licenses
mkdir -p "$B/lib/game" "$B/lib/stubs" "$B/include" "$B/tools/config" "$B/tools/toolkit" "$L"

echo "== the translator, as the download carries it"
# (the parts translate.py runs. The translation below uses this very copy, so one that is missing stops the build, and what
#  it doesn't open is taken out after it)
mkdir -p "$B/tools/toolkit/tools"
cp "$XR/tools/__init__.py" "$B/tools/toolkit/tools/"
for m in xbe_parser disasm func_id abi_analysis recomp ghidra_naming symbols rw xdk; do cp -r "$XR/tools/$m" "$B/tools/toolkit/tools/"; done
find "$B/tools/toolkit" \( -name 'test_*' -o -name 'tests' -o -name '*.sh' \) -prune -exec rm -r {} +
cp -r "$XR/templates" "$B/tools/toolkit/"
cp tools/install.py tools/translate.py tools/disc.manifest "$B/tools/"
[ ! -f config/ds2.nvrptr ] || cp config/ds2.nvrptr "$B/tools/"       # (the native renderer's shader list)
cp config/seed_functions.json config/seeds_upstream_starts.json config/manual_functions.json config/spin_waits.json \
   config/enhance.toml src/game/recomp/recomp_hooks.c "$B/tools/config/"

echo "== the translation (the runtime is compiled against its declarations)"
GEN=src/game/recomp/gen-tkd
mkdir -p build
rm -f build/opened.txt
ANT_REL_OPENED=$PWD/build/opened.txt PYTHONPATH=$ANT_REL_HOOKS/opened:$K/capstone-whl "$K/python/bin/python3.14" -s -B - "$B/tools" "$ANT_REL_GAME_FILES/default.xbe" "$PWD/build/xlate" <<'PY'
# translate.py starts its steps with -E (no Python settings of the player's): the kit's Capstone sits in a folder
# of its own here, so it is put on the path by a site folder instead of PYTHONPATH
import os, runpy, subprocess, sys
tools, xbe, out = sys.argv[1:]
real = subprocess.call
subprocess.call = lambda a, **k: real([x for x in a if x != '-E'], **k)
sys.path.insert(0, tools)
sys.argv = ['translate.py', xbe, out]
runpy.run_path(os.path.join(tools, 'translate.py'), run_name='__main__')
PY
# (of the toolkit's tools the download carries only the files a step opened)
"$K/python/bin/python3.14" -I "$ANT_REL_HOOKS/keep_used.py" build/opened.txt "$B/tools/toolkit" "$B/tools/toolkit"
mkdir -p "$GEN"
cp build/xlate/gen/* "$GEN/"
"$K/python/bin/python3.14" -E -s -B tools/translate.py --hash "$GEN" > "$B/tools/GEN_SHA256"

echo "== the runtime, in the container, at folder names that say nothing about this computer"
podman run --rm --network=none -v "$PWD:/build/ds2" -w /build/ds2 -e XBOXRECOMP_DIR=/build/ds2/$XR \
    -e DS2_BUILD_DIR=/build/ds2/build/rel "$IMAGE" bash /build/ds2/container/build.sh
# (a problem report names AntBox's commit: AntBox's build asks git for it, in the packager's copy of the pinned commit)
grep -aqF "${ANT_REL_TOOLKIT:0:10}" build/rel/xboxrecomp/src/kernel/libxbox_kernel.a \
    || { echo "the runtime does not name AntBox's commit ${ANT_REL_TOOLKIT:0:10}"; exit 1; }
D=build/rel/src/game/CMakeFiles/doublesteal2.dir
# (our own sources, all of them; the translated ones are a folder further down, recomp/gen-tkd, and never go in)
for o in "$D"/*.c.o "$D"/recomp/*.c.o; do cp "$o" "$B/lib/game/$(basename "$o" .c.o).o"; done
mapfile -t LIBS < <(find build/rel/xboxrecomp -name '*.a' | sort)      # (all the toolkit's: musl's maths for the translated code too)
for a in "${LIBS[@]}"; do cp "$a" "$B/lib/"; done
cp "$XR/src/platform/xr_log.h" "$B/include/"

echo "== the settings the launcher compiles the translated C with are the tested build's"
[ -f "$ANT_REL_HOOKS/same_flags.py" ] || { echo "the packager has no hooks/same_flags.py: a newer AntTools"; exit 1; }
FLAGS=$(sed -n '/^static const char \*const gen_flags\[\] = {$/,/^};$/p' launcher/launcher.c | grep -o '"[^"]*"' | tr -d '"' | tr '\n' ' ')
[ -n "$FLAGS" ] || { echo "no gen_flags in launcher/launcher.c"; exit 1; }
python3 -I "$ANT_REL_HOOKS/same_flags.py" ninja build/rel/build.ninja "$GEN" "=$FLAGS -include xr_log.h" "$XR/src/platform/xr_log.h"

echo "== the static libraries, and the licences that go with them, from the same image"
podman run --rm --network=none -v "$B/lib:/o" -v "$L:/l" "$IMAGE" sh -ec '
    cd /usr/lib/x86_64-linux-gnu
    cp libcrypto.a libglslang.a libglslang-default-resource-limits.a libSPIRV-Tools-opt.a libSPIRV-Tools.a /o/
    cp -L libepoxy.so.0 /o/
    cp /usr/lib/gcc/x86_64-linux-gnu/13/libstdc++.a /usr/lib/gcc/x86_64-linux-gnu/13/libgcc_eh.a /o/
    for x in openssl:libssl-dev glslang:glslang-dev spirv-tools:spirv-tools libepoxy:libepoxy-dev libstdc++:libstdc++-13-dev; do
        cp "/usr/share/doc/${x#*:}/copyright" "/l/${x%%:*}-copyright.txt"
    done'
cp -L "$SDL2" "$B/lib/"
nm -D --defined-only "$SDL2" | awk '$2 ~ /^[TWi]$/ {print $3}' | sed 's/@.*//' | sort -u | sed 's/.*/void &(void) {}/' > build/stub_SDL2.c
"$Z" cc -target "x86_64-linux-gnu.$ANT_REL_GLIBC" $PREFIX -shared -fPIC -s -o "$B/lib/stubs/libSDL2.so" -Wl,-soname,libSDL2-2.0.so.0 build/stub_SDL2.c
ln -s ../libepoxy.so.0 "$B/lib/stubs/libepoxy.so"
{
    for o in "$B"/lib/game/*.o; do echo "\$LIB/game/$(basename "$o")"; done
    echo "-Wl,--start-group"
    for a in "${LIBS[@]}"; do echo "\$LIB/$(basename "$a")"; done
    echo "-Wl,--end-group"
    for a in libcrypto libglslang libglslang-default-resource-limits libSPIRV-Tools-opt libSPIRV-Tools libstdc++ libgcc_eh; do
        echo "\$LIB/$a.a"
    done
    echo "-L"
    echo "\$LIB/stubs"
    printf '%s\n' -lSDL2 -lepoxy -ldl -lpthread -lm "-Wl,--allow-shlib-undefined" '-Wl,-rpath,$ORIGIN/lib'
} > "$B/lib/LINK"

echo "== the launcher"
"$Z" cc -target x86_64-linux-gnu.2.31 -O2 $PREFIX -fPIE -pie -I"$SDL3/include" -idirafter /usr/include \
    -idirafter /usr/include/x86_64-linux-gnu -o "$STAGE/launcher" launcher/launcher.c "$SDL3/lib/libSDL3.a" -lm -ldl -pthread
