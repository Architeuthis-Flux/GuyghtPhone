#!/usr/bin/env python3
"""The tablet's touch panel as the probe WITH HOVER: a finger over the glass, not only on it (Kevin, 2026-12-21: "we
should try to get hover readings from the capacitive panel"). tablet_view.py starts this through `sudo -n` and reads
its lines; where that cannot be (no root without a password) it does not start, and the viewer goes on with the
pointer alone: touch, no hover.

It only READS. The touch itself stays the kernel driver's and X's, as on any PC: this says where a finger is while it
is still over the glass, and how high. Root for the chip's bus only; nothing of Hubba is in it (Hubba itself is never
root on a PC: ../tmag.h would take the PC for the board).

  sudo python3 tablet_touch.py          lines on stdout:  FX FY MM 0   (the place as fractions of the screen's width
                                        and height, mm over the glass)  or  away
  python3 tablet_touch.py --check       its sums, against a chip made of software
  sudo python3 tablet_touch.py --back   the chip to normal and the kernel's driver on it, should an older reader of
                                        this file's (it took the driver off) have been killed

THE CHIP: a Goodix GT9271 (firmware 1040) at 0x14 on the I2C bus of `i2c-GDIX1001:00`, the tablet a Vulcan VT1018XC32.
What was measured on it, 2026-12-21 and the night after (HANDOFF.md has the story):
- Its raw readings are at 0x8B98 in its normal mode too, the kernel's driver on it or not: 31 rows of 20 nodes (row
  along the screen's height, column along its width), 16 bits, big end first. A finger lowers a node's reading.
- It scans the rows in groups of four from the outside in (rows 0-3 and 28-30 first, 12-19 last, 2 to 14 ms after a
  scan begins): 77 scans a second, and 24.5 once nobody has touched for 0x8055 seconds, which AT 0x8055 = 0f, AS
  tablet_gain.py LEAVES IT, IS NEVER (13 ms between scans after minutes untouched and unread: seen 2026-12-22).
- WITH ITS FREQUENCY HOPPING ON (as it came), a row read while the chip scans is not final: it is changed again
  before the scan is over, by a hundredth here and there, and a read beside the scan is rubbish. WITH HOPPING OFF
  every row read at any moment is a finished reading, of this scan or the one before. So this wants the chip as
  tablet_gain.py leaves it (`sudo python3 tablet_gain.py gain`: hopping off, the receive gain up, the fast scan
  for good), and says so and ends if hopping is on.
- Read so: nine rows take 9.5 ms on the bus (105 reads a second), the whole grid 34 ms (30 a second); the noise is
  2.9 a node at that gain; one reading in fifty thousand is caught half written (off by 256). A row is often read
  while the chip rewrites it (a sixth of the reads of a band): some of its nodes are this scan's and some the
  last one's, each a finished reading.
- THIS TABLET'S PROCESSOR IS THE OTHER LIMIT (an Atom that stays at 480 MHz under a loop that waits for the bus):
  the sums of one read take it as long as the read. So the reads go on in a thread of their own (run()), and with
  that it sees the whole grid 26 times a second while nobody is there and every one of the chip's 77 scans a
  second in the band around a finger, at half of one core (measured on it, 2026-12-22). Time changes to the sums
  ON THE TABLET: the Mac is twenty times faster.
NOTHING IS WRITTEN TO THE CHIP HERE, but `--back`'s two bytes and the same at the start (the command register to 0:
normal). Its settings are tablet_gain.py's work.
"""
import ctypes
import fcntl
import functools
import math
import operator
import os
import signal
import struct
import sys
import time
from concurrent.futures import ThreadPoolExecutor

