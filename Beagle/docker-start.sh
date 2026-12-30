#!/bin/sh
# What the container runs (Dockerfile): a hidden X screen stands in for the PC's own, guyghtOS's two windows open on
# it (tablet.sh), and a browser sees that screen through noVNC on port 6080. Nothing here is for the board or a PC.
here=$(cd "$(dirname "$0")" && pwd)
# 700 x 1090: the big window (675 x 800) and the buttons' window under it, as tablet_view.py places them, with no
# window manager to move them. With none, the keys go to the window the pointer is over.
Xvfb :0 -screen 0 700x1090x24 -nolisten tcp > /tmp/screen.log 2>&1 &
for _ in 1 2 3 4 5 6 7 8 9 10; do xdpyinfo -display :0 > /dev/null 2>&1 && break; sleep 0.5; done
x11vnc -display :0 -forever -shared -nopw -quiet -localhost -rfbport 5900 > /tmp/vnc.log 2>&1 &
websockify --web /usr/share/novnc 6080 localhost:5900 > /tmp/web.log 2>&1 &
echo "guyghtOS is starting. Open http://localhost:6080 in a browser. Ctrl-C here stops it."
# tablet.sh in the background, and this shell waiting for it: `docker run`'s Ctrl-C and `docker stop` are a signal to
# this shell alone (it is the container's first program), and a shell that waits on a foreground command hears a
# signal only when that command has ended, which tablet.sh never does by itself here. Told to stop, this ends, and
# the container with it and everything in it.
DISPLAY=:0 "$here/tablet.sh" &
trap 'trap - INT TERM; kill 0; exit 0' INT TERM
wait $!
