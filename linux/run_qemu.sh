#!/bin/bash
# headless run under qemu: run_qemu.sh <seconds> <log> [VAR=value...]
cd "$(dirname "$0")/.."; S=$1; L=$2; shift 2
env NFS5_HEADLESS=1 NFS5_NOAUDIO=1 NFSU2_WATCHDOG=0 NFS5_SAVEDIR="$PWD/out/save" NFS5_ARGS="nointromovies=1" ALARM=$S "$@" \
 timeout $((S+15)) qemu-aarch64-static -L /usr/aarch64-linux-gnu out/arm64/nfs5.aarch64 out/PORSCHE.EXE "../Gama instalado/Porsche.exe" > "out/logs/$L" 2>&1; echo "exit $?"