ROWS, COLS = 31, 20
N = ROWS * COLS
# ---- the levers ----
# A FINGER'S SUM: its 3 x 3 nodes, each less its baseline, rows' and columns' own drift taken off first (Finger.rows),
# averaged over time, and counted only as far as it is round (find()). Three averages: a quick one (T_QUICK) for a
# finger that is near, a slow one (T_SLOW) that gathers a faint one out of the noise at a quarter second's lag, and
# a slower one still (T_FAR) for the faintest, WHICH IS OFF as this stands (K_FAR_ON below): what it finds is found
# late and follows sluggishly, over half a second; nothing nearer is slowed by it.
T_QUICK, T_SLOW, T_FAR = 0.06, 0.23, 0.6
# THE LEVELS ARE MULTIPLES OF THE NOISE, which is measured as it goes (the middle size of the averaged readings among
# the nodes that are looked at: a finger is a few of them and does not move it): so they hold at either scan rate, at
# any gain, on another panel, and for the band of rows that is read four times as often as the rest.
# Nobody near, the largest sum anywhere is 10 to 12 times that noise in the middle and 17 to 20 at the worst (the
# slow average; the slower one 12 to 14 and 21 to 24: its noise is less white), in the evening's quiet recordings
# played back and on a chip made of software alike. So: a faint finger from K_ON of the slow average's noise until
# under K_OFF, or from K_FAR_ON of the slower one's until under K_FAR_OFF; the off levels are also enough to go and
# read a place closely; one whose quick sum is K_QUICK of the quick noise is near; in the outermost EDGE_ROWS rows
# and EDGE_COLS columns only K_EDGE is a finger (their level steps against the rest, unevenly).
K_ON, K_OFF, K_QUICK, K_EDGE = 24.0, 19.0, 35.0, 88.0
# THE SLOWEST AVERAGE IS OFF. At 28 and 22 it made the one finger of nothing in the four and a half minutes of quiet
# recordings played back (half a second, at the faintest), and without it Kevin's six crosses were seen as early to
# within a tenth of a second (0.41 1.03 0.75 0.67 1.95 1.07 s before landing, against 0.41 1.03 0.84 0.65 1.94 1.02).
# His last two complaints were both of things that were not there. For more range at that price: 28.0, 22.0.
K_FAR_ON, K_FAR_OFF = float("inf"), float("inf")
FAR = K_FAR_ON < float("inf")  # (off, its sums are not done either: they were a third of the work, on a tablet whose processor is the limit)
EDGE_ROWS, EDGE_COLS = 3, 1
# A faint finger has to be there T_FAINT within two nodes of where it began, a near one T_NEAR (Kevin, 23:43: "it
# flickers when nobody's near": noise is over the level here and there by turns, a finger stays).
T_FAINT, T_NEAR = 0.25, 0.04
# THE BASELINE follows each node's reading: slowly as a rule (T_BASE; T_LOOKED while something faint is being looked
# at but is not yet a finger), fast where a reading is well OVER it (T_OVER: nothing raises a reading but a baseline
# taken with a finger there). Under a finger it stands still WHILE THE FINGER STAYS WHERE IT IS for HOLD_S if its
# sum is or has been SUM_CLOSE (counts), for HOLD_FAINT_S if it never was, and then follows at T_FADE. A finger that moves more than two
# nodes begins anew. So NOTHING THAT ONLY HOVERS IN ONE PLACE STAYS FOR GOOD (Kevin, 00:00: "the mouse pointer moving
# around in the bottom corner": the chip's levels had stepped, and under what I took for a finger the baseline
# stood still): a hand on the tablet's edge, a cable, a step of the chip's levels are each a finger for a few
# seconds. A finger ON the glass (a node TOUCH_ON and more under its baseline, the chip's own touch level, until
# under TOUCH_OFF) holds the baseline too; lying still for STILL_S it is taken for a thing left on the glass.
T_BASE, T_LOOKED, T_OVER, T_FADE, HOLD_S, HOLD_FAINT_S, STILL_S, SUM_CLOSE = 20.0, 20.0, 0.07, 1.7, 3.0, 10.0, 10.0, 60.0
T_COLUMN, COLUMN_STEP = 3.0, 0.0003  # how slowly a column's own level is followed (Finger.columns), and how far off it has to be to be followed at once (a step: three times what its middle's own noise comes to)
TOUCH_ON, TOUCH_OFF = 240, 160
# A READING CAUGHT HALF WRITTEN is 256 off, either way, for that one read (one in fifty thousand: in the band around
# a finger, one every few seconds). So a reading more than TORN off the node's last one is not believed until the next
# read says so too: the last one stands in for it. (A finger that lands fast is a read late at its deepest nodes.)
TORN = 128
# HEIGHT is a guess from the sum, in counts at the raised gain: SUM_FAR and less reads as MM_FAR, SUM_NEAR and more as
# MM_NEAR, the logarithm in between. MM_NEAR is over the desktop's "button up" height (TOUCH_MM 2 + probe_lift 3:
# desk/probe.py), so a hovering finger never presses: a press is the kernel's word for it.
SUM_FAR, SUM_NEAR, MM_NEAR, MM_FAR = 15.0, 880.0, 6.0, 25.0
# THE PLACE AND THE HEIGHT ARE STEADIED BY HOW FAST THEY MOVE (a "one euro" filter): held still they are averaged over
# 1 / (2 pi STILL_HZ) s; moving, over less, by SPEED_HZ for every node a second (the height: every 10 mm a second). So
# a finger at rest does not tremble and one that moves is not behind. (On the made-up chip a faint finger at rest
# wandered 1.2 to 1.5 mm with a fixed 0.03 s, and a near one that jumped four nodes took 170 ms.)
STILL_HZ, SPEED_HZ = 1.2, 2.0
# READING: the whole grid in CHUNKS to find a finger; once there is something to look at, the rows BAND either side
# of it three times for every chunk of the rest (a band is one scan of the chip's: 77 a second when it scans fast).
# While a band is read, only what is in it counts: the rest is read too seldom to say anything faint (T_LOST without
# anything there, and the whole grid is looked at again).
# Something faint that does not become a finger within T_PEEK is let go, and that place passed over for T_SKIP:
# while it is looked at the rest of the grid is not.
CHUNKS = ((0, 7), (8, 15), (16, 23), (24, 30))
BAND, T_LOST, T_PEEK, T_SKIP = 4, 0.3, 1.0, 1.0

