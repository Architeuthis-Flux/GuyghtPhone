#!/bin/sh
# guyghtOS on a PC's own screen, for want of the panel and the wand (the tablet, 2026-12-21; Kevin: "use the installed
# display as the led panel and the touch panel as the probe for now"). Hubba runs on its model of the PRUs, the desktop
# on a hidden X screen exactly as on the board, and tablet_view.py's window on the PC's screen is the panel: it shows
# what Hubba would put on the LEDs, and a finger on it is the probe: a magnet over Hubba's sensors, which are made of
# software here (--fit tmag on the model), so the fit, the pointer and the probe's light are the device's own.
# A finger OVER the glass is the probe held over it where tablet_touch.py can read the touch chip itself (the tablet's
# Goodix; root, through `sudo -n`: without that it is touch only), and the phone's buttons are keys and a second small
# window. tablet_view.py's top has both.
#
#   Beagle/tablet.sh        start all of it. Closing the window, Ctrl-C, or this ending stops all of it
#
# Once, on the PC:  make hubba desk  in this folder (README.md has the packages: `make desk-packages` names them, and g++)
# NEVER AS ROOT, and never the README's `sudo ./hubba` lines there: tmag.h takes any Linux whose /dev/mem opens for the
# board, and a PC's /dev/mem is the PC's own memory.
[ "$(id -u)" = 0 ] && { echo "Not as root: see the top of $0." >&2; exit 1; }
here=$(cd "$(dirname "$0")" && pwd)
export HUBBA_MODEL=1 HUBBA_REBOOT=true HUBBA_POWEROFF=true # the model; Settings' Reboot and Power off do nothing here
# THE PC'S OWN POWER KEY STAYS THE PC'S. On the board Hubba keeps logind from acting on the case's button while the
# desktop lives (desk.h: key_tick, `systemd-inhibit --what=handle-power-key`); here that would take the power key from
# whoever's computer this is, for as long as the window is open. The check's stand-in does nothing instead: it only
# waits for Hubba to go, which it knows by its own parent being another program than the one that started it (the
# fourth word of /proc/PID/stat). Hubba starts it in a process group of its own, which the `kill 0` at the end of
# this script does not reach: a plain `sleep infinity` here was left running after every start, 2026-12-30.
export HUBBA_KEYHOLD='while read -r a b c parent rest < /proc/$$/stat && [ "$parent" = "$PPID" ]; do sleep 2; done'
export HUBBA_RUN="${XDG_RUNTIME_DIR:-/tmp}/hubba" DESK_DISPLAY=:7
export VIEW_DISPLAY="${DISPLAY:-:0}" # the PC's own screen (the desktop itself is on the hidden one)
mkdir -p "$HUBBA_RUN" "$HOME/hubba-data" || exit 1
cd "$here" || exit 1
# A Python of guyghtOS's own, where there is one beside this tree (../python: tablet_touch_data/tools/get_python.sh
# builds it). The apps are written for the board's (Debian 13: 3.13), and a PC's own may be older: Mint 20's is 3.8,
# on which the Tools app ends once any tool is installed (it reads their files with tomllib, 3.11) and two of the
# apps' own checks fail. Everything started from here finds it first, as `python3`.
[ -x "$here/../python/bin/python3" ] && PATH="$here/../python/bin:$PATH"
[ -x ./hubba ] && [ -x desk/mlvwm ] || { echo "Not built yet: make hubba desk (in $here)" >&2; exit 1; }
# A FIRST START ON THIS PC (no settings file yet) gets the one device's look in place of the desktop's own defaults:
# the Light skin (a list of words; the default is the Mac one), its wand's light and tracking (sim/light.txt has them,
# for the films), no power-off timer, NO CLICK BY HOLDING STILL (probe_dwell=0, as the device has it: the desktop's own
# 1.2 s would click whatever a resting mouse is over), and A MADE-UP MAGNET OF 45000: at the wand's own strength the fit
# refuses a magnet over the picture's top and bottom twelve rows (the tablet, 2026-12-21; the Mac's model, 2026-12-30),
# and the viewer makes its magnet as strong as this line says. A settings file that is there is never touched.
settings="${DESK_SETTINGS:-$HOME/.guyghtos}"
[ -e "$settings" ] || { grep -v -e '^#' -e '^probe_strength=' sim/light.txt; printf 'skin=light\nprobe_strength=45000\nprobe_dwell=0\noff_after=0\n'; } > "$settings"
if pgrep -u "$(id -u)" -x hubba > /dev/null; then echo "It is running already." >&2; exit 0; fi
# mlvwm ends at once (a crash while it draws its complaint) without Adobe's 12-pixel fonts, its built-in default, and the
# menu bar's own is Adobe's Helvetica too: the packages xfonts-75dpi and xfonts-100dpi, which the board has and this PC
# may not. Until they are installed, a stand-in: one more font folder for the hidden X server, in which those two names
# are fonts of xfonts-base. Xvfb is desk/session's to start, so a wrapper of that name is met first.
if [ ! -d /usr/share/fonts/X11/75dpi ] || [ ! -d /usr/share/fonts/X11/100dpi ]; then
  mkdir -p "$HUBBA_RUN/fonts" "$HUBBA_RUN/bin" || exit 1
  echo 0 > "$HUBBA_RUN/fonts/fonts.dir"
  printf '"%s" "%s"\n' \
    -adobe-helvetica-medium-r-normal--12-120-75-75-p-67-iso8859-1 -misc-fixed-medium-r-semicondensed--13-120-75-75-c-60-iso8859-1 \
    -adobe-helvetica-bold-r-normal--11-80-100-100-p-60-iso8859-1 -misc-fixed-bold-r-semicondensed--13-120-75-75-c-60-iso8859-1 > "$HUBBA_RUN/fonts/fonts.alias"
  fonts=/usr/share/fonts/X11/misc
  for f in /usr/share/fonts/X11/100dpi /usr/share/fonts/X11/75dpi; do [ -d $f ] && fonts=$fonts,$f; done
  printf '#!/bin/sh\nexec /usr/bin/Xvfb "$@" -fp %s,%s,built-ins\n' "$fonts" "$HUBBA_RUN/fonts" > "$HUBBA_RUN/bin/Xvfb"
  chmod +x "$HUBBA_RUN/bin/Xvfb"
  PATH="$HUBBA_RUN/bin:$PATH"
fi
trap 'trap - EXIT INT TERM; kill 0' EXIT INT TERM # everything this started goes with it
rm -f "$HUBBA_RUN/pretend" # (no magnet left over from the last time)
./hubba --port pty --data "$HOME/hubba-data" --fit tmag > "$HUBBA_RUN/hubba.log" 2>&1 &
# The desktop, begun again whenever it ends: on the board systemd does that (guyghtos.service), and desk/session counts on it
(while :; do desk/session >> "$HUBBA_RUN/session.log" 2>&1; sleep 2; done) &
python3 tablet_view.py # (it shows whatever Hubba shows, and ends when its window is closed)
