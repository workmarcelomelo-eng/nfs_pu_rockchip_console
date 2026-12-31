#!/bin/bash
# Need for Speed: Porsche Unleashed - RG52 Mini, one launcher for ROCKNIX and dArkOS. The game's own files go in nfs5/gamedata/ (nfs5/LEIA-ME.txt).
#   ROCKNIX  root; the menu runs under sway: it is stopped while the game has the screen, and started again
#   dArkOS   user ark with sudo; EmulationStation lets go of the screen by itself and waits
SELF="$(readlink -f "$0")"; GAMEDIR="$(dirname "$SELF")/nfs5"; LOG="$GAMEDIR/nfs5.log"
if grep -q '^OS_NAME="ROCKNIX"' /etc/os-release 2>/dev/null; then OS=ROCKNIX; else OS=dArkOS; fi
[ "$(id -u)" = 0 ] && SU="" || SU="sudo -n"

# what is missing is said on the screen
say() {
  echo "$1" > "$LOG" 2>/dev/null; echo "$1" >&2
  if [ $OS = ROCKNIX ]; then text_viewer -w -e -t "NFS PU" -m "$1"
  else $SU chmod 666 /dev/tty1 2>/dev/null; { printf '\033c\n\n'; echo "$1" | fold -s -w 40; } 2>/dev/null > /dev/tty1; sleep 10; printf "\033c" 2>/dev/null > /dev/tty1; fi
  exit 1
}
if [ -z "$NFS5_DETACHED" ]; then
  [ -d "$GAMEDIR" ] || say "Falta a pasta nfs5 ao lado do NFS PU.sh. Copie o pacote inteiro para a pasta ports."
  for f in nfs5.aarch64 PORSCHE.EXE; do [ -s "$GAMEDIR/$f" ] || say "Falta o arquivo nfs5/$f. Copie o pacote inteiro de novo."; done
  for f in Porsche.exe FEData GameData; do
    [ -e "$GAMEDIR/gamedata/$f" ] || say "Faltam os arquivos do jogo: nfs5/gamedata/$f nao existe. Copie para nfs5/gamedata o conteudo da pasta onde o jogo esta instalado no PC (versao 3.5 em ingles)."
  done
fi
# ROCKNIX: the menu (essway) stops together with sway, and what it opened with it: a service of our own
if [ $OS = ROCKNIX ] && [ -z "$NFS5_DETACHED" ] && grep -q essway.service /proc/self/cgroup 2>/dev/null; then
  systemctl reset-failed nfs5-game.service >/dev/null 2>&1
  systemd-run --quiet --collect --unit=nfs5-game -E NFS5_DETACHED=1 -E HOME="$HOME" -E PATH="$PATH" -E XDG_RUNTIME_DIR="$XDG_RUNTIME_DIR" /bin/bash "$SELF" && exit 0
fi

cd "$GAMEDIR" || exit 1
mkdir -p save/SaveData
export NFS5_SAVEDIR="$GAMEDIR/save" SDL_VIDEODRIVER=kmsdrm SDL_AUDIODRIVER=alsa SDL_VIDEO_GL_DRIVER=libGLESv2.so SDL_VIDEO_EGL_DRIVER=libEGL.so
export SDL_GAMECONTROLLERCONFIG="1900a4dd726b333536322d6a6f797300,rk3562-joystick,a:b0,b:b1,x:b2,y:b3,back:b8,guide:b10,start:b9,leftstick:b11,rightstick:b12,leftshoulder:b4,rightshoulder:b5,dpup:b13,dpdown:b14,dpleft:b15,dpright:b16,leftx:a0,lefty:a1,rightx:a3,righty:a4,lefttrigger:a2,righttrigger:a5,platform:Linux,"
[ -f nfs5.cfg ] || cp nfs5.cfg.exemplo nfs5.cfg 2>/dev/null      # the first start; an update never touches nfs5.cfg
[ -f nfs5.cfg ] && { set -a; . ./nfs5.cfg; set +a; }

# the system's own script that started this one puts its settings (the clocks, too) back now: let it end, the menu's stop would kill it
[ -n "$NFS5_DETACHED" ] && for i in $(seq 40); do pgrep -f /usr/bin/runemu.sh >/dev/null || break; sleep 0.2; done
CLOCKS=""; MENU=""; SWAY=""
put() { if [ -w "$2" ]; then echo "$1" > "$2"; else echo "$1" | $SU tee "$2" >/dev/null; fi 2>/dev/null; }
for g in /sys/devices/system/cpu/cpufreq/policy*/scaling_governor /sys/class/devfreq/*/governor; do
  [ -f "$g" ] || continue; old=$(cat "$g"); put performance "$g" && CLOCKS="$CLOCKS $g=$old"
done
consoles() { for v in /sys/class/vtconsole/vtcon*/bind; do put "$1" "$v"; done; }
# ROCKNIX: the menu starts anew after the game, at the system it saved last (any other one): let it be Ports, where the game is
menu_at_ports() {
  local f="$HOME/.config/emulationstation/es_settings.cfg"; [ -s "$f" ] || f=/storage/.config/emulationstation/es_settings.cfg
  [ -s "$f" ] && ! grep -q '"StartupSystem"' "$f" || return 0
  cp -p "$f" "$f.nfs5" || return 0
  if grep -q '"LastSystem"' "$f"; then sed -i 's|\(name="LastSystem" value="\)[^"]*|\1ports|' "$f.nfs5"
  else sed -i 's|^</config>|\t<string name="LastSystem" value="ports" />\n</config>|' "$f.nfs5"; fi
  if grep -q '</config>' "$f.nfs5"; then mv -f "$f.nfs5" "$f"; else rm -f "$f.nfs5"; fi
}
# ROCKNIX: a script killed while it writes the settings leaves this lock, and the volume buttons then wait for it for ever
free_settings() { local l=/tmp/.system.cfg.lock p; [ -f "$l" ] || return 0; p=$(cat "$l" 2>/dev/null); [ -n "$p" ] && kill -0 "$p" 2>/dev/null || rm -f "$l"; }
restore() {
  for e in $CLOCKS; do put "${e#*=}" "${e%%=*}"; done; consoles 1
  [ $OS = ROCKNIX ] && free_settings
  if [ -n "$MENU" ]; then menu_at_ports; systemctl start essway.service; elif [ -n "$SWAY" ]; then systemctl start sway.service; fi; sync
}
trap restore EXIT
if [ $OS = ROCKNIX ]; then
  systemctl is-active --quiet essway.service && MENU=1
  systemctl is-active --quiet sway.service && { SWAY=1; systemctl stop sway.service; }
  free_settings
fi
consoles 0
chmod 755 nfs5.aarch64 2>/dev/null
./nfs5.aarch64 PORSCHE.EXE gamedata/Porsche.exe > "$LOG" 2>&1
echo "exit $? $OS $(date)" >> "$LOG"