I2C_RDWR, I2C_M_RD, ADDR = 0x0707, 1, 0x14
CHIP, DRIVER = "i2c-GDIX1001:00", "/sys/bus/i2c/drivers/Goodix-TS"
INNER = [r * COLS + c for r in range(EDGE_ROWS, ROWS - EDGE_ROWS) for c in range(EDGE_COLS, COLS - EDGE_COLS)]
WHERE = {None: (0, ROWS - 1, INNER)}  # the rows that count, and the nodes of them not at the edge: all, and for each band of rows
for _a in range(ROWS - 2 * BAND):
    WHERE[_a] = (_a, _a + 2 * BAND, [i for i in INNER if _a <= i // COLS <= _a + 2 * BAND])


class Msg(ctypes.Structure):
    _fields_ = [("addr", ctypes.c_uint16), ("flags", ctypes.c_uint16), ("len", ctypes.c_uint16), ("buf", ctypes.POINTER(ctypes.c_uint8))]


class Rdwr(ctypes.Structure):
    _fields_ = [("msgs", ctypes.POINTER(Msg)), ("nmsgs", ctypes.c_uint32)]


def read(fd, reg, n):
    w, r = (ctypes.c_uint8 * 2)(reg >> 8, reg & 255), (ctypes.c_uint8 * n)()
    fcntl.ioctl(fd, I2C_RDWR, Rdwr((Msg * 2)(Msg(ADDR, 0, 2, w), Msg(ADDR, I2C_M_RD, n, r)), 2))
    return bytes(r)


def write(fd, reg, value):
    assert (reg, value) in ((0x8040, 0), (0x814E, 0)), "nothing else is ever written to this chip from here"
    w = (ctypes.c_uint8 * 3)(reg >> 8, reg & 255, value)
    fcntl.ioctl(fd, I2C_RDWR, Rdwr((Msg * 1)(Msg(ADDR, 0, 3, w)), 1))


def back(fd):
    """The chip in its normal mode and the kernel's driver on it (kernel 5.4 does not reset the chip when it binds)."""
    try:
        write(fd, 0x8040, 0)
        if not os.path.exists(DRIVER + "/" + CHIP):
            write(fd, 0x814E, 0)
            time.sleep(0.05)
    finally:
        if not os.path.exists(DRIVER + "/" + CHIP):
            with open(DRIVER + "/bind", "w") as f:
                f.write(CHIP)


class Chip:
    """The real one: rows(a, b) -> the raw readings of rows a..b, and the time they were read."""

    def __init__(self):
        self.fd = os.open("/dev/" + os.path.basename(os.path.dirname(os.path.realpath("/sys/bus/i2c/devices/" + CHIP))), os.O_RDWR)

    def rows(self, a, b):
        n = COLS * (b - a + 1)
        return struct.unpack(">%dH" % n, read(self.fd, 0x8B98 + 2 * COLS * a, 2 * n)), time.monotonic()


KEEP = os.path.join(os.path.dirname(os.path.abspath(__file__)), "tablet_touch.keep")


class Kept:
    """The chip, every read of it added to the file KEEP (time, first row, last row, the rows) while that is under
    200 MB (an hour and a half): main() reads through this if the file is there when it starts. For playing back
    to this file's sums exactly what the chip gave them, live (tablet_touch_data/tools/replay5.py): a finger made
    of nothing shows once in a hundred seconds, and only while everything else runs."""

    def __init__(self, chip):
        self.chip, self.out = chip, open(KEEP, "ab")

    def rows(self, a, b):
        raw, now = self.chip.rows(a, b)
        if self.out.tell() < 200e6:
            self.out.write(struct.pack("dBB", time.time(), a, b) + struct.pack(">%dH" % len(raw), *raw))
        return raw, now


def find(v, first=0, last=ROWS - 1, edge=True, skip=None, floor=0.0):
    """-> (sum, row, col): the 3 x 3 nodes with the largest sum among those whose middle is in rows first..last
    (what is under zero left out), and the finger's place: the weighted middle of the 5 x 5 around them, each node
    counted for what it has over `floor` (the noise). (Of the 5 x 5: the middle of the 3 x 3 alone is drawn toward
    the node in its own middle, and a finger between two rows had two places half a node apart by turns.) edge: the grid's outermost rows and columns count as
    middles too. skip: a place (row, col, ...) whose surroundings do not.
    The largest SUM, not the largest node's: a faint finger's middle node is no larger than the noise's largest
    anywhere, but its nine together are.
    A FINGER IS ROUND: the sum counts for no more than twice what lies outside its strongest column, and outside its
    strongest row. That is nothing off a finger (its middle line holds under half of it) and nearly everything off a
    single line of nodes reading low, which is what the chip's noisy lines look like (a recording of 2026-12-21:
    column 10, node by node, 6 to 13 for seconds, its neighbours quiet), and off one node caught half written."""
    lo, hi = max(0, first - 1), min(ROWS - 1, last + 1)
    p = [x if x > 0 else 0.0 for x in v[lo * COLS : (hi + 1) * COLS]]
    n = len(p)
    h = [p[i] + (p[i - 1] if i % COLS else 0.0) + (p[i + 1] if i % COLS != COLS - 1 else 0.0) for i in range(n)]
    r0, r1 = (first, last) if edge else (max(first, EDGE_ROWS), min(last, ROWS - 1 - EDGE_ROWS))
    c0, c1 = (0, COLS - 1) if edge else (EDGE_COLS, COLS - 1 - EDGE_COLS)
    best = []
    for r in range(r0, r1 + 1):
        k = (r - lo) * COLS
        for c in range(c0, c1 + 1):
            if skip and abs(r - skip[0]) <= 2 and abs(c - skip[1]) <= 2:
                continue
            i = k + c
            best.append((h[i] + (h[i - COLS] if i >= COLS else 0.0) + (h[i + COLS] if i + COLS < n else 0.0), r, c))
    out, at = 0.0, (r0, c0)
    for total, r, c in sorted(best, reverse=True)[:4]:  # (the roundest of the four largest: a noisy line may not hide a finger)
        if total <= out:
            break
        s = 0.0
        rows, cols = {}, {}
        for a in range(max(0, r - 1), min(ROWS, r + 2)):
            for b in range(max(0, c - 1), min(COLS, c + 2)):
                x = max(0.0, v[a * COLS + b])
                s += x
                rows[a], cols[b] = rows.get(a, 0.0) + x, cols.get(b, 0.0) + x
        if s > 0:
            round_ = min(s, 2 * (s - max(rows.values())), 2 * (s - max(cols.values())))
            if round_ > out:
                out, at = round_, (r, c)
    w = wr = wc = 0.0
    for a in range(max(0, at[0] - 2), min(ROWS, at[0] + 3)):
        for b in range(max(0, at[1] - 2), min(COLS, at[1] + 3)):
            x = v[a * COLS + b] - floor
            if x > 0:
                w, wr, wc = w + x, wr + a * x, wc + b * x
    return (out, wr / w, wc / w) if w > 0 else (out, float(at[0]), float(at[1]))


def around(v, row, col):
    """The 3 x 3 sum at that place (what is under zero left out)."""
    r, c = int(round(row)), int(round(col))
    return sum(max(0.0, v[a * COLS + b]) for a in range(max(0, r - 1), min(ROWS, r + 2)) for b in range(max(0, c - 1), min(COLS, c + 2)))


def mm(s):
    """A finger's sum -> its height over the glass, as far as that can be told."""
    t = (math.log(SUM_NEAR) - math.log(max(s, 1.0))) / (math.log(SUM_NEAR) - math.log(SUM_FAR))
    return MM_NEAR + (MM_FAR - MM_NEAR) * min(1.0, max(0.0, t))


class Steady:
    """One number steadied by how fast it moves: feed(x, now) -> the steadied x. unit: how much of it is "one" for
    SPEED_HZ (a node for the place, 10 mm for the height)."""

    def __init__(self, unit=1.0):
        self.unit, self.x, self.speed, self.when = unit, None, 0.0, None

    def feed(self, x, now):
        if self.x is None:
            self.x, self.when = x, now
            return x
        dt = max(1e-4, now - self.when)
        self.when, was = now, self.x
        self.x += part(dt, 1 / (2 * math.pi * (STILL_HZ + SPEED_HZ * abs(self.speed)))) * (x - self.x)
        # its speed: that of the steadied number, not of the readings (theirs is all noise for a faint finger, and
        # would open the filter to it), itself steadied over 1 Hz
        self.speed += part(dt, 0.16) * ((self.x - was) / dt / self.unit - self.speed)
        return self.x


def part(dt, t):
    """How much of a new reading an average over the time t takes, the last one dt ago."""
    return 1.0 - math.exp(-min(dt, 1.0) / t)


class Finger:
    """Rows of raw readings in, as they are read and whenever; a hovering finger out.
    rows(a, raw, now), then look(now) -> None, or (row, col, mm) with row and col in nodes and mm its height."""

    def __init__(self):
        self.base, self.first, self.born = None, [[] for _ in range(N)], None
        self.quick, self.slow, self.far, self.ratio, self.high = [0.0] * N, [0.0] * N, [0.0] * N, [1.0] * N, [0] * N
        self.when, self.column = [None] * ROWS, [1.0] * COLS
        self.last, self.doubt = [None] * ROWS, [()] * ROWS  # each row's last readings, and which of them stood in for one not believed
        self.noise_quick, self.noise_slow, self.noise_far, self.sized, self.sized_for = 3.0, 1.5, 1.0, None, 0
        self.since, self.began, self.shown, self.at = None, None, False, None  # ...at: the place and the height, steadied
        self.home, self.gone, self.touching = None, None, False  # where the finger has stayed: [row, col, since when, it was near]
        self.look_at, self.seen_at = None, None
        self.peek, self.skip = None, None  # since when something not yet a finger is looked at; a place passed over: (row, col, until)

    def rows(self, a, raw, now):
        """Rows a.. as just read: into the averages, and the baseline after them."""
        if self.base is None:  # the baseline to begin with: each node's middle reading of its first eight
            for k, x in enumerate(raw):
                self.first[a * COLS + k].append(x)
            if all(len(node) >= 8 for node in self.first):
                self.base, self.first, self.born = [float(sorted(node)[len(node) // 2]) for node in self.first], None, now
            return
        # (a baseline of eight readings is off by a count or so a node, which the slowest average would show for as
        # long as the baseline takes to follow: while it is young it follows over half its own age)
        t_base = min(T_BASE, max(0.5, (now - self.born) / 2))
        stood = None if self.home is None else now - self.home[2]
        hide = self.look_at and (int(round(self.look_at[0])), int(round(self.look_at[1])))
        for r in range(a, a + len(raw) // COLS):
            dt = 0.05 if self.when[r] is None else now - self.when[r]
            self.when[r] = now
            # The row's readings over their baseline, less what the whole row shares and what each column does
            # (columns()): as factors, since a line's gain moves by a part in some thousands, which is more counts
            # where its readings are larger. With hopping off (a recording of 82 s, nobody near) a row's level
            # moves against its baseline by 0.02 % from frame to frame, as much as a node's own noise, and by 0.07 %
            # in a minute; a column's does not move at all in that time. The row's share is the mean of the middle
            # twelve of its twenty readings: a finger's three or four are among the lowest four and count for nothing.
            # What is being looked at is left out of both (rows 2 either side of it, columns likewise): a faint
            # finger's nodes are not reliably the lowest, and counted in they take a third off it.
            i0, k0 = r * COLS, (r - a) * COLS
            row, was, held = list(raw[k0 : k0 + COLS]), self.last[r], ()
            if was is not None and max(map(abs, map(operator.sub, row, was))) > TORN:
                held = tuple(c for c in range(COLS) if abs(row[c] - was[c]) > TORN and c not in self.doubt[r])
                for c in held:
                    row[c] = was[c]
            self.last[r], self.doubt[r] = row, held
            ratio = [row[c] / self.base[i0 + c] for c in range(COLS)]
            rest = sorted(x for c, x in enumerate(ratio) if not (hide and abs(r - hide[0]) <= 2 and abs(c - hide[1]) <= 2))
            trim = len(rest) // 5
            m = sum(rest[trim : len(rest) - trim]) / (len(rest) - 2 * trim)
            ratio = [x / m for x in ratio]
            q, s, far, over = part(dt, T_QUICK), part(dt, T_SLOW), part(dt, T_FAR), part(dt, T_OVER)
            if stood is None:
                follow = part(dt, t_base if self.look_at is None else max(t_base, T_LOOKED) if now - self.born > 2 * T_BASE else t_base)
            else:
                follow = 0.0 if stood <= (STILL_S if self.touching else HOLD_S if self.home[3] else HOLD_FAINT_S) else part(dt, T_FADE)
            for c in range(COLS):
                i = i0 + c
                self.ratio[i] = ratio[c]
                v = self.base[i] * (1 - ratio[c] / self.column[c])
                self.quick[i] += q * (v - self.quick[i])
                self.slow[i] += s * (v - self.slow[i])
                if FAR:
                    self.far[i] += far * (v - self.far[i])
                d = row[c] - self.base[i]
                # Well over the baseline: by 16 two readings running, or by 8 three running. NEVER ON ONE READING: one
                # in fifty thousand is caught half written and reads 256 too high, and the baseline that took two
                # fifths of that at once left its node a hundred counts "under" it for a minute; two such nodes
                # corner to corner were a faint finger for ten seconds at a time, 8 % of the time with nobody there
                # (found 2026-12-22 by playing back what the chip gave the live reader: KEEP). (Nor by the quick
                # average, which is one reading where a row is read seldom: noise is 8 over several times a second
                # somewhere, and each time left the baseline some counts too high there.)
                self.high[i] = self.high[i] + (2 if d > 16 else 1) if d > 8 else 0
                if self.high[i] >= 3:
                    self.base[i] += over * d
                elif follow:
                    self.base[i] += follow * d

    def columns(self, dt):
        """Every dt: each column's own level, the middle of its nodes' latest readings (the rows of what is being
        looked at left out), taken in slowly: a column's level does not move from frame to frame (rows()), and a
        fresh middle of 31 noisy readings each time would be noise of its own on every node of the column."""
        if self.base is None:
            return
        hide = self.look_at and (int(round(self.look_at[0])), int(round(self.look_at[1])))
        slowly, at_once = part(dt, T_COLUMN), part(dt, 0.15)
        for c in range(COLS):
            rest = sorted(x for r, x in enumerate(self.ratio[c::COLS]) if not (hide and abs(r - hide[0]) <= 2 and abs(c - hide[1]) <= 2))
            d = rest[len(rest) // 2] - self.column[c]
            self.column[c] += (at_once if abs(d) > COLUMN_STEP else slowly) * d

    def look(self, now, band=None):
        """band: the first of the rows that are being read closely just now (only they count then), or None."""
        if self.base is None:
            return None
        first, last, inner = WHERE[band]
        # how large the noise is among these, just now
        size = lambda v: 1.4826 * sorted(abs(v[i]) for i in inner[::2])[len(inner) // 4]
        a = 1.0 if self.sized is None or self.sized_for != band else part(now - self.sized, 0.3)
        self.sized, self.sized_for = now, band
        self.noise_quick += a * (max(0.3, size(self.quick)) - self.noise_quick)
        self.noise_slow += a * (max(0.15, size(self.slow)) - self.noise_slow)
        if FAR:
            self.noise_far += a * (max(0.1, size(self.far)) - self.noise_far)
        s, row, col = find(self.quick, first, last, True, None, self.noise_quick)
        if s < K_EDGE * self.noise_quick:
            s, row, col = find(self.quick, first, last, False, None, self.noise_quick)
        near = s >= K_QUICK * self.noise_quick
        self.touching = max(self.quick[first * COLS : (last + 1) * COLS]) >= (TOUCH_OFF if self.touching else TOUCH_ON)
        on, off = K_ON * self.noise_slow, K_OFF * self.noise_slow
        if not near:
            skip = self.skip if self.skip and now < self.skip[2] else None
            # A slower average still holds a finger that has gone (for a quarter second, for most of a second): what
            # it says counts only while the next quicker one has at least half of it there, give or take its noise.
            s, row, col = find(self.slow, first, last, False, skip, self.noise_slow)
            if around(self.quick, row, col) < 0.5 * s - 3 * self.noise_quick:
                s = 0.0
            if FAR and s < (off if self.shown else on):  # not in the slow average: in the slower one?
                far = find(self.far, first, last, False, skip, self.noise_far)
                if around(self.slow, far[1], far[2]) < 0.5 * far[0] - 3 * self.noise_slow:
                    far = (0.0, far[1], far[2])
                if far[0] >= K_FAR_OFF * self.noise_far or s < off:
                    (s, row, col), on, off = far, K_FAR_ON * self.noise_far, K_FAR_OFF * self.noise_far
        if near or self.shown or s >= off:
            if self.look_at is None or near or self.shown:
                self.peek = now
            self.look_at, self.seen_at = (row, col), now
            if now - self.peek > T_PEEK:  # looked at for long enough, and no finger: the rest of the grid has waited
                self.skip, self.look_at, self.since = (row, col, now + T_SKIP), None, None
        elif self.seen_at is None or now - self.seen_at > T_LOST:
            self.look_at = None
        if not near and s < (off if self.shown else on):
            self.since, self.shown = None, False
        elif not self.shown:
            if self.since is None or (not near and (abs(row - self.began[0]) > 2 or abs(col - self.began[1]) > 2)):
                self.since, self.began = now, (row, col)  # (noise is over the level here and there by turns: a finger stays)
            self.shown = now - self.since >= (T_NEAR if near else T_FAINT)
        # where it has stayed, and since when: the baseline's clock (rows())
        if not self.shown:
            if self.gone is None:
                self.gone = now
            elif now - self.gone > 1.0:
                self.home = None  # (not at the first flicker: a thing at the level's edge would begin anew each time)
        else:
            self.gone = None
            if self.home is None or abs(row - self.home[0]) > 2 or abs(col - self.home[1]) > 2:
                self.home = [row, col, now, False]
            self.home[3] = self.home[3] or s >= SUM_CLOSE
        if not self.shown:
            self.at = None
            return None
        if self.at is None:
            self.at = (Steady(), Steady(), Steady(10.0))
        return self.at[0].feed(row, now), self.at[1].feed(col, now), self.at[2].feed(mm(s), now)


def run(chip, say, alive=lambda: True, finger=None, ahead=False):
    """Read and say, for as long as alive(): the whole grid chunk by chunk, looked at once it has all been read; and
    once there is something to look at, the rows around it three times for every chunk of the rest.
    ahead: the next read is on the bus while this one is summed, in a thread of its own. (Measured on the tablet,
    2026-12-22: a read takes the bus 9 ms, the sums took its processor as long again, since a loop that waits for
    the bus half the time leaves the processor at its slowest, 480 MHz: 12 whole grids a second where the bus alone
    gives 31.) What to read next is settled one read early either way, so the check, which does without the thread
    (its chip has no time of its own), takes the same turns."""
    finger = finger or Finger()
    pool = ThreadPoolExecutor(1) if ahead else None
    if ahead:
        sys.setswitchinterval(0.0005)  # (the reading thread is let in within half a millisecond of its read being done, not five)
    turn, chunk, said, last, sized, coming = 0, 0, None, None, None, None
    try:
        while alive():
            place, band = finger.look_at, None
            if place is not None:
                band = max(0, min(ROWS - 2 * BAND - 1, int(round(place[0])) - BAND))
            if band is not None and turn % 4 != 3:
                a, b = band, band + 2 * BAND
            else:
                a, b = CHUNKS[chunk]
                chunk = (chunk + 1) % len(CHUNKS)
            turn += 1
            was, coming = coming, (a, band, pool.submit(chip.rows, a, b).result if pool else functools.partial(chip.rows, a, b))
            if was is None:
                continue
            a, band, get = was
            raw, now = get()
            finger.rows(a, raw, now)
            if sized is None or now - sized >= 0.1:
                finger.columns(0.1 if sized is None else now - sized)
                sized = now
            if a != (CHUNKS[-1][0] if band is None else band):
                continue  # (nobody there: looked at once the whole grid is in, not after each quarter; something there: a chunk of the rest, read to keep it alive)
            at = finger.look(now, band)
            line = "%.4f %.4f %.1f 0" % ((at[1] + 0.5) / COLS, (at[0] + 0.5) / ROWS, at[2]) if at else "away"
            if line != last or (line == "away" and now - said >= 1):  # (`away` again every second: a reader that has gone is noticed)
                say(line)
                said, last = now, line
    finally:
        if pool:
            pool.shutdown()
    return finger


def main():
    if os.geteuid():
        sys.exit("This reads the touch chip's bus: root (tablet_view.py starts it through sudo -n).")
    for s in (signal.SIGHUP, signal.SIGTERM, signal.SIGINT):
        signal.signal(s, lambda *a: sys.exit(0))
    chip = Chip()
    # Its own word for what it is, BEFORE anything is written to it: every sum here was measured on a GT9271 (31 x 20
    # nodes, where its readings are, what a finger does to them), and another PC's Goodix chip has the same ACPI name.
    if read(chip.fd, 0x8140, 4) != b"9271":
        sys.exit("The touch chip here is not a GT9271: this reads no other (tablet_view.py goes on without it: a finger on the glass only).")
    back(chip.fd)  # normal mode, the kernel's driver on it: as this wants it, whatever was left
    if "--back" in sys.argv:
        return
    if read(chip.fd, 0x807D, 1)[0] & 0x80:
        sys.exit("The chip's frequency hopping is on: a row read beside its scan is not a finished reading then, and this would see fingers everywhere. `sudo python3 tablet_gain.py gain` turns it off.")
    run(Kept(chip) if os.path.exists(KEEP) else chip, lambda line: print(line, flush=True), ahead=True)


class Made:
    """A chip made of software, for the check: scans every `period` s, rewrites its rows in groups of four from the
    outside in as the real one does, and a read takes the bus's time. frame(t) -> the 620 readings of a scan at t."""

    def __init__(self, frame, period=0.0129):
        self.frame, self.period, self.t, self.scan = frame, period, 0.0, 0
        self.now = self.next = list(frame(0.0))

    def rows(self, a, b):
        out = []
        for r in range(a, b + 1):
            self.t += 0.00105
            k = int(self.t / self.period)
            if k != self.scan:  # a new scan has begun: what the last one read is all in, this one's comes in as it goes
                self.scan, self.now = k, self.next
                self.next = list(self.frame(k * self.period))
            done = self.t - k * self.period >= 0.003 + 0.0034 * min(min(r, ROWS - 1 - r) // 4, 3)
            out += (self.next if done else self.now)[r * COLS : r * COLS + COLS]
        self.t += 0.0003
        return out, self.t


def check():
    import random

    random.seed(3)
    level = [7000.0 + 90 * r + 15 * c for r in range(ROWS) for c in range(COLS)]
    noise = lambda: [int(x + random.gauss(0, 2.9)) for x in level]

    def over(row, col, depth, frame):  # a finger: a dent two nodes wide
        return [x - depth * math.exp(-((i // COLS - row) ** 2 + (i % COLS - col) ** 2) / 2) for i, x in enumerate(frame)]

    def play(frame, seconds, chip, finger):
        """The made chip showing frame(t) for so long -> what was said, with its times."""
        chip.frame, end, said = frame, chip.t + seconds, []
        run(chip, lambda line: said.append((chip.t, line)), lambda: chip.t < end, finger)
        return said

    places = lambda said: [tuple(float(x) for x in line.split()[:3]) for t, line in said if line != "away"]
    # nobody there, at the slow scan and the fast: nothing, for a minute each
    slow, f2 = Made(lambda t: noise(), 0.0408), Finger()
    assert not places(play(lambda t: noise(), 60, slow, f2)), "a finger where there is none, at the slow scan"
    chip, f = Made(lambda t: noise()), Finger()
    assert not places(play(lambda t: noise(), 60, chip, f)), "a finger where there is none"
    # a finger near the glass: there within a tenth of a second, at its place, and followed at the chip's own rate
    start = chip.t
    said = play(lambda t: over(12.3, 7.6, 60, noise()), 1.0, chip, f)
    p = places(said)
    assert p and said[0][0] - start < 0.1 and abs(p[-1][0] - (7.6 + 0.5) / COLS) < 0.02 and abs(p[-1][1] - (12.3 + 0.5) / ROWS) < 0.012, (said[:2], p[-1:])
    assert len(p) > 25, len(p)  # (a line a look that changed anything: followed in its band, not at the whole grid's pace)
    near = p[-1][2]
    assert play(lambda t: noise(), 1.5, chip, f)[-1][1] == "away"
    # a faint one, a dent of 6 where the noise is 2.9 a node: seen after the quarter second, and read as far
    start = chip.t
    said = play(lambda t: over(20, 9, 6.0, noise()), 3.0, chip, f)
    p = places(said)
    first = next((t for t, line in said if line != "away"), None)
    assert p and 0.2 < first - start < 2.0 and abs(p[-1][0] - 9.5 / COLS) < 0.06 and abs(p[-1][1] - 20.5 / ROWS) < 0.04 and p[-1][2] > near + 8, (first, start, p[-1:], near)
    # what only hovers IN ONE PLACE does not stay: a near finger is held three seconds and gone a few later, a faint
    # one ten; one that moves about stays
    play(lambda t: noise(), 1.0, chip, f)
    start = chip.t
    said = play(lambda t: over(15, 9, 60, noise()), 12.0, chip, f)
    assert [line != "away" for t, line in said if t - start < HOLD_S][-1] and said[-1][1] == "away", said[-1]
    play(lambda t: noise(), 2.0, chip, f)
    start = chip.t
    said = play(lambda t: over(8, 12, 7.0, noise()), 22.0, chip, f)
    there = [t - start for t, line in said if line != "away"]
    assert there and there[0] < 1.5 and HOLD_FAINT_S - 1 < there[-1] < HOLD_FAINT_S + 9 and said[-1][1] == "away", (there[:1], there[-1:], said[-1])
    play(lambda t: noise(), 2.0, chip, f)
    start = chip.t
    said = play(lambda t: over(15 + 8 * math.sin(t), 9 + 5 * math.cos(t), 60, noise()), 15.0, chip, f)
    assert said[-1][1] != "away" and sum(1 for t, line in said if line == "away") <= 1, [x for x in said if x[1] == "away"][:3]
    play(lambda t: noise(), 3.0, chip, f)

    def drift(t):  # whole rows and a column drifting, a row's even columns apart, one column's nodes low, a node caught half written
        frame = noise()
        for i in range(N):
            r, c = divmod(i, COLS)
            frame[i] *= (1.006 if r >= 28 else 1.0) * (0.997 if c == 13 else 1.0) * (1.002 if r == 19 and c % 2 == 0 else 1.0)
            frame[i] -= 12 if c == 10 and r in (16, 18, 19, 27) else 0
        if random.random() < 0.005:  # (one every few seconds: the real chip's was one in 30,000 to 200,000 readings)
            frame[random.randrange(N)] -= 256
        return frame

    said = play(drift, 20.0, chip, f)
    assert not places(said), ("drift taken for a finger", places(said)[:3])

    class Torn:  # the made chip, two of its readings caught half written and 256 too HIGH: nodes corner to corner, some seconds apart
        left = {(12, 8): 30, (13, 9): 130}  # node: which read of its row from here

        def rows(self, a, b):
            raw, now = chip.rows(a, b)
            for (r, c), n in list(self.left.items()):
                if a <= r <= b:
                    raw[(r - a) * COLS + c] += 256 if n == 0 else 0
                    self.left[(r, c)] = n - 1
            return raw, now

    chip.frame, end, said = (lambda t: noise()), chip.t + 20, []
    run(Torn(), lambda line: said.append(line), lambda: chip.t < end, f)
    assert Torn.left[(13, 9)] < 0 and all(line == "away" for line in said), "readings caught half written taken for a finger"
    # the outermost rows: what would be a near finger elsewhere is nobody there, a deep one is
    assert not places(play(lambda t: over(29, 17, 20, noise()), 3.0, chip, f))
    assert places(play(lambda t: over(29, 17, 120, noise()), 1.0, chip, f))
    assert MM_NEAR == mm(5000) < mm(200) < mm(40) < mm(10) == MM_FAR and MM_NEAR > 2 + 3
    still = Steady()
    quiet = [still.feed(5 + random.gauss(0, 0.2), 0.013 * k) for k in range(400)]
    jump = [still.feed(9.0, 0.013 * (400 + k)) for k in range(20)]
    assert max(quiet[200:]) - min(quiet[200:]) < 0.35 and jump[-1] > 8.6, (max(quiet[200:]) - min(quiet[200:]), jump[-1])  # at rest a fifth of the tremble; a jump followed within a quarter second
    try:
        write(None, 0x8053, 20)
    except AssertionError:
        print("ok    against a chip made of software: nobody is nobody for a minute at either scan; a near finger is there in a tenth of a second and followed at the chip's rate; a faint one after a quarter second, read as far; what only hovers fades; drift, a noisy line and readings caught half written are no finger; and no setting of the chip can be written")
    else:
        raise SystemExit("a setting of the chip could be written")


if __name__ == "__main__":
    check() if "--check" in sys.argv else main()
