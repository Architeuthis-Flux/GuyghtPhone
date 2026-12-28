#!/usr/bin/env python3
"""record.py: on the device, a track played to a desktop that nobody sees, and that desktop's screen filmed.

    HUBBA_RUN=/tmp/sim/run python3 record.py TRACK OUT

TRACK is wandsim's track.txt: each line's first nine numbers are a time and the line Hubba hands the desktop
("f x y z ok err px py height"). They are sent to that desktop's input socket ($HUBBA_RUN/input) at their times, as
Hubba sends them. Meanwhile, thirty times a second, the desktop's screen is read from its X server's own file
($HUBBA_RUN/x/Xvfb_screen0: its last 135 x 160 x 4 bytes are the picture) and every picture that differs from the one
before is kept, with its time on the track's clock:

    OUT/screen.bgrx   the pictures, 86,400 bytes each, blue green red and a byte of nothing a pixel
    OUT/screen.txt    each one's time
    OUT/fit.txt       "T line": each line of the desktop's `fit` file (its levers for the fit and the light) as it
                      first stood and whenever it changed: the light dimmed for an app, and so on

If a file input.txt lies beside TRACK, its lines "T WORDS" are sent to the same socket at their times as well: the
other hand's controls, as Hubba says them ("b 5 1" and "b 5 0" a click of the drum, "k KP_Enter 1" its push).

If wandsim's tmag.txt and glow.txt lie beside TRACK, the made-up sensors' table and the fit's report are put, at
their times, where that desktop's Diagnostics reads them ($HUBBA_RUN/tmag and $HUBBA_RUN/status: desk.sh points it
there), so its Magnets page shows the film's magnet and not the real panel's.

THE DESKTOP IS NEVER THE PANEL'S OWN: this refuses to run with HUBBA_RUN unset or /run/hubba. sim/desk.sh starts and
stops the hidden one. Nothing here writes outside OUT and that desktop's socket.
"""
import os, socket, sys, time

W, H = 135, 160
RUN = os.environ.get("HUBBA_RUN", "")
if not RUN or os.path.realpath(RUN) == "/run/hubba":
    sys.exit("record.py films a hidden desktop only: HUBBA_RUN names its folder (see sim/desk.sh)")
track, out = sys.argv[1], sys.argv[2]
os.makedirs(out, exist_ok=True)
lines = [(float(w[0]), "f " + " ".join(w[1:9])) for w in (line.split() for line in open(track)) if len(w) >= 9]
try:  # (the other controls' lines, among the fit's by their times)
    lines = sorted(lines + [(float(t), words) for t, _, words in (line.strip().partition(" ") for line in open(os.path.join(os.path.dirname(os.path.abspath(track)), "input.txt"))) if words])
except OSError:
    pass
sock = socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM)
screen = open(RUN + "/x/Xvfb_screen0", "rb")
size = os.fstat(screen.fileno()).st_size


def text_of(path):
    try:
        return open(path).read()
    except OSError:
        return ""


def put(path, text):  # whole or not at all: a reader never has half of it
    with open(path + ".new", "w") as f:
        f.write(text)
    os.replace(path + ".new", path)


beside = os.path.dirname(os.path.abspath(track))
tables = [(float(block.split("\n", 1)[0]), block.split("\n", 1)[1]) for block in text_of(beside + "/tmag.txt").split("@ ")[1:]]
reports = [(float(w[0]), w[1]) for w in (line.split(" ", 1) for line in text_of(beside + "/glow.txt").splitlines()) if len(w) == 2]
table_n = report_n = 0
last, levers, n, shown, kept = None, {}, 0, 0, 0
began = time.monotonic()
with open(out + "/screen.bgrx", "wb") as pictures, open(out + "/screen.txt", "w") as times, open(out + "/fit.txt", "w") as fit:
    while True:
        t = time.monotonic() - began
        while n < len(lines) and lines[n][0] <= t:
            try:
                sock.sendto(lines[n][1].encode(), RUN + "/input")
            except OSError:
                pass  # (nobody there for a moment: dropped, as Hubba's would be)
            n += 1
        if table_n < len(tables) and tables[table_n][0] <= t:
            while table_n + 1 < len(tables) and tables[table_n + 1][0] <= t:
                table_n += 1
            put(RUN + "/tmag", tables[table_n][1])
            table_n += 1
        if report_n < len(reports) and reports[report_n][0] <= t:
            while report_n + 1 < len(reports) and reports[report_n + 1][0] <= t:
                report_n += 1
            put(RUN + "/status", "fit    " + reports[report_n][1] + "\n")  # (Hubba's report has a line for each thing; of them all only the fit's is the film's to say)
            report_n += 3  # (ten a second is plenty for a page that looks twice a second)
        if t >= shown / 30:
            shown = int(t * 30) + 1
            screen.seek(size - W * H * 4)
            now = screen.read(W * H * 4)
            if now != last:
                pictures.write(now), times.write("%.4f\n" % t)
                last, kept = now, kept + 1
            for line in text_of(RUN + "/fit").splitlines():  # ("name=value", "glow name=value": the first word or two name the lever)
                name = line.split("=")[0]
                if levers.get(name) != line:
                    levers[name] = line
                    fit.write("%.4f %s\n" % (t, line))
        if n >= len(lines) and t > lines[-1][0] + 0.5:
            break
        time.sleep(0.004)
print("record.py: %.1f s played, %d lines, %d pictures kept" % (lines[-1][0], len(lines), kept))
