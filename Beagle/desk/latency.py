#!/usr/bin/env python3
"""How long the desktop takes to answer the probe, stage by stage, measured on the board.

A pretend probe is put at one place of the screen and then another (lines to deskd.py's
socket, as Hubba sends them), and each stage is timed on the board's one monotonic clock:

    pointer   the X pointer is at the new place            (deskd.py: the line read, the move made)
    drawn     the X screen's picture has changed there     (the app under the pointer has drawn
              its answer: the row lettered in the rainbow, the row shown the other way round)
    panel     that picture is on the panel                 (Hubba: its look at the screen, the 12 ms
              of sending. The file /run/hubba/shown, which Hubba stamps at every picture)

    python3 latency.py hover X1,Y1 X2,Y2 [N]    the pointer between two places, N times each way (10)
    python3 latency.py tap X,Y [N]              a touch and a lift at one place, N times: when the
                                                screen answers the touch, and the lift

With the real probe over the panel Hubba's own lines come too, and the numbers mean nothing.
The places are pixels of the 135 x 160 screen; what is under them is whatever is open.
"""
import mmap, os, socket, statistics, struct, sys, time

RUN = os.environ.get("HUBBA_RUN", "/run/hubba")
W, H = 135, 160


def screen():  # Xvfb's picture, as Hubba reads it: the file, and where its pixels begin
    f = open(RUN + "/x/Xvfb_screen0", "rb")
    m = mmap.mmap(f.fileno(), 0, access=mmap.ACCESS_READ)
    head = struct.unpack(">25I", m[:100])
    return m, head[0] + head[19] * 12


def shown():  # when Hubba last had a picture of the screen on the panel, seconds of the monotonic clock
    try:
        return int(os.pread(stamp, 20, 0)) / 1e9
    except (ValueError, OSError):
        return 0.0


def wait(test, until):
    while time.monotonic() < until:
        if test():
            return time.monotonic()
        time.sleep(0.0003)
    return None


def one(line, pointer, region):
    """Send the line; -> (seconds to the pointer being at `pointer` or None if no move is asked, seconds to
    the picture changing in `region` (x0, y0, x1, y1), seconds to that being on the panel); None where it never came."""
    x0, y0, x1, y1 = region
    rows = [(at + (y * W + x0) * 4, at + (y * W + x1) * 4) for y in range(y0, y1)]
    before = [pixels[a:b] for a, b in rows]
    t0 = time.monotonic()
    sock.sendto(line.encode(), RUN + "/input")
    end = t0 + 1.0
    t1 = wait(lambda: (lambda p: (p.root_x, p.root_y) == pointer)(root.query_pointer()), end) if pointer else t0
    t2 = wait(lambda: any(pixels[a:b] != was for (a, b), was in zip(rows, before)), end)
    t3 = wait(lambda: shown() >= t2, end) if t2 else None
    return (t1 - t0 if t1 and pointer else None, t2 - t0 if t2 else None, shown() - t0 if t3 else None)


def report(name, trials):
    for n, stage in enumerate(("pointer", "drawn", "panel")):
        got = [t[n] * 1000 for t in trials if t[n] is not None]
        if got:
            print("  %-22s %-8s median %5.1f ms, worst %5.1f ms, %d of %d" % (name if n == 0 or not any(t[0] is not None for t in trials) else "", stage, statistics.median(got), max(got), len(got), len(trials)))
        elif n or any(t[0] is not None for t in trials):
            print("  %-22s %-8s never" % ("", stage))


if __name__ == "__main__":
    from Xlib import display
    root = display.Display().screen().root
    sock = socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM)
    pixels, at = screen()
    try:
        stamp = os.open(RUN + "/shown", os.O_RDONLY)
    except OSError:
        stamp = -1  # (a Hubba from before it stamped its pictures: the panel's stage is "never")
    kind, places = sys.argv[1], [tuple(int(v) for v in p.split(",")) for p in sys.argv[2:] if "," in p]
    n = int(sys.argv[-1]) if "," not in sys.argv[-1] else 10
    band = lambda p: (0, max(p[1] - 8, 0), W - 1, min(p[1] + 8, H))  # the rows of the screen about a place: what answers there
    line = lambda p, height: "f 0 0 %d 1 1.0 %d %d %d" % (10 + height, p[0], p[1], height)  # (x y z are not used when the pixel is given)
    if kind == "hover":
        trials = {0: [], 1: []}
        one(line(places[0], 20), places[0], band(places[0])), time.sleep(0.5)
        for k in range(2 * n):
            to = places[(k + 1) % 2]
            trials[(k + 1) % 2].append(one(line(to, 20), to, band(to)))
            time.sleep(0.4)
        for i in (1, 0):
            report("to %d,%d" % places[i], trials[i])
    else:
        p = places[0]
        one(line(p, 20), p, band(p)), time.sleep(0.5)
        down, up = [], []
        for k in range(n):
            down.append(one(line(p, 0), None, band(p)))
            held = time.monotonic() + 0.4
            while time.monotonic() < held:  # the touch kept up as Hubba keeps it up, a line every 20 ms: with one line alone deskd.py takes the probe for gone after 0.3 s and lets the button go itself, before the lift here is sent (2026-12-12: every lift read "never")
                sock.sendto(line(p, 0).encode(), RUN + "/input")
                time.sleep(0.02)
            up.append(one(line(p, 20), None, band(p)))
            time.sleep(0.8)
        report("touch at %d,%d" % p, down), report("lift", up)
