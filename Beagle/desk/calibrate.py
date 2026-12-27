#!/usr/bin/env python3
"""Calibrate: where the magnet probe is on the picture, measured (Settings: Magnets, Calibrate).

It draws a cross and waits for the probe to rest on it: first three times over the two rows
of sensors, where the fit is at its best, to read the magnet's STRENGTH with nothing held
(their median is then held: Hubba, "fit strength=S"); then nine times over the picture, six
over the sensors and three down the middle, each fitted with that one strength, as the
probe is fitted ever after. (The height the fit gives goes with the strength it is given:
on 2026-12-12 a run that read its first three crosses before the strength was held had them
at 16, 10 and 10 mm with strengths of 34,523, 8,933 and 7,235, and the rest at 11 to 14 mm
with 14,200.) None is nearer the picture's left and right edges: outside the rows every
sensor is on one side of the magnet and the fit wanders by millimetres.

It counts START_S down before the first cross (the probe that tapped "Calibrate" is still on
the glass there).

WHAT IT SHOWS WHILE IT RUNS, so nobody finds out at the end: under the words, what the fit
reads now (its height over the sensors, how steady it is), and why that is not being taken
if it is not ("too high": the probe is not on the glass; "not steady"; "no reading here").
A line fills as a hold is taken. From the third cross on it says how many are kept and how
far the worst of them lies from where the map puts it.

WHAT IT KEEPS, AND WHEN: from the third cross on, after every cross, the map, the glass
and the strength solved from the crosses so far are written to ~/.guyghtos (probe_map,
probe_plane, probe_strength), and deskd.py hands them to Hubba at once: the probe's light
comes on where the probe is, and each further cross makes it better. So it can be left at
any time and what was measured stays: Escape or q, the Light skin's back arrow, or the
probe taken away for AWAY_S. A cross that cannot be read in SKIP_S is passed over.

From the crosses it solves, by least squares:
    the map     pixel x = a x + b y + c, pixel y = d x + e y + f     (probe_map: a,b,c,d,e,f)
    the glass   its z over the sensors = z0 + zx x + zy y            (probe_plane: z0,zx,zy)
with the strength held at the first three crosses' median: one magnet, one strength, at
every place.

A hold is HOLD_S of fits that are on the glass (their z under Z_MAX), steady (no axis
scattered by more than SD_MAX) and not on their way (the two halves' places within STILL_MM),
at least APART_MM from the last hold; what is kept is their median. A hold that the others
show to be wrong (with five or more kept, more than MAX_OFF_PX from where their map puts
it) is dropped and its cross asked for once more at the end. Every reading it looks at
goes into $HUBBA_RUN/calibrate.log, with why it was not taken. One runs at a time.

THE SECOND STEP, THE GLASS (after the crosses by itself; alone as `calibrate.py --glass`, Settings: Magnets, Trace
glass). The nine rests make a smooth bowl of the glass, and the fit's height is not one: it reads low over each row of
sensors and high between and beyond them, by millimetres, and a touch is the tip under 2 mm (2026-12-13: nine of Kevin's
58 landings made no press). So the tip is slid over ALL of the glass, pressing as for a tap, and at a grid of points
GRID the middle of what the fit read there over the rests' surface is kept: probe_grid, which Hubba adds to its surface
(../fit.cpp, "The glass, dense"). The screen shows the grid's points, faint, and each turns green when it is read; the
corner's arrow does nothing meanwhile (the tip goes over it too). The probe lifted away for LIFT_S ends it. A reading
counts with the tip on the glass: its height not on its way (RISE_MM_S), and near the glass. Near, at first, is
within NEAR_MM of the rests' surface; the grid made of those readings is then made again from the readings within
AGAIN_MM of the glass as THAT has it, until no reading changes sides (at the picture's left and right edges, beyond
the rows, the glass reads up to 5 mm over the rests' surface, and the first band alone cut the highest readings off:
Kevin's first slide had its corners 2 mm low). Points nobody read are filled from their neighbours. Every reading
goes into ~/hubba-calibrate-slide.log, and `calibrate.py --again` makes the grid again from that log, by the rules
as they then are, with no new slide.

    python3 calibrate.py --check     the solving, the holds and the grid, without an X server
"""
import fcntl, math, os, shutil, statistics, subprocess, sys, time

