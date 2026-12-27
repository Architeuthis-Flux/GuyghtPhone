#!/bin/bash
# Make the panel an external monitor for this Mac: create a virtual display called "Hubba",
# capture it, and stream it to the panel. Runs until you press Ctrl-C, which removes the display.
#
#   tools/monitor.sh [scale] [fps] [sender options]
#
# scale: the desktop is 160*scale x 135*scale pixels, shrunk onto the panel. Default 5
#        (800 x 675), the smallest that System Settings > Displays lists; there you can
#        arrange it and pick a larger size.
# fps:   frames a second captured and offered to the panel (default 30).
# sender options: passed to send_video.py, e.g. --budget 0 for exact frames at a lower rate.
#
# While it runs, + and - change the panel's brightness.
#
# Close the serial monitor first. macOS asks once to let your terminal record the screen.
# Needs ffmpeg, pyserial and the Xcode command line tools.
set -euo pipefail
cd "$(dirname "$0")"
scale=${1:-5} fps=${2:-30}
if [ $# -ge 2 ]; then shift 2; else shift $#; fi # what is left goes to the sender

work=$(mktemp -d -t hubba_monitor)
clang -fobjc-arc -framework Cocoa virtual_display.m -o "$work/display"
"$work/display" "$scale" >"$work/screen" &
display=$!
trap 'kill $display 2>/dev/null; wait $display 2>/dev/null; rm -rf "$work"' EXIT

# The display program prints the exact name ffmpeg knows its screen by ("Capture screen N").
# Capturing by that name, never by a guessed number, means a camera can't be streamed by mistake.
for _ in 1 2 3 4 5 6 7 8 9 10; do
  sleep 0.5
  [ -s "$work/screen" ] && break
  kill -0 $display 2>/dev/null || exit 1 # it gave up and has said why
done
screen=$(head -1 "$work/screen")
[ -n "$screen" ] || { echo "the virtual display did not appear" >&2; exit 1; }

echo "Streaming the \"Hubba\" display ($screen). Arrange it in System Settings > Displays. Ctrl-C to stop." >&2
# -nostdin: the keyboard belongs to the sender's brightness keys, not to ffmpeg
ffmpeg -nostdin -loglevel error -f avfoundation -pixel_format bgr0 -framerate "$fps" -capture_cursor 1 -i "$screen:none" \
  -vf "fps=$fps,scale=160:135:flags=area" -f rawvideo -pix_fmt yuvj420p - | python3 send_video.py ${1+"$@"}
