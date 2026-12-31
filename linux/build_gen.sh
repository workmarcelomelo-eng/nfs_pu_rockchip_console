#!/bin/bash
# Lifted C (linux/gen.sh) -> ARM64 objects. Runs in WSL/Linux. J = parallel jobs.
cd "$(dirname "$0")/.."; export GEN="${GEN:-gen/abi}" CC="${CC:-aarch64-linux-gnu-gcc}" OUT="${OUT:-out/arm64/gen}"
export FL="${FL:--O2 -mcpu=cortex-a53 -fno-strict-aliasing -fwrapv -fno-pie -fno-delete-null-pointer-checks -DNFS5_LOWMEM -DNFSU2_GUEST_OBJ -w -Iruntime -I$GEN}"; mkdir -p "$OUT"
ls -S $GEN/*.c | xargs -P "${J:-10}" -I{} sh -c 'o="$OUT/$(basename {} .c).o"; [ "$o" -nt "{}" ] || $CC $FL -c "{}" -o "$o" || echo "FAILED {}"'
echo "$(ls "$OUT"/*.o | wc -l) objects, $(du -sh "$OUT" | cut -f1)"
