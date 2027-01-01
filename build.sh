#!/usr/bin/env bash
# Builds everything on Linux with zig's clang (needs bash and uv, https://docs.astral.sh/uv/).
#   ./build.sh [OUT_DIR]      default: dist
# APP_VERSION sets the version shown. OUT_DIR gets the app, its folder with the two DLLs, and two zips:
#   Download-DS2-Essentials-VERSION.zip   all of it, which is what people download
#   DS2-Essentials-VERSION.zip            only the app, for the Update button: every version since 1.0.1 looks for
#                                         this name with one file in it. The new app then gets the DLLs from the other.
# The DLLs are also in OUT_DIR/dll, for the tests.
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

# What Windows shows under Properties, Details. A test version has no number of its own there: 0.0.0.
number=0,0,0,0
if [[ "$version" =~ ^([0-9]+)\.([0-9]+)\.([0-9]+)$ ]]; then number="${BASH_REMATCH[1]},${BASH_REMATCH[2]},${BASH_REMATCH[3]},0"; fi
details() {  # FILE_NAME DESCRIPTION 1(program)|2(DLL)
    cat <<RC
1 VERSIONINFO
FILEVERSION $number
PRODUCTVERSION $number
FILEOS 0x40004
FILETYPE $3
BEGIN
  BLOCK "StringFileInfo"
  BEGIN
    BLOCK "040904b0"
    BEGIN
      VALUE "CompanyName", "JeanSansTerre"
      VALUE "FileDescription", "$2"
      VALUE "FileVersion", "$version"
      VALUE "InternalName", "$app"
      VALUE "LegalCopyright", "Apache License 2.0"
      VALUE "OriginalFilename", "$1"
      VALUE "ProductName", "$app"
      VALUE "ProductVersion", "$version"
      VALUE "Comments", "https://github.com/JeanSansTerre/DS2-Essentials"
    END
  END
  BLOCK "VarFileInfo"
  BEGIN
    VALUE "Translation", 0x409, 1200
  END
END
RC
}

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
    details xinput1_3.dll "$app, mods for Dark Souls II" 2 > "$o/details.rc"
    (cd "$o" && "${zig[@]}" rc -- details.rc details.res)
    "${zig[@]}" c++ -target "$target-windows-gnu" -shared -o "$o/out/xinput1_3.dll" "$o"/*.o "$o/details.res" "$here/src/xinput_$1.def" -luser32 -lshell32 -lole32 -luuid -lgdi32 -lkernel32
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

crc() { python3 -c 'import sys, zlib; print(hex(zlib.crc32(open(sys.argv[1], "rb").read())))' "$1"; }
cp "$here/app/app.ico" "$here/app/app.manifest" "$tmp/"
{ cat "$here/app/app.rc"; details "$app.exe" "$app" 1; } > "$tmp/app.rc"
(cd "$tmp" && "${zig[@]}" rc -- app.rc app.res)
"${zig[@]}" c++ -std=c++17 -target x86_64-windows-gnu -O2 -g0 -DNDEBUG -municode -Wl,--subsystem,windows \
    "-DAPP_VERSION=\"$version\"" "-DCRC_X64=$(crc "$out/dll/x64.dll")" "-DCRC_X86=$(crc "$out/dll/x86.dll")" ${RELEASES:+"-DRELEASES=L\"$RELEASES\""} "$here/app/app.cpp" "$tmp/app.res" -o "$tmp/$app.exe" \
    -lshell32 -luser32 -lgdi32 -ladvapi32 -lcomdlg32 -lwinhttp -lkernel32
python3 "$here/normalize_pe.py" "$tmp/$app.exe"
cp "$tmp/$app.exe" "$out/"
mkdir -p "$out/$app mods"
cp "$out/dll/x64.dll" "$out/$app mods/scholar.dll"
cp "$out/dll/x86.dll" "$out/$app mods/vanilla.dll"
# The app looks for both by these names in the release v$version. Not compressed, as it can't undo that (app/update.h).
(cd "$out" && python3 - "$version" "$app" <<'END'
import sys, zipfile
version, app = sys.argv[1:]
exe = app + ".exe"
for name, files in (("DS2-Essentials-", [exe]),
                    ("Download-DS2-Essentials-", [exe, app + " mods/scholar.dll", app + " mods/vanilla.dll"])):
    with zipfile.ZipFile(name + version + ".zip", "w") as z:
        for f in files:
            z.write(f)
END
)
echo "$out"
