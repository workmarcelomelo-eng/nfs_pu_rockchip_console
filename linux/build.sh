#!/bin/bash
# nfs5.aarch64: runtime + lifted objects (linux/build_gen.sh first). Runs in WSL/Linux.
set -o pipefail; cd "$(dirname "$0")/.."
export CC="${CC:-aarch64-linux-gnu-gcc}" CXX="${CXX:-aarch64-linux-gnu-g++}" O="${O:-out/arm64/rt}"; mkdir -p "$O"
export F="-O2 -g1 -mcpu=cortex-a53 -fno-strict-aliasing -fwrapv -fno-pie -fno-delete-null-pointer-checks -DNFS5_LOWMEM -D_GNU_SOURCE -D__stdcall= -w -include linux/posix_linux.h -Ilinux/compat -Iruntime -Igen/abi"
SKIP="boot"; ls runtime/*.c linux/*.c runtime/ext/*.cpp runtime/web/input_web.c runtime/web/winsock_web.c runtime/web/r_web.c | xargs -P 10 -I{} sh -c 'f={}; o="$O/$(echo $f | tr / _).o"; [ "$o" -nt "$f" ] && [ "$o" -nt linux/posix_linux.h ] && [ "$o" -nt runtime/cpu.h ] && exit 0
case $f in runtime/web/*) $CC -include linux/web_native.h -Iruntime/web $F -c $f -o $o;; *.cpp) $CXX -std=c++17 -fno-exceptions -fno-rtti $F -c $f -o $o;; *) $CC $F -c $f -o $o;; esac 2>"$o.log" || { rm -f "$o"; echo "FAILED $f"; grep error "$o.log" | head -8; }'
$CXX -no-pie -Wl,-Ttext-segment=0xA4000000 -Wl,--defsym=g_guest=0 -static-libstdc++ -static-libgcc -o ${EXE:-out/arm64/nfs5.aarch64} ${GO:-out/arm64/gen}/*.o "$O"/*.o -lpthread -lm ${LIBS:--lSDL2 -lGLESv2} 2>&1 | grep -oE "undefined reference to .*|multiple definition of [^;]*|ld: .*cannot.*" | sort | uniq -c | sort -rn | head -${N:-60}
ls -la ${EXE:-out/arm64/nfs5.aarch64}
