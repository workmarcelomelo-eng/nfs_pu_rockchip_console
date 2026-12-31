#!/bin/bash
cd "$(dirname "$0")/.."; mkdir -p out/arm64/probe
one(){ f=$1; aarch64-linux-gnu-gcc -O1 -fno-strict-aliasing -D_GNU_SOURCE -w -Iruntime -Igen/all -c "$f" -o out/arm64/probe/$(basename "$f").o >out/arm64/probe/$(basename "$f").log 2>&1 && echo "ok   $f" || { echo "FAIL $f"; grep -E "error" out/arm64/probe/$(basename "$f").log | head -5; }; }
export -f one; ls runtime/*.c | xargs -P 6 -I{} bash -c 'one {}'
