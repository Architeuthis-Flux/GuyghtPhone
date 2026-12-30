#!/usr/bin/env python3
"""Record what the sixteen sensors read when the device is moved, for looking at the zero afterwards.

Runs on the board beside Hubba, as the plain user, and changes nothing of Hubba's: it reads the status file
and the controls table three times a second into OUT/watch.txt, and when the tilt chip's "down" changes
(the device was turned, picked up or set down) it asks the fit for fifteen seconds of raw readings
("fit log 1500" in the `say` file, fit.cpp) and keeps them as OUT/HHMMSS.log: a "Z" line (the zero) and
"T seconds + 48 numbers" lines, mT, each part's own axes.

    nice -n 19 python3 move_rec.py [OUT] &        OUT: default /tmp/moves (kept until the board restarts)
    python3 move_rec.py --check                   the reading of the table and the rule, no board

One log at a time, and no more than one every twenty seconds.
"""
import os, re, shutil, sys, time

RUN = os.environ.get("HUBBA_RUN", "/run/hubba")
STATUS = os.environ.get("DIAG_STATUS", "/tmp/hubba-status")
MOVED_G, ROUNDS, LOG_S, GAP_S = 0.04, 1500, 16.0, 20.0


def down(controls):  # the controls table's tilt row -> (x, y, z) in g, None if no chip says
    m = re.search(r"^tilt\t[^\t]*\t[^\t]*down is ([-+.\d]+) ([-+.\d]+) ([-+.\d]+) g", controls or "", re.M)
    return tuple(float(v) for v in m.groups()) if m else None


def moved(was, now, bar=MOVED_G):  # "down" another way by more than the bar on some axis
    return was is not None and now is not None and max(abs(a - b) for a, b in zip(was, now)) > bar


def read(path):
    try:
        with open(path) as f:
            return f.read()
    except OSError:
        return None


def main(out):
    os.makedirs(out, exist_ok=True)
    rest, logging_until, last = None, 0.0, -1e9
    while True:
        now = time.time()
        d = down(read(RUN + "/controls"))
        fit = next((line for line in (read(STATUS) or "").splitlines() if line.startswith("fit")), "")
        with open(out + "/watch.txt", "a") as f:
            f.write("%s | %s | %s\n" % (time.strftime("%H:%M:%S") + ".%03d" % (now % 1 * 1000), " ".join("%.3f" % v for v in d) if d else "-", fit[:400]))
        if logging_until and now >= logging_until:  # the fit's log is whole: keep it under the time it began
            logging_until = 0.0
            try:
                shutil.copy(RUN + "/tmag.log", out + "/" + time.strftime("%H%M%S", time.localtime(last)) + ".log")
            except OSError:
                pass
        if rest is None:
            rest = d
        elif moved(rest, d) and not logging_until and now - last > GAP_S:
            last, logging_until, rest = now, now + LOG_S, d
            try:
                with open(RUN + "/say", "a") as f:
                    f.write("fit log %d\n" % ROUNDS)
            except OSError:
                pass
        elif not logging_until:
            rest = d if d is not None and not moved(rest, d) else rest  # (follows a slow lean; a move is against where it last lay)
        time.sleep(0.3)


def check():
    table = "drum\tP1.34 P1.35\tA B\t12 clicks\ntilt\tP2.09 P2.11\tMPU-9250 at 0x68: down is +0.02 -0.01 -0.99 g\t3 shakes\n"
    assert down(table) == (0.02, -0.01, -0.99) and down("tilt\tP2.09\tno chip\t\n") is None and down(None) is None
    assert not moved((0.02, -0.01, -0.99), (0.03, -0.01, -1.0)) and moved((0.02, -0.01, -0.99), (0.5, -0.01, -0.85)) and not moved(None, (0, 0, 1))
    print("move_rec.py: the table's reading and the rule pass")


if __name__ == "__main__":
    check() if "--check" in sys.argv else main(next((a for a in sys.argv[1:] if not a.startswith("-")), "/tmp/moves"))
