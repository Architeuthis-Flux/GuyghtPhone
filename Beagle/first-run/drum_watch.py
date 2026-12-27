#!/usr/bin/env python3
"""Claude's: watch the drum while Kevin turns it, on the board, as the plain user. Nothing is changed: the three pins
are asked for AS_IS (as `gpioget -a` does), and Hubba's table is only read.

  python3 drum_watch.py [SECONDS=180] [QUIET=12]     ends after SECONDS, or QUIET seconds after the last change

It prints two records side by side in time:
  raw    the pins themselves, some 1,500 looks a second (a sleep in the loop: a reader costs the panel's sender).
         "B" is B's line low (B to C), "A" is A's low (A to C), "-" is neither (A to B, or on its way), "AB" both.
         "+c" after it: C's own pin reads HIGH. Under the new Hubba it never should (Hubba holds it low). Under a Hubba
         of before nothing drives C and its pad has no pull: it is high where the drum joins it to A's or B's pull-up.
         A state shorter than 2 ms is dropped: Hubba's own 5 us pulls on A are among them.
  hubba  the drum's line of /run/hubba/controls (written 4 times a second): the pair Hubba has, and its clicks.
"""
import sys, time
import gpiod
from gpiod.line import Direction, Value

LIMIT = float(sys.argv[1]) if len(sys.argv) > 1 else 180
QUIET = float(sys.argv[2]) if len(sys.argv) > 2 else 12
A, B, C = ("/dev/gpiochip3", 2), ("/dev/gpiochip2", 88), ("/dev/gpiochip2", 62)   # P1.34, P1.35, P1.29 (board/link.h)
as_is = gpiod.LineSettings(direction=Direction.AS_IS)
a = gpiod.request_lines(A[0], consumer="drum_watch", config={A[1]: as_is})
bc = gpiod.request_lines(B[0], consumer="drum_watch", config={(B[1], C[1]): as_is})


def hubba():
    try:
        for line in open("/run/hubba/controls"):
            if line.startswith("drum\t"): return "  ".join(line.rstrip("\n").split("\t")[2:])
    except OSError: pass
    return "(no table)"


start = last_change = time.monotonic()
state = since = None           # the raw state standing now, and since when
pending = None                 # (state, since) not yet 2 ms old
table, table_at, moved, looks, c_high = None, 0.0, False, 0, 0
stood = []                     # (state, seconds) of every raw state that stood
print(f"watching for up to {LIMIT:.0f} s: turn the drum slowly, a detent at a time")
while True:
    now = time.monotonic()
    al, (bl, cl) = a.get_value(A[1]) == Value.INACTIVE, (v == Value.INACTIVE for v in bc.get_values([B[1], C[1]]))
    looks += 1; c_high += not cl
    raw = ("AB" if al and bl else "A" if al else "B" if bl else "-") + ("" if cl else "+c")
    if raw != (pending[0] if pending else state): pending = (raw, now) if raw != state else None
    if pending and now - pending[1] >= 0.002:
        if state is not None:
            stood.append((state, pending[1] - since)); moved = True; last_change = now
            print(f"{pending[1] - start:8.3f}  raw    {state:>4} stood {1000 * (pending[1] - since):7.0f} ms, now {pending[0]}")
        state, since, pending = pending[0], pending[1], None
    if now >= table_at:
        table_at = now + 0.05
        t = hubba()
        if t != table:
            if table is not None: last_change = now
            table = t; print(f"{now - start:8.3f}  hubba  {t}", flush=True)
    if now - start > LIMIT or (moved and now - last_change > QUIET): break
    time.sleep(0.0004)
took = time.monotonic() - start
print(f"\n{looks} looks in {took:.1f} s ({looks / took:.0f} a second). C's pin read high in {c_high} of them (it should in none: Hubba holds it low).")
print("raw states that stood, in order:", " ".join(s for s, _ in stood + [(state, 0)]))
print("hubba's line at the end:", table)