HERE = os.path.dirname(os.path.abspath(__file__))
RUN = os.environ.get("HUBBA_RUN", "/run/hubba")
FILE = os.environ.get("DESK_SETTINGS") or os.path.expanduser("~/.guyghtos")
W, H, PITCH = 135, 160, 1.25
# The sensors lie in two rows down the picture, 39 pixels either side of its middle column (../tmag_pins.h: y = +-48 mm);
# these crosses are 36 either side, a little inside the rows
STRENGTH_AT = [(31, 50), (103, 80), (31, 110)]  # over the sensors: where the strength is read first
# The nine, the middle of the picture early: a calibration left after six has the four corners, the middle and one more
# of the middle line, so the glass's map knows the middle, where the fit reads the height 2 mm higher than over the
# rows. (2026-12-12: the six over the rows came first, Kevin left after six, and the map had nothing between the rows.)
# The first three are not on one line: they are a map already.
TARGETS = [(31, 25), (103, 135), (103, 25), (67, 80), (31, 135), (67, 25), (67, 135), (31, 80), (103, 80)]
HOLD_S, HOLD_FITS = 1.2, 16  # a hold: this long, with this many fits at the least (twenty-five readings a second are looked at; some may be missing)
Z_MAX, SD_MAX, STILL_MM, APART_MM = 22.0, 2.5, 3.0, 25.0  # on the glass (it rests 9 to 15 mm over the sensors); steady; not on its way; moved on from the last
START_S = 3  # before the first cross: the probe is still where it tapped "Calibrate"
SKIP_S, AWAY_S = 15.0, 8.0  # a cross not read in this long is passed over; the probe away this long (after a cross was read) ends it
GIVE_UP_S = 60.0  # a cross is passed over after this long whatever is being read (a probe left lying on the glass is "still at the last cross" for ever)
MAX_OFF_PX = 8.0  # a hold further than this from where the others' map puts it is dropped
STALE_S = 0.3  # the `magnet` file older than this: Hubba is not writing it
# The second step, the glass (the notes above)
GRID = (21, 19, -100.0, -90.0, 10.0)  # its points: how many along the fit's x and its y, where the first is, how far apart (mm; the panel is 200 by 169)
NEAR_MM = 4.5  # the tip is on the glass within this of where the rests have it (resting, it has read from 2.6 under to 4.1 over); further off it is in the air
AGAIN_MM = 3.0  # ...and, once there is a grid, within this of the glass as the grid has it (a resting tip's readings lie 0.6 mm rms about it; a lift is beyond)
RISE_MM_S = 40.0  # ...and its height is not on its way: slower than this (slid fast across a row of sensors it changes by 20 a second, landing by 50 to 200)
POINT_FITS = 3  # the readings a point needs before it counts (sixty lines a second: the tip may cross a point's 10 mm at 200 mm a second)
GRID_MOST_MM = 6.0  # no point is more than this over or under the rests' surface (as Hubba holds it)
ENOUGH = 0.3  # of the picture's points read: with fewer nothing is kept
LIFT_S, WAIT_S, SLIDE_S = 3.0, 30.0, 240.0  # the probe away this long ends the slide; this long with nothing read yet; and this long whatever is being read


def solve3(points, values):
    """Least squares of value ~ a x + b y + c over points (x, y) -> (a, b, c)."""
    m = [[0.0] * 4 for _ in range(3)]  # the normal equations, with their right side
    for (x, y), v in zip(points, values):
        row = (x, y, 1.0)
        for i in range(3):
            for j in range(3):
                m[i][j] += row[i] * row[j]
            m[i][3] += row[i] * v
    for i in range(3):  # Gauss-Jordan, the largest pivot first
        p = max(range(i, 3), key=lambda r: abs(m[r][i]))
        if abs(m[p][i]) < 1e-9:
            raise ValueError("the holds lie on one line")
        m[i], m[p] = m[p], m[i]
        for r in range(3):
            if r != i:
                f = m[r][i] / m[i][i]
                m[r] = [a - f * b for a, b in zip(m[r], m[i])]
    return tuple(m[i][3] / m[i][i] for i in range(3))


def solve(holds, strengths):
    """holds: [(cross x, cross y, x, y, z)], the fit's x, y, z in mm at each cross of the picture.
    -> the map (six numbers), the plane (three), the strength, and how good: each cross's
    distance from where the map puts it (pixels), each hold's from the plane (mm), the
    strengths' spread over their median."""
    at = [(x, y) for _, _, x, y, _ in holds]
    ax, ay = solve3(at, [h[0] for h in holds]), solve3(at, [h[1] for h in holds])
    plane = solve3(at, [h[4] for h in holds])
    off_px = [math.hypot(ax[0] * x + ax[1] * y + ax[2] - tx, ay[0] * x + ay[1] * y + ay[2] - ty) for tx, ty, x, y, _ in holds]
    off_mm = [abs(plane[0] * x + plane[1] * y + plane[2] - z) for _, _, x, y, z in holds]
    strength = statistics.median(strengths) if strengths else 0.0
    return dict(map=ax + ay, plane=(plane[2], plane[0], plane[1]), strength=strength, taps=tuple(v for _, _, x, y, z in holds for v in (x, y, z)), off_px=off_px, off_mm=off_mm, spread=(max(strengths) - min(strengths)) / strength if strength else 0.0)


def sane(r):
    """The map is a picture of this panel: 0.8 pixels a millimetre, give or take a quarter."""
    a, b, _, d, e, _ = r["map"]
    return 0.6 < math.sqrt(abs(a * e - b * d)) < 1.0


