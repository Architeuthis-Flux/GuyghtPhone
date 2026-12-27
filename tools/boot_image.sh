#!/bin/bash
# Store a picture in the panel, cropped to fill 160 x 135, and make it the saved pattern.
#
#   tools/boot_image.sh picture.png [port]
#
# Close the serial monitor first. The picture replaces the one stored before. With the menu's
# "boot cycle" on it is one stop in the start-up cycle; with it off it shows at every start.
set -euo pipefail
[ $# -ge 1 ] || { echo "usage: tools/boot_image.sh picture [port]" >&2; exit 2; }
picture=$1
shift
ffmpeg -nostdin -loglevel error -i "$picture" -frames:v 1 \
  -vf "scale=160:135:force_original_aspect_ratio=increase,crop=160:135:exact=1" -f rawvideo -pix_fmt yuvj420p - |
  python3 "$(dirname "$0")/send_video.py" --boot-image ${1+"$@"}
