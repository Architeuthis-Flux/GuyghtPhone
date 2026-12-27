#!/bin/sh
# Claude's: the drum's mark and the drum's push tried in one of the four toolbar apps on a hidden X screen on the board
# (as try_app.sh: the app's own launcher, a folder of its own, nothing of Kevin's touched, nothing on the panel).
# The drum's clicks are X's buttons 5 and 4, its push the key KP_Enter (desk/deskd.py sends those). Counted each time:
# the pixels of the mark's colour on the screen. Pictures: /tmp/try-drum-APP-N.png.     sh try_drum.sh sand|paint|circuit|semi
app=${1:?sand, paint, circuit or semi}
here=$(cd "$(dirname "$0")" && pwd)
rm -rf /tmp/x7 /tmp/try-drum-$app /tmp/try-drum-$app-*.png; mkdir -p /tmp/x7 /tmp/try-drum-$app
Xvfb :7 -screen 0 135x160x24 -fbdir /tmp/x7 > /dev/null 2>&1 &
xvfb=$!
sleep 1
export DISPLAY=:7 CIRCUIT_FOLDER=/tmp/try-drum-$app SEMI_FOLDER=/tmp/try-drum-$app PAINT_FOLDER=/tmp/try-drum-$app
DESK=$here/../desk; export DESK
"$DESK/apps/$app" > /tmp/try-drum-$app.out 2>&1 &
pid=$!
sleep ${2:-5}
kill -0 $pid 2>/dev/null || { echo "the app ended at once:"; cat /tmp/try-drum-$app.out; kill $xvfb; exit 1; }
mark=$( [ $app = paint ] && echo ffff00 || echo f0d040 )
seen() {  # $1: what it is the picture of -> the count of the mark's pixels, and a picture
  cp /tmp/x7/Xvfb_screen0 /tmp/x7/snap  # (the screen as it is this instant: Python takes half a second to start on the board, which is as long as the mark shows)
  python3 - "$here" /tmp/x7/snap "/tmp/try-drum-$app-$n.png" $mark "$1" <<'PY'
import sys
sys.path.insert(0, sys.argv[1])
import xshot
w, h, rows = xshot.read(sys.argv[2])
want = tuple(int(sys.argv[4][k:k + 2], 16) for k in (0, 2, 4))
count = sum(1 for row in rows for p in row if p == want)
open(sys.argv[3], "wb").write(xshot.png(w, h, rows, 3))
print("  %-58s %4d pixels of the mark's colour" % (sys.argv[5], count))
PY
  n=$(( n + 1 ))
}
n=1
xdotool mousemove 70 90; sleep 0.3
seen "as it starts"
xdotool click --repeat 3 --delay 30 5; sleep 0.15
seen "three clicks of the drum, 0.15 s after"
sleep 0.7
seen "0.9 s after: the half second is over"
xdotool key KP_Enter; sleep 0.2
seen "the push (KP_Enter), 0.2 s after: taken, and shown again"
sleep 0.8
xdotool click --repeat 5 --delay 30 4; sleep 0.15
seen "five clicks back"
xdotool key KP_Enter; sleep 0.5
seen "the push there, 0.5 s after"
xdotool key Escape; sleep 0.6
seen "after one Escape"
kill -0 $pid 2>/dev/null && { xdotool key Escape; sleep 0.5; kill -0 $pid 2>/dev/null && xdotool key Escape; }
k=0; while kill -0 $pid 2>/dev/null && [ $k -lt 32 ]; do sleep 0.25; k=$(( k + 1 )); done
if kill -0 $pid 2>/dev/null; then echo "STILL RUNNING eight seconds after Escape: cut off"; kill $pid; else wait $pid; echo "left by Escape, status $?"; fi
[ -s /tmp/try-drum-$app.out ] && { echo "what it said:"; head -5 /tmp/try-drum-$app.out; }
kill $xvfb 2>/dev/null
