#!/bin/sh
# Claude's: one of the two simulators tried on a hidden X screen on the board, as the desktop starts it (by its
# launcher in desk/apps, DESK set; run the whole of this under `taskset -c 0,2` for the desktop's two cores) but
# where nobody sees it and with a folder of its own (so nothing of Kevin's is touched): started, the pointer
# swept over it as a wand sweeps (fifty moves a second), its menu worked by taps, a part drawn, left by Escape.
# Pictures of the hidden screen go to /tmp/try-APP-N.png (first-run/xshot.py), the app's own timing lines to
# /tmp/try-APP-time.txt, what happened to stdout.     sh try_app.sh circuit|semi
app=${1:?circuit or semi}
here=$(cd "$(dirname "$0")" && pwd)
bin=$here/../$app/$app
[ -x "$bin" ] || { echo "$bin is not built"; exit 1; }
rm -rf /tmp/x7 /tmp/try-$app /tmp/try-$app-*.png; mkdir -p /tmp/x7 /tmp/try-$app
Xvfb :7 -screen 0 135x160x24 -fbdir /tmp/x7 > /dev/null 2>&1 &
xvfb=$!
sleep 1
export DISPLAY=:7 CIRCUIT_FOLDER=/tmp/try-$app SEMI_FOLDER=/tmp/try-$app
shot() { python3 "$here/xshot.py" /tmp/x7/Xvfb_screen0 /tmp/try-$app-$1.png 4 | sed "s/^/  picture $1: /"; }
tap() { xdotool mousemove $1 $2; sleep 0.15; xdotool mousedown 1; sleep 0.08; xdotool mouseup 1; sleep ${3:-0.4}; }
sweep() {  # the pointer round the screen for $1 seconds, fifty moves a second
  n=0; while [ $n -lt $(( $1 * 50 )) ]; do xdotool mousemove $(( 20 + (n * 7) % 100 )) $(( 20 + (n * 3) % 125 )); n=$(( n + 1 )); sleep 0.016; done
}
DESK=$here/../desk; export DESK
"$DESK/apps/$app" --time 2> /tmp/try-$app-time.txt &   # (as the desktop starts it: its launcher, with DESK set; the launcher becomes the app)
pid=$!
sleep 3
kill -0 $pid 2>/dev/null || { echo "the app ended at once:"; cat /tmp/try-$app-time.txt; kill $xvfb; exit 1; }
echo "started (pid $pid), $(grep -c . /tmp/try-$app-time.txt) timing lines so far"
shot 1
sweep 4
shot 2
echo "  timing while swept: $(tail -2 /tmp/try-$app-time.txt | head -1)"
if [ $app = circuit ]; then
  tap 124 7; shot 3                 # the menu
  tap 40 33; shot 4                 # Examples
  tap 40 72; tap 40 72 1.5; shot 5  # Transistors, Astable multivibrator
  sleep 4; shot 6
  echo "  timing with the astable: $(tail -1 /tmp/try-$app-time.txt)"
  tap 5 53                          # the column's resistor
  xdotool mousemove 40 40; sleep 0.2; xdotool mousedown 1; sleep 0.1; xdotool mousemove 60 40; sleep 0.1; xdotool mousemove 80 40; sleep 0.2; shot 7; xdotool mouseup 1; sleep 0.5
  shot 8
  tap 54 7; shot 9                  # all the parts
  xdotool key Escape; sleep 0.4
  xdotool mousemove 5 20; sleep 0.5; shot 10   # a name beside the column
fi
if [ $app = semi ]; then
  tap 124 7; shot 3                 # the menu
  tap 40 33; shot 4                 # Examples
  tap 40 59 2; shot 5               # RC Circuit
  sleep 6; shot 6
  echo "  timing with the RC circuit: $(tail -1 /tmp/try-$app-time.txt)"
  sweep 3
  echo "  timing while swept:         $(tail -1 /tmp/try-$app-time.txt)"
  tap 84 7; shot 7                  # the scalar views
  tap 40 44 1; shot 8               # one of them
  tap 5 41                          # the left column's third: metal
  xdotool mousemove 45 50; sleep 0.2; xdotool mousedown 1; sleep 0.1; xdotool mousemove 60 50; sleep 0.1; xdotool mousemove 85 50; sleep 0.2; xdotool mouseup 1; sleep 0.8
  shot 9
  xdotool mousemove 128 30; sleep 0.6; shot 10   # a name beside the right column
  sleep 4                           # (long enough for the design to be kept by itself)
  echo "  timing at the end:          $(tail -1 /tmp/try-$app-time.txt)"
fi
sleep 1.5
xdotool key Escape; sleep 0.5; xdotool key Escape
n=0; while kill -0 $pid 2>/dev/null && [ $n -lt 32 ]; do sleep 0.25; n=$(( n + 1 )); done   # (Semi writes its design on the way out: a second or two on the board)
if kill -0 $pid 2>/dev/null; then echo "STILL RUNNING eight seconds after Escape: cut off"; kill $pid; else wait $pid; echo "left by Escape, status $? (after about $(( n / 4 )) s)"; fi
echo "kept: $(ls -la /tmp/try-$app/ 2>/dev/null | grep -c now) file(s): $(ls /tmp/try-$app/ -A | tr '\n' ' ')"
grep -c . /tmp/try-$app-time.txt | sed 's/^/timing lines: /'
kill $xvfb 2>/dev/null
