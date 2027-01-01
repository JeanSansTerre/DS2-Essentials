#!/usr/bin/env bash
# Builds everything on Linux with zig's clang (needs bash and uv, https://docs.astral.sh/uv/).
#   ./build.sh [OUT_DIR]      default: dist
# APP_VERSION sets the version shown. OUT_DIR gets the app with both DLLs inside it, and
# DS2-Essentials-VERSION.zip of just that, which is what people download. The DLLs are left in OUT_DIR/dll for the tests.
set -euo pipefail
here="$(cd "$(dirname "$0")" && pwd)"
app="DS2 Essentials"
out="${1:-$here/dist}"
version="${APP_VERSION:-dev}"
tmp="$(mktemp -d)"
trap 'rm -rf "${tmp:?}"' EXIT
mkdir -p "$out/dll"
zig=(uv tool run --from "ziglang==0.17.0" python -m ziglang)
mh="$here/third_party/minhook"

dll() {  # x64|x86
    local target=x86_64 hde=hde64
    if [[ $1 == x86 ]]; then target=x86 hde=hde32; fi
    local flags=(-target "$target-windows-gnu" -O2 -g0 -DNDEBUG -DUNICODE -D_UNICODE "-DAPP_VERSION=\"$version\""
                 -I"$here/src" -I"$mh/include")
    local o="$tmp/$1" pids=() s
    mkdir -p "$o/out"
    for s in "$mh"/src/hook.c "$mh"/src/buffer.c "$mh"/src/trampoline.c "$mh"/src/hde/$hde.c; do
        "${zig[@]}" cc "${flags[@]}" -c "$s" -o "$o/mh_$(basename "$s").o" & pids+=($!)
    done
    for s in "$here"/src/*.cpp; do
        "${zig[@]}" c++ -std=c++17 "${flags[@]}" -c "$s" -o "$o/$(basename "$s").o" & pids+=($!)
    done
    for s in "${pids[@]}"; do wait "$s"; done
    "${zig[@]}" c++ -target "$target-windows-gnu" -shared -o "$o/out/xinput1_3.dll" "$o"/*.o "$here/src/xinput_$1.def" -luser32 -lshell32 -lole32 -luuid -lgdi32 -lkernel32
    python3 "$here/normalize_pe.py" "$o/out/xinput1_3.dll"
    cp "$o/out/xinput1_3.dll" "$out/dll/$1.dll"
}
dll x64 & a=$!
dll x86 & b=$!
wait $a
wait $b

{
    cat "$here/NOTICE.txt"
    for l in "Baby Jump mod for the original game:bbj_mod/LICENSE.txt" "Baby Jump mod for Scholar:bbj_mod_sotfs/LICENSE.txt" \
             "SilkySouls2:silkysouls2/LICENSE.txt" "MinHook:minhook/LICENSE.txt" "ProggyForever font:proggyforever-LICENSE.txt"; do
        printf '\n\n==== %s ====\n\n' "${l%%:*}"
        cat "$here/third_party/${l#*:}"
    done
    printf '\n\n==== %s, and DS2 Photo Mode which it is partly based on ====\n\n' "$app"
    cat "$here/LICENSE.txt"
} | sed 's/\r$//; s/$/\r/' > "$tmp/credits.txt"

cp "$here/app/app.rc" "$here/app/app.ico" "$out/dll/x64.dll" "$out/dll/x86.dll" "$tmp/"
(cd "$tmp" && "${zig[@]}" rc -- app.rc app.res)
"${zig[@]}" c++ -std=c++17 -target x86_64-windows-gnu -O2 -g0 -DNDEBUG -municode -Wl,--subsystem,windows \
    "-DAPP_VERSION=\"$version\"" ${RELEASES:+"-DRELEASES=L\"$RELEASES\""} "$here/app/app.cpp" "$tmp/app.res" -o "$tmp/$app.exe" \
    -lshell32 -luser32 -lgdi32 -ladvapi32 -lcomdlg32 -lwinhttp -lkernel32
python3 "$here/normalize_pe.py" "$tmp/$app.exe"
cp "$tmp/$app.exe" "$out/"
# Under this name in the release v$version, which is where the app looks for its update. Not compressed, as
# the app can't undo that (app/update.h).
(cd "$out" && python3 -c 'import sys, zipfile; zipfile.ZipFile(sys.argv[1], "w").write(sys.argv[2])' "DS2-Essentials-$version.zip" "$app.exe")
echo "$out"
