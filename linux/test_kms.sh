#!/bin/bash
# On the console: as test_console.sh, but on the bare screen (no compositor), as the launcher will do; the menu comes back at the end.
cd /roms/ports/nfs5; mkdir -p save-teste/SaveData; n=$1; shift
G=/sys/devices/system/cpu/cpufreq/policy0/scaling_governor; old=$(cat $G); D=/sys/class/devfreq; og=$(cat $D/ff320000.gpu/governor); od=$(cat $D/dmc/governor)
back(){ echo $old > $G; echo $og > $D/ff320000.gpu/governor; echo $od > $D/dmc/governor; systemctl start essway.service; }
trap back EXIT
systemctl stop sway.service; sleep 1; echo performance > $G; echo performance > $D/ff320000.gpu/governor; echo performance > $D/dmc/governor
export SDL_GAMECONTROLLERCONFIG="1900a4dd726b333536322d6a6f797300,rk3562-joystick,a:b0,b:b1,x:b2,y:b3,back:b8,guide:b10,start:b9,leftstick:b11,rightstick:b12,leftshoulder:b4,rightshoulder:b5,dpup:b13,dpdown:b14,dpleft:b15,dpright:b16,leftx:a0,lefty:a1,rightx:a3,righty:a4,lefttrigger:a2,righttrigger:a5,platform:Linux,"
export SDL_VIDEODRIVER=kmsdrm SDL_AUDIODRIVER=alsa SDL_VIDEO_GL_DRIVER=libGLESv2.so SDL_VIDEO_EGL_DRIVER=libEGL.so
env NFS5_INPUTPIPE=/tmp/nfs5.in NFS5_SAVEDIR=$PWD/save-teste NFS5_ARGS=nointromovies=1 ALARM=${T:-60} PERFSTAT=1 "$@" ./nfs5.aarch64 PORSCHE.EXE gamedata/Porsche.exe > teste-$n.txt 2>&1
echo "exit $?"
