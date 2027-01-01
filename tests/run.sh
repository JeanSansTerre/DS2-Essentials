#!/usr/bin/env bash
# Builds and runs the native checks with zig's clang (the same one build.sh uses).
#   run.sh [DIR VERSION]      with the folder build.sh made, checks its zips too
set -euo pipefail
here="$(cd "$(dirname "$0")/.." && pwd)"
out="$(mktemp -d)"
trap 'rm -rf "${out:?}"' EXIT
pids=()
for t in deadzone fixes look update; do
    (uv tool run --from "ziglang==0.17.0" python -m ziglang c++ -std=c++17 -O2 -I"$here/src" \
        "$here/tests/${t}_test.cpp" -o "$out/${t}_test" && "$out/${t}_test" "$@") & pids+=($!)
done
for p in "${pids[@]}"; do wait "$p"; done
