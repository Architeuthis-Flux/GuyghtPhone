#!/usr/bin/env python3
"""A pretend magnet probe, for trying the desktop without the sensors: it writes the lines
Hubba writes ("f X Y Z OK", fifty a second) to the input socket.

    python3 fake_probe.py PX,PY,Z,SECONDS ...

Each step glides from where the last one ended to pixel PX, PY of the screen at Z mm above
the sensors, taking SECONDS (0: at once). The first step starts where it ends. E.g. a tap
on pixel 30, 62 (the touch height is 12 mm unless set: probe.py):

    python3 fake_probe.py 30,62,40,0.5 30,62,5,0.3 30,62,5,0.2 30,62,40,0.3

The pixels are turned into mm as probe.py turns them back, for the picture's top at the
panel's left and probe_flip=none. HUBBA_RUN names another folder than /run/hubba.
"""
import os, socket, sys, time

from probe import PITCH

steps = [[float(v) for v in arg.split(",")] for arg in sys.argv[1:]]
to = os.environ.get("HUBBA_RUN", "/run/hubba") + "/input"
sock = socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM)
at = steps[0][:3]
for px, py, z, seconds in steps:
    n = max(1, round(seconds * 50))
    for i in range(1, n + 1):
        x, y, h = (a + (b - a) * i / n for a, b in zip(at, (px, py, z)))
        sock.sendto(f"f {(y - 79.5) * PITCH:.2f} {(x - 67) * PITCH:.2f} {h:.2f} 1".encode(), to)
        time.sleep(0.02)
    at = [px, py, z]
