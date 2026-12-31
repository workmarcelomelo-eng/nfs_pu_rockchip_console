#!/bin/bash
# Porsche.exe v3.5 -> gen/abi: the lift for ARM64 (registers in locals, flags only where read, small leaves inline).
# On an RK3562, 8 cars: 24.7 -> 32 fps against the plain ./gen.sh. PY = a python with requirements.txt.
cd "$(dirname "$0")/.."; set -e; EXE="${1:?usage: linux/gen.sh path/to/Porsche.exe}"; export PY="${PY:-python}"
mkdir -p out; "$PY" tools/exe.py prepare "$EXE" out/PORSCHE.EXE; "$PY" tools/relocs.py out/PORSCHE.EXE
eval "$(grep -E '^export (JTSWITCH|X87OPT|HOOKS|OVERRIDE)=' gen.sh | sed 's/#.*//')"
export OVERRIDE="$OVERRIDE,0x598940"     # linux/par_audio.c
"$PY" tools/flagabi.py out/PORSCHE.EXE
LREGS=1 INLINE=24 FLAGABI=out/flagabi.json GENOUT=gen/abi ./gen.sh "$EXE"
