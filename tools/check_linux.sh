#!/usr/bin/env bash
# Rewindz: the engine probe under AddressSanitizer and UndefinedBehaviorSanitizer (Linux or WSL), its parts side by side.
#
#   tools/check_linux.sh [part ...]     g++ needed; the SDK is two folders up or $MPC_SDK
set -euo pipefail
cd "$(dirname "$0")/.."
SDK="${MPC_SDK:-$(cd ../.. && pwd)}"
OUT="${TMPDIR:-/tmp}/rewindz-asan"; mkdir -p "$OUT"
g++ -std=c++17 -O1 -g -fsanitize=address,undefined -fno-sanitize-recover=undefined -fno-omit-frame-pointer \
    -I"$SDK/framework" -Isrc tests/probe.cpp -o "$OUT/probe"
parts=("$@"); [ ${#parts[@]} -gt 0 ] || parts=(exact moves noise space bent bank stress)
for p in "${parts[@]}"; do ( "$OUT/probe" "$p" > "$OUT/$p.log" 2>&1; echo $? > "$OUT/$p.code" ) & done; wait
bad=0
for p in "${parts[@]}"; do c=$(cat "$OUT/$p.code"); echo "$p: exit $c"; [ "$c" = 0 ] || { bad=1; tail -25 "$OUT/$p.log"; }; done
exit $bad
