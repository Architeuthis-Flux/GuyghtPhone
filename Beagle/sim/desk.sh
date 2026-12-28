#!/bin/sh
# desk.sh: on the device, a second desktop that nobody sees, for record.py to film. It is the device's own desktop
# (desk/session) on a hidden X screen with folders of its own: its own run folder (so nothing it says reaches Hubba
# or the panel), its own settings file, its own home (so no app lists or draws on the owner's files), and no sleep,
# dream or power-off timers.
#   sh desk.sh start [NAME=VALUE ...]   (settings lines for it, after the ones below)
#   sh desk.sh stop
#   sh desk.sh away                     status 0 if nobody is at the real panel: its dream shows, or it sleeps
R=${SIM:-/tmp/sim}
here=$(cd "$(dirname "$0")" && pwd)
case "$1" in
away)
  # ...by the real desktop's own word, since this start of the board: its dream is showing (nothing touched for its
  # "Dream after"), or its last word in the journal about sleeping is "asleep"; and in either case it has not said
  # "at it" (a hand on a control, the wand, the thing picked up) in the last three minutes.
  log=$(journalctl -b -u hubba-desk --no-pager -o short-unix 2>/dev/null | grep -E ' (asleep|awake|at it)' | tail -40)
  last=$(echo "$log" | grep ' at it' | tail -1 | cut -d. -f1)
  [ -n "$last" ] && [ $(( $(date +%s) - last )) -lt 180 ] && exit 1
  DISPLAY=:0 xwininfo -root -children 2>/dev/null | grep -q '"Dream"' && exit 0
  [ -f /run/hubba/desk ] || exit 0  # (Hubba's own patterns have the panel: the dream, where Settings' Dream is "hubba"; with Desk mode on there is no sleep to wait for)
  echo "$log" | grep -E ' (asleep|awake)' | tail -1 | grep -q ' asleep'
  ;;
start)
  sh "$0" stop
  rm -rf $R/run $R/home && mkdir -p $R/run $R/home/paint $R/home/circuit $R/home/semi $R/home/tools $R/home/pictures || exit 1
  printf 'Hello from a Guyght Phone.\n' > $R/home/hello.txt
  # What Hubba says of the controls and the tilt sensor is the real thing's, read and never written: links, so that
  # Buttons, Motion and Diagnostics' Ctrl page show a device and not "no table from Hubba".
  for f in controls tilt motion; do [ -e /run/hubba/$f ] && ln -s /run/hubba/$f $R/run/$f; done
  { printf 'skin=light\ntop=left\nstartup=none\nlevel=4096\ndream_after=0\nsleep_after=0\noff_after=0\nrotate_auto=off\nprobe_flip=none\nprobe_touch=12\n'; shift; for line in "$@"; do echo "$line"; done; } > $R/settings
  cd "$here/../desk" || exit 1
  HOME=$R/home LOGNAME=GuyghtPhone USER=GuyghtPhone DESK_DISPLAY=:7 HUBBA_RUN=$R/run DESK_SETTINGS=$R/settings \
    PAINT_FOLDER=$R/home/paint CIRCUIT_FOLDER=$R/home/circuit SEMI_FOLDER=$R/home/semi LIGHT_TOOLS=$R/home/tools \
    DIAG_TMAG=$R/run/tmag DIAG_STATUS=$R/run/status \
    HUBBA_REBOOT=true HUBBA_POWEROFF=true setsid nohup ./session > $R/session.log 2>&1 < /dev/null &
  echo $! > $R/session.pid
  for _ in 1 2 3 4 5 6 7 8 9 10 11 12 13 14 15 16 17 18 19 20 21 22 23 24 25 26 27 28 29 30; do
    [ -S $R/run/input ] && [ -f $R/run/x/Xvfb_screen0 ] && { sleep 4; echo "the hidden desktop is up"; exit 0; }
    sleep 0.5
  done
  echo "the hidden desktop did not come up:"; tail -5 $R/session.log; exit 1
  ;;
stop)
  [ -f $R/session.pid ] || exit 0
  pid=$(cat $R/session.pid)
  kill -TERM -- -$pid 2>/dev/null; sleep 1; kill -KILL -- -$pid 2>/dev/null
  for p in $(pgrep -u "$(id -u)" -f 'Xvfb :7 '); do kill $p 2>/dev/null; done  # (its X server, if the group's end left it)
  rm -f $R/session.pid
  ;;
*) sed -n 2,9p "$0" ;;
esac