def held(samples, now):
    """samples: [(time, x, y, z, strength)] of fits that held. -> (how far the hold has got, 0
    to 1; the median (x, y, z, strength) of the last HOLD_S once the hold is whole, else None;
    why it is not being taken, in words for the screen, or "")."""
    last = [s for s in samples if now - s[0] <= HOLD_S]
    if len(last) < 4:
        return 0.0, None, ""
    middle = [[statistics.median(s[i] for s in part) for i in (1, 2, 3, 4)] for part in (last[: len(last) // 2], last[len(last) // 2:], last)]
    scatter = max(statistics.pstdev([s[i] for s in last]) for i in (1, 2, 3))
    if middle[2][2] > Z_MAX:
        return 0.0, None, "too high: z %.0f mm" % middle[2][2]
    if scatter > SD_MAX or math.dist(middle[0][:2], middle[1][:2]) > STILL_MM:
        return 0.0, None, "not steady: +-%.0f mm" % max(scatter, math.dist(middle[0][:2], middle[1][:2]) / 2)
    got = min(len(last) / HOLD_FITS, (last[-1][0] - last[0][0]) / (0.85 * HOLD_S))
    return min(got, 1.0), tuple(middle[2]) if got >= 1 else None, ""


def best(holds):
    """holds: [(cross x, cross y, x, y, z, strength or None)] -> (the holds kept, what solve()
    makes of them or None if they are too few or lie on one line, the crosses of the holds
    dropped). With five or more, the one furthest from where the map puts it goes, while it
    is more than MAX_OFF_PX off."""
    kept, dropped = list(holds), []
    while True:
        try:
            r = solve([h[:5] for h in kept], [h[5] for h in kept if h[5]]) if len(kept) >= 3 else None
        except ValueError:
            r = None
        if not r or len(kept) < 5 or max(r["off_px"]) <= MAX_OFF_PX:
            return kept, r, dropped
        dropped.append(kept.pop(r["off_px"].index(max(r["off_px"])))[:2])


def magnet():
    """Hubba's `magnet` file -> (x, y, z, strength, error) if the fit holds now, else None."""
    try:
        if time.time() - os.stat(RUN + "/magnet").st_mtime > STALE_S:
            return None
        w = open(RUN + "/magnet").read().split()
        return (float(w[0]), float(w[1]), float(w[2]), float(w[11]), float(w[4])) if len(w) >= 12 and w[3] == "1" else None
    except (OSError, ValueError):
        return None


def say(lines):  # to Hubba: the `say` file, written whole; never over a line it has not read yet
    for _ in range(20):
        if not os.path.exists(RUN + "/say"):
            break
        time.sleep(0.02)
    with open(RUN + "/say.new", "w") as f:
        f.write(lines + "\n")
    os.replace(RUN + "/say.new", RUN + "/say")


def turned():
    """Whether the picture is shown the other way up than the settings are kept for. Auto rotate turns the picture live
    (deskd.py writes the top it shows into the `desk` file, the second word), and deskd.py then turns the file's map
    half round for Hubba: the file's map is always the one for the top the desktop BEGAN with (DESK_TOP, Settings'
    Rotation). So a map measured on a turned picture is kept turned back, and the file's map is turned before a place
    on the picture is taken from it (other_way). Kevin, 2026-12-26, after calibrating with the device stood the other
    way up: "the probe is flipped, make sure the probe always follows the panel rotation": this program had written
    the map as measured, deskd.py turned it once more, and the light was mirrored through the picture's middle at
    either top. No `desk` file (a check, or Hubba's patterns): not turned.
    ponytail: looked at when the map is written; a picture that turns in the middle of a run mixes crosses of both
    tops and the run is to be done again. Each cross's top kept with its hold, if that ever happens."""
    try:
        shown = open(RUN + "/desk").read().split()[1]
    except (OSError, IndexError):
        return False
    return shown in ("left", "right") and shown != os.environ.get("DESK_TOP", "left")


def other_way(place):  # a map's six numbers for the picture turned half round: every pixel through its middle (probe.py's half_turn)
    a, b, c, d, e, f = place
    return (-a, -b, W - 1 - c, -d, -e, H - 1 - f)


kept_before = []  # (not empty: this run has put the calibration of before aside already)
OURS = ("probe_map", "probe_plane", "probe_taps", "probe_strength", "probe_grid")


def keep(r):
    """The calibration so far into the settings: deskd.py hands it to Hubba as soon as the file changes. The first
    time in a run, the calibration that was there is put beside the file (.before-calibrate): three loose crosses
    make a map as readily as three good ones, and there was no way back to the one before.
    r: what solve() made of the crosses (the grid of before goes: it was over the rests of before), or {"grid": numbers}."""
    if "grid" in r:
        new, gone = {"probe_grid": (*GRID[:2], *GRID[2:], *(round(v, 2) for v in r["grid"]))}, ()
    else:
        new, gone = {"probe_map": other_way(r["map"]) if turned() else r["map"], "probe_plane": r["plane"], "probe_taps": r["taps"], **({"probe_strength": (round(r["strength"]),)} if r["strength"] else {})}, ("probe_grid",)
    try:
        old = open(FILE).readlines()
    except OSError:
        old = []
    lines = [line for line in old if line.partition("=")[0] not in new and line.partition("=")[0] not in gone]
    if not kept_before:
        kept_before.append(True)
        before = [line for line in old if line.partition("=")[0] in OURS]
        if before:
            try:
                with open(FILE + ".before-calibrate", "w") as f:
                    f.writelines(before)
            except OSError:
                pass
    with open(FILE + ".new", "w") as f:  # (onto the card before it takes the old file's place: the plug pulled now leaves one or the other)
        f.writelines(lines + ["%s=%s\n" % (name, ",".join("%.5g" % v for v in values)) for name, values in new.items()])
        f.flush()
        os.fsync(f.fileno())
    os.replace(FILE + ".new", FILE)


def steady(line, last):
    """line: the `magnet` file's fifteen numbers as it stands and, sixteenth, when it was written; last: (when, z) of
    the line before, or None. -> whether the fit holds in it and the point's height is not on its way down or up."""
    if not line or len(line) < 16 or line[3] != 1 or last is None:
        return False
    when, z = last
    return 0 < line[15] - when < 0.1 and abs(line[2] - z) / (line[15] - when) < RISE_MM_S


def more(grid, x, y):
    """What the grid (its numbers, row by row) adds to the rests' surface at x, y: the four points around by their
    nearness, the grid's edge beyond it. As Hubba has it (../fit.cpp: glass_more)."""
    nx, ny, x0, y0, step = GRID
    fx, fy = min(max((x - x0) / step, 0.0), nx - 1.001), min(max((y - y0) / step, 0.0), ny - 1.001)
    ix, iy = int(fx), int(fy)
    ax, ay = fx - ix, fy - iy
    return (1 - ay) * ((1 - ax) * grid[iy * nx + ix] + ax * grid[iy * nx + ix + 1]) + ay * ((1 - ax) * grid[(iy + 1) * nx + ix] + ax * grid[(iy + 1) * nx + ix + 1])


def grid_once(samples):
    """samples: [(x, y, over)] with the tip on the glass: where the point is (mm), and how far over the rests' surface
    the fit had it. -> (the grid's numbers, row by row, every point filled; the points that were read, {(ix, iy)});
    (None, set()) if none was. A point is the middle of the readings nearest it; one nobody read is the mean of its
    neighbours, ring by ring outwards."""
    nx, ny, x0, y0, step = GRID
    at = {}
    for x, y, over in samples:
        ix, iy = math.floor((x - x0) / step + 0.5), math.floor((y - y0) / step + 0.5)
        if 0 <= ix < nx and 0 <= iy < ny:
            at.setdefault((ix, iy), []).append(over)
    read = {point: min(max(statistics.median(v), -GRID_MOST_MM), GRID_MOST_MM) for point, v in at.items() if len(v) >= POINT_FITS}
    if not read:
        return None, set()
    filled = dict(read)
    while len(filled) < nx * ny:
        more_points = {}
        for iy in range(ny):
            for ix in range(nx):
                if (ix, iy) not in filled:
                    near = [filled[q] for q in ((ix + dx, iy + dy) for dx in (-1, 0, 1) for dy in (-1, 0, 1)) if q in filled]
                    if near:
                        more_points[ix, iy] = sum(near) / len(near)
        filled.update(more_points)
    return [filled[ix, iy] for iy in range(ny) for ix in range(nx)], set(read)


def grid_of(lines):
    """lines: [(x, y, over)] of every steady reading of a slide. -> as grid_once(), of those of them with the tip on the
    glass: within NEAR_MM of the rests' surface the first time, then within AGAIN_MM of the glass as the grid of the time
    before has it, until none changes sides (six times at the most)."""
    grid, read, taken = None, set(), None
    for _ in range(6):
        near = [abs(over - (more(grid, x, y) if grid else 0.0)) <= (AGAIN_MM if grid else NEAR_MM) for x, y, over in lines]
        if near == taken:
            break
        taken = near
        new, points = grid_once([line for line, is_near in zip(lines, near) if is_near])
        if new is None:
            break
        grid, read = new, points
    return grid, read


def again():
    """The grid made again from the last slide's log, by the rules as they are now (no X server, no probe)."""
    try:
        rows = [[float(v) for v in line.split()] for line in open(os.path.expanduser("~/hubba-calibrate-slide.log")) if len(line.split()) == 17]
    except (OSError, ValueError):
        rows = []
    lines, last = [], None
    for w in rows:  # (when, the fifteen numbers, whether it counted then)
        line = w[1:16] + [w[0]]
        if steady(line, last):
            lines.append((line[0], line[1], line[14]))
        last = (line[15], line[2]) if line[3] == 1 else None
    grid, read = grid_of(lines)
    if not grid or len(read) < 100:
        return print("calibrate.py --again: %d readings, %d points: too little, nothing kept" % (len(lines), len(read)))
    keep({"grid": grid})
    print("calibrate.py --again: %d steady readings of %d lines, %d points read; the glass is off the rests' by %+.2f to %+.2f mm; kept (the one before is in %s.before-calibrate)" % (len(lines), len(rows), len(read), min(grid), max(grid), FILE))


def main(only_glass=False):
    from Xlib import X, XK, Xatom, display
    lock = open(RUN + "/calibrate.lock", "w")  # (held until this program ends, however it ends)
    try:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BlockingIOError:
        return  # one is running: a second tap on "Calibrate" started this one
    d = display.Display()
    screen = d.screen()
    win = screen.root.create_window(0, 0, W, H, 0, screen.root_depth, X.InputOutput, X.CopyFromParent, background_pixel=0, override_redirect=True,
                                    event_mask=X.ExposureMask | X.KeyPressMask | X.ButtonPressMask)
    win.set_wm_name("Calibrate")
    font = d.open_font(next(n for n in ("-adobe-helvetica-medium-r-normal--11-*-*-*-p-*-iso8859-1", "6x10") if d.list_fonts(n, 1)))
    gc = win.create_gc(font=font, graphics_exposures=False)
    win.map()
    win.set_input_focus(X.RevertToParent, X.CurrentTime)
    log = open(RUN + "/calibrate.log", "w")  # (the last run's only: it is 25 lines a second into a folder that is the board's memory)
    print("BEGUN", time.strftime("%H:%M:%S"), file=log, flush=True)
    shown = [None]

    def draw(lines, cross=None, colour=0xFFFFFF, got=0.0, bar_after=2):
        if shown[0] == (lines, cross, colour, round(got * 20)):
            return  # (as it is: nothing is drawn again, and nothing flickers)
        shown[0] = (lines, cross, colour, round(got * 20))
        win.clear_area()
        if cross:
            x, y = cross
            gc.change(foreground=colour)
            win.poly_segment(gc, [(x - 9, y, x - 3, y), (x + 3, y, x + 9, y), (x, y - 9, x, y - 3), (x, y + 3, x, y + 9)])
            win.poly_point(gc, X.CoordModeOrigin, [(x, y)])
        gc.change(foreground=0xFFFFFF)
        top = H - 12 * len(lines) + 4 if cross and cross[1] < 90 else 12  # the words keep clear of the cross
        for n, line in enumerate(lines):
            win.draw_text(gc, 3, top + 12 * n, line.encode("latin-1", "replace"))
        if got > 0:  # how far the hold has got: a line under the words about it
            win.fill_rectangle(gc, 3, top + 12 * bar_after + 2, round(got * (W - 6)), 2)
        d.flush()

    def keys():  # True when Escape or q was pressed (the probe's own presses, the pointer's, are nothing here)
        out = False
        while d.pending_events():
            e = d.next_event()
            out |= e.type == X.KeyPress and d.keycode_to_keysym(e.detail, 0) in (XK.XK_Escape, XK.XK_q)
            if e.type == X.Expose:
                shown[0] = None
        return out

    def wait(seconds):
        end = time.monotonic() + seconds
        while time.monotonic() < end:
            if keys():
                raise KeyboardInterrupt
            time.sleep(0.04)

    def crosses():  # the first step -> whether it was gone through to its end and a map kept
        left = []  # (not empty: Escape, or the probe taken away, ended it early)
        rests = []  # every hold taken: "cross x, cross y, from, to (seconds, the clock of tmag.log's rows), the fit's x y z strength there"
        holds, state = [], [""]  # what is kept: [(cross x, cross y, x, y, z, strength or None)]; the last line of the screen: how the calibration stands

        def hold(cross, n, last):  # the probe at rest on this cross -> the median (x, y, z, strength) of the hold; None if it was passed over; raises StopIteration if the probe has gone
            samples, began, read_at = [], time.monotonic(), time.monotonic()
            words = ["Rest the probe on", "the cross  %d of %d" % (n, len(STRENGTH_AT) + len(TARGETS))]
            while True:
                if keys():
                    raise KeyboardInterrupt
                now, m = time.monotonic(), magnet()
                samples = [s for s in samples if now - s[0] <= HOLD_S] + ([(now, *m[:4])] if m else [])
                got, middle, why = held(samples, now)
                if not why and samples and last is not None and math.dist(samples[-1][1:3], last[:2]) < APART_MM:
                    got, middle, why = 0.0, None, "still at the last cross"
                if m:
                    read_at = now
                print(*cross, "%.2f" % (now - began), *(("%.2f %.2f %.2f %.0f %.1f" % m).split() if m else ["-"] * 5), "%.2f" % got, why or "-", file=log, flush=True)
                if middle:
                    draw(words + ["got it", state[0]], cross, 0x00FF00, 1.0)
                    rests.append("%d %d %.3f %.3f %.2f %.2f %.2f %.0f" % (*cross, samples[0][0], now, *middle))  # (the times are tmag.log's: the same clock)
                    return middle
                if holds and now - read_at > AWAY_S:
                    raise StopIteration
                if now - began > GIVE_UP_S or (now - began > SKIP_S and now - read_at > 2):
                    draw(words + ["not read: passed over", state[0]], cross, 0xFF0000)
                    wait(1.0)
                    return None
                reading = "z %.0f mm, strength %.0f" % (m[2], m[3]) if m else "no reading here" if now - read_at > 1 else ""
                draw(words + [why or ("hold still..." if got else reading), state[0]], cross, got=got)
                time.sleep(0.04)

        try:
            for left in range(START_S, 0, -1):  # the probe is on the glass where "Calibrate" was tapped: time to take it off
                draw(["Calibrate", "", "Lift the probe.", "The first cross in %d" % left])
                wait(1)
            # the strength free; the light off until there is a map to put it by; and every sensor's own readings kept from here
            # on (Hubba's tmag.log, five minutes at the most): the probe at rest on known crosses is what a better fit, or
            # better places for the sensors, can be tried against afterwards, away from the board
            say("fit strength=0\nfit glow on=off\nfit log 30000")
            last, strengths, n = None, [], 0
            for cross in STRENGTH_AT:  # the strength, read where the fit is best, with nothing held
                say("fit learn")  # each place measures the magnet for itself
                n += 1
                got = hold(cross, n, last)
                if got:
                    last = got
                    strengths.append(got[3])
                    state[0] = "strength %.0f" % statistics.median(strengths)
                    print("STRENGTH", cross, "%.0f" % got[3], "z %.1f" % got[2], file=log, flush=True)
                wait(0.5)
            if strengths:
                say("fit strength=%.0f" % statistics.median(strengths))  # ...and held from here on: every cross below is fitted with it
                wait(0.3)
            queue, again = list(TARGETS), set()
            while queue:
                cross = queue.pop(0)
                n += 1
                got = hold(cross, min(n, len(STRENGTH_AT) + len(TARGETS)), last)
                if not got:
                    continue
                last = got
                holds.append((*cross, *got[:3], statistics.median(strengths) if strengths else None))
                holds, r, dropped = best(holds)
                for lost in dropped:  # a hold the others show to be wrong: its cross once more, at the end
                    if lost not in again:
                        again.add(lost), queue.append(lost)
                if r and sane(r):
                    keep(r)
                    state[0] = "%d kept, worst %.1f px" % (len(holds), max(r["off_px"]))
                else:
                    state[0] = "%d kept" % len(holds) + (": no map yet" if len(holds) < 3 else ": NOT a map")
                print("KEPT", len(holds), "DROPPED", dropped, "MAP", r and r["map"], "PLANE", r and r["plane"], "STRENGTH", r and r["strength"], "OFF", r and [round(v, 1) for v in r["off_px"]], file=log, flush=True)
                wait(0.5)
        except (KeyboardInterrupt, StopIteration):
            left.append(True)
        finally:
            _, r, _ = best(holds)
            saved = bool(r and sane(r))
            print("ENDED", len(holds), "holds, saved" if saved else "holds, nothing saved", file=log, flush=True)
            say("fit log 1")  # (one more row and Hubba shuts the file)
            try:  # the readings and where the probe rested when, kept where a restart does not lose them (the last calibration's only)
                with open(os.path.expanduser("~/hubba-calibrate-rests.log"), "w") as f:
                    f.write("\n".join(rests) + "\n")
                time.sleep(0.3)
                shutil.copyfile(RUN + "/tmag.log", os.path.expanduser("~/hubba-calibrate-raw.log"))
            except OSError:
                pass
            os.utime(FILE) if os.path.exists(FILE) else open(FILE, "a").close()  # deskd.py hands Hubba the settings' levers again: the strength, the light, the map as they are kept
        lines = ["%d of %d crosses kept" % (len(holds), len(TARGETS))]  # (of the nine: the three for the strength are not the map's)
        if r:
            lines += ["worst cross %.1f px" % max(r["off_px"]), "glass %.1f mm, tilt %.1f" % (r["plane"][0], 100 * math.hypot(r["plane"][1], r["plane"][2])), "strength %.0f" % r["strength"]]
        draw(lines + ["", "Saved." if saved else "Nothing saved:", "" if saved else "three crosses make a map"])
        try:
            wait(3 if saved and not left else 5)
        except KeyboardInterrupt:
            left.append(True)
        return saved and not left  # (all of them gone through, and a map kept: the glass is next)

    def slide():
        """The second step: the tip slid over all of the glass (the notes at the top)."""
        nx, ny, x0, y0, step = GRID
        try:
            have = dict(line.rstrip("\n").split("=", 1) for line in open(FILE) if "=" in line)
            a, b, c, d2, e, f = (float(v) for v in have["probe_map"].replace(",", " ").split())
            float(have["probe_plane"].replace(",", " ").split()[0])
            if turned():  # (the file's map is for the other top: the grid's points are drawn on the picture as it is shown)
                a, b, c, d2, e, f = other_way((a, b, c, d2, e, f))
        except (OSError, KeyError, ValueError, IndexError):
            draw(["The glass", "", "Calibrate first:", "there is no map yet"])
            return wait(4)
        # where each point of the grid is on the picture: those on it are the ones to read
        spots = {(ix, iy): (round(a * (x0 + ix * step) + b * (y0 + iy * step) + c), round(d2 * (x0 + ix * step) + e * (y0 + iy * step) + f)) for iy in range(ny) for ix in range(nx)}
        spots = {point: at for point, at in spots.items() if 1 <= at[0] < W - 1 and 1 <= at[1] < H - 1}
        for left in range(START_S, 0, -1):
            draw(["The glass", "", "Next: slide the tip", "over ALL of the glass,", "pressing as for a tap,", "till the dots are green.", "", "Lift it now.  %d" % left])
            wait(1)
        say("fit glow on=off")
        win.change_property(d.intern_atom("_HUBBA_NO_CORNER"), Xatom.CARDINAL, 32, [1])  # (deskd.py: the corner's arrow does nothing while the tip goes over it)
        win.clear_area()
        shown[0] = None
        gc.change(foreground=0x282828)
        win.poly_point(gc, X.CoordModeOrigin, list(spots.values()))  # every point, faint: where there is still to go

        def words(share):
            win.clear_area(0, 0, W, 13), win.clear_area(0, H - 13, W, 13)
            gc.change(foreground=0xFFFFFF)
            win.draw_text(gc, 3, 10, ("Slide over the glass  %d%%" % round(100 * share)).encode())
            win.draw_text(gc, 3, H - 3, b"Lift it away: done")
            for point, at in spots.items():  # (the dots the words lay over)
                if at[1] < 14 or at[1] > H - 15:
                    gc.change(foreground=0x008000 if point in read else 0x282828)
                    win.fill_rectangle(gc, at[0] - 1, at[1] - 1, 3, 3) if point in read else win.poly_point(gc, X.CoordModeOrigin, [at])
            d.flush()

        samples, counts, read = [], {}, set()
        seen, last, began, read_at, told = 0, None, time.monotonic(), None, -1.0
        raw = open(RUN + "/calibrate-slide.log", "w")
        words(0.0)
        try:
            while True:
                if keys():
                    break
                now = time.monotonic()
                if (read_at is None and now - began > WAIT_S) or (read_at is not None and now - read_at > LIFT_S) or now - began > SLIDE_S or len(read) == len(spots):
                    break
                try:
                    st = os.stat(RUN + "/magnet")
                    fresh = st.st_mtime_ns != seen and time.time() - st.st_mtime < STALE_S
                    line = [float(v) for v in open(RUN + "/magnet").read().split()] + [st.st_mtime_ns / 1e9] if fresh else None
                except (OSError, ValueError):
                    fresh, line = False, None
                if not fresh:
                    time.sleep(0.004)
                    continue
                seen = st.st_mtime_ns
                if len(line) < 16:
                    draw(["The glass", "", "This Hubba is older", "than this step."])
                    return wait(4)
                still = steady(line, last)
                on = still and abs(line[14]) <= NEAR_MM  # (the dots go by the first band; the grid, at the end, by all the steady readings: grid_of)
                last = (line[15], line[2]) if line[3] == 1 else None
                print("%.3f" % line[15], *("%g" % v for v in line[:15]), int(on), file=raw)
                if still:
                    samples.append((line[0], line[1], line[14]))
                if not on:
                    continue
                read_at = now
                point = (math.floor((line[0] - x0) / step + 0.5), math.floor((line[1] - y0) / step + 0.5))
                counts[point] = counts.get(point, 0) + 1
                if counts[point] == POINT_FITS and point in spots:
                    read.add(point)
                    gc.change(foreground=0x008000)
                    win.fill_rectangle(gc, spots[point][0] - 1, spots[point][1] - 1, 3, 3)
                    d.flush()
                if now - told > 0.5:
                    told = now
                    words(len(read) / len(spots))
        finally:
            raw.close()
            win.delete_property(d.intern_atom("_HUBBA_NO_CORNER"))
            try:
                shutil.copyfile(RUN + "/calibrate-slide.log", os.path.expanduser("~/hubba-calibrate-slide.log"))
            except OSError:
                pass
            grid, read_at_last = grid_of(samples)
            enough = bool(grid) and len(read) >= ENOUGH * len(spots)
            print("GLASS", len(samples), "readings,", len(read), "of", len(spots), "points,", "kept" if enough else "not kept", file=log, flush=True)
            if enough:
                keep({"grid": grid})  # (deskd.py hands Hubba the levers as the file changes: the grid, and the light on again)
            else:
                os.utime(FILE) if os.path.exists(FILE) else None  # (the light on again)
        got = [v for point, v in zip(((ix, iy) for iy in range(ny) for ix in range(nx)), grid or []) if point in read_at_last]
        draw(["The glass", "", "%d of %d points read" % (len(read), len(spots))] + (["the glass is off the", "rests' by %+.1f to %+.1f mm" % (min(got), max(got))] if got else []) + ["", "Saved." if enough else "Nothing kept:", "" if enough else "too little of it"])
        try:
            wait(5)
        except KeyboardInterrupt:
            pass

    if only_glass or crosses():
        try:
            slide()
        except KeyboardInterrupt:  # (Escape in one of its waits: what it had read is kept by then, or it had not begun)
            pass


def check():
    assert all(abs(a - b) < 1e-9 for a, b in zip(solve3([(0, 0), (1, 0), (0, 1), (2, 3)], [5, 7, 4, 6]), (2, -1, 5)))  # value = 2 x - y + 5
    # nine holds of a panel whose picture is turned, shrunk and shifted a little, the glass tilted: the map and the plane come back
    true_map, true_plane = (0.03, 0.79, 66.0, 0.81, -0.02, 80.5), (9.6, 0.004, -0.006)
    det = true_map[0] * true_map[4] - true_map[1] * true_map[3]
    holds = []
    for tx, ty in TARGETS:
        x = ((tx - true_map[2]) * true_map[4] - true_map[1] * (ty - true_map[5])) / det
        y = (true_map[0] * (ty - true_map[5]) - (tx - true_map[2]) * true_map[3]) / det
        holds.append((tx, ty, x, y, true_plane[0] + true_plane[1] * x + true_plane[2] * y))
    r = solve(holds, [6000, 6200, 5900])
    assert all(abs(a - b) < 1e-6 for a, b in zip(r["map"] + r["plane"], true_map + true_plane)) and max(r["off_px"]) < 1e-6 and r["strength"] == 6000 and sane(r)
    assert not sane(solve([(tx, ty, x / 2, y / 2, z) for tx, ty, x, y, z in holds], [6000] * 3))  # millimetres half their size: no picture of this panel
    # three crosses are a map already (a partial calibration); two are none; a hold 30 mm off is dropped once five show it to be wrong
    whole = [h + (6000,) for h in holds]
    assert best(whole[:2])[1] is None and best(whole[:3])[1] and max(best(whole[:3])[1]["off_px"]) < 1e-6 and best(whole[:3])[2] == []
    bent = whole[:4] + [(whole[4][0], whole[4][1], whole[4][2] + 30, whole[4][3], whole[4][4], None)] + whole[5:]
    kept, r, dropped = best(bent)
    assert dropped == [TARGETS[4]] and len(kept) == 8 and max(r["off_px"]) < 1e-6, (dropped, len(kept))
    # a hold: a probe at rest on the glass whose fit wanders a little and drops out now and then is read...
    import random
    random.seed(4)
    at_rest = [(n * 0.04, 10 + random.gauss(0, 0.8), 20 + random.gauss(0, 1.2), 11 + random.gauss(0, 1.0), 6000) for n in range(60) if n % 5]  # (one reading in five missing)
    got, middle, why = held(at_rest, 59 * 0.04)
    assert got == 1 and abs(middle[0] - 10) < 1 and abs(middle[1] - 20) < 1.5 and middle[3] == 6000 and why == "", (got, middle, why)
    early = held(at_rest[:10], 12 * 0.04)
    assert early[0] < 1 and early[1] is None  # ...but not before it has lasted,
    assert held([(t, x, y, z + 19, s) for t, x, y, z, s in at_rest], 59 * 0.04)[2].startswith("too high")  # nor in the air (the first cross of 17:20 was taken at z 30, on the way down),
    assert held([(n * 0.04, 10 + random.gauss(0, 7), 20, 11, 6000) for n in range(60)], 59 * 0.04)[2].startswith("not steady")  # nor scattered,
    assert held([(n * 0.04, 10 + n * 0.5, 20, 11, 6000) for n in range(60)], 59 * 0.04)[2].startswith("not steady")  # nor on its way
    # ---- the second step ----
    line = [10.0, 20.0, 13.0, 1, 0.5, 60, 80, 1.0, 0, 0, 1, 18000, 0, 0, 1.2, 100.017]  # the fit holding
    assert steady(line, (100.0, 13.1)) and not steady(line, None) and not steady(line, (99.5, 13.0))  # steady; no line before it; the one before too old
    assert not steady(line, (100.0, 14.0))  # on its way down: 1 mm in a sixtieth of a second
    assert not steady(line[:3] + [0] + line[4:], (100.0, 13.1)) and not steady(line[:15], (100.0, 13.1))  # no fit; an older Hubba's line
    # a glass 2 mm over the rests' along two lines (the rows of sensors, upside down) and 1.5 under them at one end, slid in
    # strokes 12 mm apart, each reading 0.2 mm off one way or the other; and a stretch of it slid 4 mm up in the air, which
    # resting() keeps out. Every point read is within 0.5 mm of the glass there, every point filled within 1 mm.
    glass = lambda x, y: 2.0 * math.exp(-((abs(y) - 48) / 14) ** 2) - 1.5 * max(0.0, (x - 60) / 40)
    samples = [(x + 0.3 * math.sin(y), float(y), glass(x, y) + (0.2 if (x + y) % 4 < 2 else -0.2)) for x in range(-96, 97, 12) for y in range(-84, 85, 2)]
    grid, read = grid_of(samples)
    nx, ny, x0, y0, step = GRID
    off = {(ix, iy): grid[iy * nx + ix] - glass(x0 + ix * step, y0 + iy * step) for iy in range(ny) for ix in range(nx) if abs(x0 + ix * step) <= 96 and abs(y0 + iy * step) <= 84}
    assert len(grid) == nx * ny and len(read) > 100 and max(abs(v) for point, v in off.items() if point in read) < 0.5, max(abs(v) for point, v in off.items() if point in read)
    assert max(abs(v) for v in off.values()) < 1.0, max(abs(v) for v in off.values())
    assert grid_of([]) == (None, set()) and grid_of(samples[:POINT_FITS - 1]) == (None, set())  # nothing read; too few readings are not a point
    one, only = grid_once([(0.0, 0.0, 9.0)] * 5)  # one point read, and far off: held to GRID_MOST_MM, and all of the grid is that
    assert only == {(10, 9)} and set(one) == {GRID_MOST_MM} and grid_of([(0.0, 0.0, 9.0)] * 5) == (None, set())  # (...and not near the glass at all: no grid)
    assert abs(more(grid, 20, 30) - grid[12 * nx + 12]) < 1e-9 and abs(more(grid, 25, 30) - (grid[12 * nx + 12] + grid[12 * nx + 13]) / 2) < 1e-9 and abs(more(grid, 500, 500) - grid[-1]) < 0.01  # on a point; half way; beyond the edge
    # the picture's edge, where the glass reads 5.5 mm over the rests' surface and 3.5 one point in: the first band (4.5)
    # leaves the edge's readings out, the grid of that has it at its neighbour's 3.5, and the second time they are in.
    # A stretch slid 4 mm up in the air over the middle, where the tip also slid on the glass, is out from then on.
    edge = lambda x, y: 5.5 if y > 75 else 3.5 if y > 65 else 0.0
    slid = [(float(x), float(y), edge(x, y) + (0.2 if (x + y) % 4 < 2 else -0.2)) for x in range(-96, 97, 12) for y in range(-84, 85, 2)]
    hover = [(float(x), 0.0, 4.0) for x in range(-60, 61, 5)]
    first, _ = grid_once([s for s in slid + hover if abs(s[2]) <= NEAR_MM])
    grid2, read2 = grid_of(slid + hover)
    at_edge = [(ix, 17) for ix in range(1, 20)]  # the points at y = 80
    assert max(first[iy * nx + ix] for ix, iy in at_edge) < 4.0 and min(grid2[iy * nx + ix] for ix, iy in at_edge if (ix, iy) in read2) > 5.0 and sum(point in read2 for point in at_edge) >= 14  # (a stroke every 12 mm misses some points: those are filled)
    assert max(abs(grid2[9 * nx + ix]) for ix in range(4, 17)) < 0.5  # the middle line (y = 0): the glass, not the 4 mm of the hover
    import probe
    # The picture turned by Auto rotate (shown "right", kept for "left"): the crosses are where they are drawn, the
    # magnet where it is, so the map solved is the turned picture's; kept turned back it is the one a calibration at
    # "left" gives, which deskd.py turns again for the turned picture. With the two tops the same, or no `desk` file,
    # nothing is turned.
    left = (0.01, -0.8, 67.4, 0.81, 0.02, 79.0)
    at = lambda place, x, y: (place[0] * x + place[1] * y + place[2], place[3] * x + place[4] * y + place[5])
    seen = solve([(W - 1 - at(left, x, y)[0], H - 1 - at(left, x, y)[1], x, y, 10.0) for x, y in ((-60, -40), (60, -40), (0, 0), (-60, 40), (60, 40))], [])["map"]
    assert max(abs(v - w) for v, w in zip(other_way(seen), left)) < 1e-9 and max(abs(v - w) for v, w in zip(seen, left)) > 1
    assert [float(v) for v in probe.half_turn({"probe_map": ",".join("%r" % v for v in left)})["probe_map"].split(",")] == [round(v, 9) for v in other_way(left)]
    global RUN
    import tempfile
    run_was, top_was = RUN, os.environ.get("DESK_TOP")
    with tempfile.TemporaryDirectory() as RUN:
        try:
            assert not turned()  # no `desk` file
            for shown, kept, is_turned in (("right", "left", True), ("left", "left", False), ("left", "right", True), ("right", "right", False), ("x", "left", False)):
                open(RUN + "/desk", "w").write("4096 %s 100 60\n" % shown)
                os.environ["DESK_TOP"] = kept
                assert turned() == is_turned, (shown, kept)
            os.environ.pop("DESK_TOP")
            open(RUN + "/desk", "w").write("4096 right 100 60\n")
            assert turned()  # (the top not said: "left", as deskd.py has it)
            # ...and the file as keep() writes it there: the map for "left", the rests as they were measured
            global FILE
            file_was, FILE = FILE, RUN + "/settings"
            try:
                keep(dict(map=seen, plane=(10.0, 0.0, 0.0), taps=(1.0, 2.0, 10.0), strength=0))
                wrote = dict(line.rstrip("\n").split("=", 1) for line in open(FILE))
                assert max(abs(float(v) - w) for v, w in zip(wrote["probe_map"].split(","), left)) < 1e-3 and wrote["probe_taps"] == "1,2,10", wrote
            finally:
                FILE = file_was
        finally:
            os.environ.pop("DESK_TOP", None) if top_was is None else os.environ.update(DESK_TOP=top_was)
    RUN = run_was
    text = probe.grid_lines(",".join("%g" % v for v in (*GRID, *(round(v, 2) for v in grid)))).splitlines()
    assert text[0] == "grid=21 19 -100 -90 10" and text[-1] == "grid=on" and len(text) == 2 + ny * 3 and max(len(line) for line in text) < 80
    print("calibrate.py: all of it passed")


if __name__ == "__main__":
    check() if "--check" in sys.argv else again() if "--again" in sys.argv else main("--glass" in sys.argv)
