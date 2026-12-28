#!/usr/bin/env bash
# Runs the DLLs inside the stand-in games under wine. Needs: a build (../../build.sh), the folder made
# by hand with make.py, harness.dll and the fake xinput1_4.dll per kind of game, and a wine prefix.
#   run.sh WORK_DIR DLL_DIR        WORK_DIR/{x64,x86}/{plain,mod,unknown}/DarkSoulsII.exe
set -uo pipefail
work="$1" dlls="$2"
one() {  # arch kind: each in a prefix of its own, as they'd share the settings folder
    local d="$work/$1/$2" p="$work/prefix-$1-$2"
    [[ -d "$p" ]] || cp -r "$work/prefix" "$p"
    cp "$dlls/$1.dll" "$d/xinput1_3.dll"
    cp "$work/$1/harness.dll" "$d/"
    cp "$work/x64/xinput1_4.dll" "$p/drive_c/windows/system32/"
    cp "$work/x86/xinput1_4.dll" "$p/drive_c/windows/syswow64/"
    rm -f "$d/harness.txt"
    local env=(env -i HOME="$HOME" PATH="$PATH" WINEPREFIX="$p" WINEDEBUG=-all WINEDLLOVERRIDES="xinput1_3,xinput1_4=n;mscoree,mshtml=" STANDIN="$2")
    find "$p" -path '*ds2-essentials/*' -type f -delete
    (cd "$d" && timeout 50 "${env[@]}" wine DarkSoulsII.exe >"$d/wine.txt" 2>&1)
    echo "== $1 $2"
    cat "$d/harness.txt"
    find "$p" -name log.txt -path '*ds2-essentials*' -exec cat {} +
}
for a in x64 x86; do for k in plain mod unknown; do one $a $k >"$work/$a-$k.txt" 2>&1 & done; done
wait
cat "$work"/x??-*.txt
