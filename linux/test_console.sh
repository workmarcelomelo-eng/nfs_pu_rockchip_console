#!/bin/bash
# On the console: runs the game as a window of the menu's compositor (sway), for tests. test_console.sh <name> VAR=value...   T=seconds
cd /roms/ports/nfs5; mkdir -p save-teste/SaveData; n=$1; shift
export XDG_RUNTIME_DIR=${XDG_RUNTIME_DIR:-/run/0-runtime-dir}; export WAYLAND_DISPLAY=$(basename "$(ls $XDG_RUNTIME_DIR/wayland-* | grep -v lock | head -1)")
G=/sys/devices/system/cpu/cpufreq/policy0/scaling_governor; old=$(cat $G); echo performance > $G; trap "echo $old > $G" EXIT
export SDL_GAMECONTROLLERCONFIG="1900a4dd726b333536322d6a6f797300,rk3562-joystick,a:b0,b:b1,x:b2,y:b3,back:b8,guide:b10,start:b9,leftstick:b11,rightstick:b12,leftshoulder:b4,rightshoulder:b5,dpup:b13,dpdown:b14,dpleft:b15,dpright:b16,leftx:a0,lefty:a1,rightx:a3,righty:a4,lefttrigger:a2,righttrigger:a5,platform:Linux,"
env SDL_VIDEODRIVER=wayland NFS5_INPUTPIPE=/tmp/nfs5.in NFS5_SAVEDIR=$PWD/save-teste NFS5_ARGS=nointromovies=1 ALARM=${T:-60} NFS5_VIDEOLOG=1 PERFSTAT=1 "$@" ./nfs5.aarch64 PORSCHE.EXE gamedata/Porsche.exe > teste-$n.txt 2>&1
echo "exit $?"
