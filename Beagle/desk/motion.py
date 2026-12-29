#!/usr/bin/env python3
"""Motion: everything the motion sensor says, a page a kind (Kevin, 2026-12-18: "an app for the MPU-92-65 to
show all its data as a compass, tilt, level, gyro ... like apple's compass app but with a lot more data").

The sensor is the tilt chip on two lines of its own (../tilt.h; ../controls-wiring.html says where it is
soldered). Hubba reads it and writes the file `motion` in its run folder, 25 times a second, a line a thing,
all in the picture's axes (x to its right, y down it, z out of the panel towards you):

    down X Y Z     which way things fall, in g (lying face up on a desk: 0 0 -1)
    spin X Y Z     how fast it turns about each axis, degrees a second     (an MPU: not the LSM6s)
    warm T         the chip's own warmth, degrees C                        (likewise)
    field X Y Z    the compass's field, microtesla; "beyond" after it when it is past the chip's range
                   (an MPU-9250 or 9255 only: the boards marked MPU-92/65)
    shakes N       shakes counted since Hubba began
    chip NAME      what answered, and where
    turn N         how the chip lies as the picture is turned now (Settings' Tilt turn, half round with the picture)
    raw force X Y Z   the force and the compass exactly as the chip reads them, in the CHIP's own axes, which no
    raw field X Y Z   turn of the picture changes: what the calibrations work from (the lines above have what
                      those found taken off already, by Hubba: ../tilt.h)

No file: no chip answers. This app shows that too, and what to wire.

The pages, with their dots down the right as every list of more than a screen has them:

    Compass   a rose that turns under a mark at the top: the bearing of the picture's top with the panel
              lying down, of the way you look into it with the panel standing. Under it the bearing, the
              field's strength and its dip. The earth's field is 25 to 65 microtesla: a reading outside
              that is a magnet near the chip (the probe's swamps it), and the rose says so.
              IT SETS ITSELF: what the chip reads is the earth's field AND a field of the thing's own (the
              chip's zero, the steel and the magnets about it), which turns with the thing where the earth's
              does not. Turned every way with this page showing, the chip's readings (`raw field`) lie on a
              sphere about that own field: its middle is kept (TRIM, below, in the chip's axes), the desktop
              hands it to Hubba (probe.py's kept_levers), and Hubba takes it off every reading from then on,
              for every reader of the file. The page says CALIBRATED when it has done so. It stands down
              while a calibration asked for by hand is kept (iron.py: Settings, Magnets, Iron calibrate).
              What is SHOWN is smoothed (calmed, below: a tremble is not followed, a turn is at once); what
              is kept and what every other reader has is as it was read.
              (Kevin, 2026-12-28, the first chip on a desk with north drawn on it: the rose was 60 degrees
              out and said MAGNET NEAR with the probe away, the field 23 microtesla for the earth's 48.)
    Level     a bubble in a ring with the panel lying down; a horizon with it standing. The tilt in degrees.
              The chip does not lie quite flat behind the panel and its force has a zero of its own: Settings,
              Controls, Level measures that with the thing lying FACE DOWN, where its glass is flat on the table
              (`--level`, below; Kevin, 2026-12-28: "if we place it face down we know the guyghtphone is flat").
              What is SHOWN is calmed as the compass's is (Kevin, 2026-12-29: "put some smoothing on the
              level"): B takes what is shown for level, and A holds it.
    Turn      the three rates of turn as bars, each with the most it has reached.
    All       every number, as text.

What the controls do (as in every app here: ../TOOLS.md has the table):

    a tap, the drum turned, Next, OK, the arrow keys  the next page (the drum the other way, Left, Up: the one before)
    A (F1)                                            holds the readings still, and lets them go again
    B (F2)                                            this is level / these are the most: the Level page's zero, the Turn page's peaks
    Back, Escape, q, a tap on the desktop's line      leaves

NO CHIP WAS WIRED when this was written: it has met only readings made up for its check, and the compass's
sums rest on the axes ../tilt.h gives it, which no chip has confirmed. If the rose turns the wrong way or is
a quarter turn out, Settings, Controls, "Tilt turn" is the lever (how the chip lies behind the panel).

    python3 motion.py           DISPLAY; HUBBA_RUN for the file; -geometry WxH+X+Y as any X program
    python3 motion.py --level   the level, measured face down (no window: Settings starts it and shows what it says)
    python3 motion.py --check   the sums and the file's reading, without a display
"""
import math, os, re, select, sys, time

RUN = os.environ.get("HUBBA_RUN", "/run/hubba")
PAGES = ("Compass", "Level", "Turn", "All")
RAINBOW = [0xED1C24, 0xEC008C, 0x92278F, 0x2E5BFF, 0x00AEEF, 0x00A651, 0x8DC63F, 0xFFF200, 0xF7941D, 0xF15A22]  # deskd.py's
EARTH_UT = (25.0, 65.0)  # the earth's field is between these everywhere on it
TRIM = os.environ.get("HUBBA_COMPASS") or os.path.expanduser("~/.guyghtos-compass")  # the compass's own field: "x y z field rms" and perhaps nine of a matrix, microtesla, then a line "axes chip": the CHIP's axes (one without that line is of before 2026-12-28 noon, in the picture's, and is not used)
LEVEL = os.environ.get("HUBBA_LEVEL") or os.path.expanduser("~/.guyghtos-level")  # the force's zero error: "x y z" in g, then "axes chip", then "lean" and nine: how the chip leans against the panel
IRON = os.environ.get("HUBBA_IRON") or os.path.expanduser("~/.guyghtos-iron")  # iron.py's: the force's zero error as a turning every way has it is in it
CLOUD_S = 30.0           # the Compass page keeps this long of what the compass read, to find a sphere in
STALE_S = 0.5            # a file older than this is a chip that has stopped answering
DOT, PITCH, GUTTER = 5, 9, 8  # the pages' dots, as listapp.py's


def read_motion(text):
    """The file's text -> {"down": (x, y, z), "spin": ..., "field": ..., "warm": t, "shakes": n, "chip": name, "beyond": bool,
    "turn": n, "raw": the compass as the chip reads it, "force": the force likewise}: what is there of it. A line it
    does not know, or one cut short, is passed over."""
    out = {}
    for line in text.splitlines():
        name, _, rest = line.partition(" ")
        try:
            if name in ("down", "spin", "field"):
                words = rest.split()
                values = tuple(float(v) for v in words[:3])
                if len(values) == 3:
                    out[name] = values
                    if name == "field":
                        out["beyond"] = "beyond" in words[3:]
            elif name == "raw":  # as the chip reads it, in its own axes: "force" or "field", then the three
                words = rest.split()
                values = tuple(float(v) for v in words[1:4])
                if len(values) == 3 and words[0] in ("force", "field"):
                    out["raw" if words[0] == "field" else "force"] = values
            elif name == "turn":
                out[name] = int(rest)
            elif name == "warm":
                out[name] = float(rest)
            elif name == "shakes":
                out[name] = int(rest)
            elif name == "chip":
                out[name] = rest.strip()
            elif name == "odd":
                out[name] = True  # Hubba's word that the chip reads nothing like a thing at rest: not to be believed
        except ValueError:
            pass
    return out


def upright(v):
    """A vector of the file's (x right, y DOWN the picture, z out) in axes whose cross product means what it does
    in a book: y up the picture. (The file's own three, y down, are a left hand's.)"""
    return (v[0], -v[1], v[2])


def cross(a, b):
    return (a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0])


def dot(a, b):
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2]


def size(a):
    return math.sqrt(dot(a, a))


def lying(down):
    """The panel lies down (on its back or its face) rather than stands: more of what falls goes through it than along it."""
    return abs(down[2]) > 0.7 * size(down) if size(down) > 0 else True


def heading(down, field):
    """-> (the bearing in degrees, 0 north and 90 east; the field's dip under the level, degrees; its strength), or
    None with no field or no down to speak of. The bearing is of the picture's TOP with the panel lying down, and
    of the way one looks INTO the picture with it standing."""
    d, b = upright(down), upright(field)
    if size(d) < 0.2 or size(b) < 1e-6:
        return None
    d = tuple(v / size(d) for v in d)
    north = tuple(b[i] - dot(b, d) * d[i] for i in range(3))  # the field's level part points north
    if size(north) < 1e-6:
        return None
    east = cross(d, north)
    faces = (0.0, 1.0, 0.0) if lying(down) else (0.0, 0.0, -1.0)
    bearing = math.degrees(math.atan2(dot(faces, east), dot(faces, north))) % 360
    return bearing, math.degrees(math.asin(max(-1.0, min(1.0, dot(b, d) / size(b))))), size(b)


def compass_word(bearing):
    return ("N", "NE", "E", "SE", "S", "SW", "W", "NW")[int((bearing + 22.5) % 360 // 45)]


_trim = [None, None]  # the compass's file: its time when last read, and what it held


def trim():
    """What is kept of the compass, in the CHIP's axes -> (its own field, the matrix that makes a ball of what is
    left or None), or None: nothing kept. The matrix is the calibration's that is asked for by hand (iron.py); a
    sphere found by the Compass page has none. Read again whenever the file is newer."""
    try:
        at = os.stat(TRIM).st_mtime
        if at != _trim[0]:
            lines = open(TRIM).read().splitlines()
            got = [float(v) for v in lines[0].split()] if len(lines) > 1 and lines[1].split() == ["axes", "chip"] else []
            _trim[:] = [at, (tuple(got[:3]), (got[5:8], got[8:11], got[11:14]) if len(got) >= 14 else None) if len(got) >= 3 else None]
    except (OSError, ValueError, IndexError):
        _trim[:] = [None, None]
    return _trim[1]


def calmed(was, new, quick):
    """A reading smoothed for SHOWING: as much of the way from the last shown to the new one as the two are apart,
    an eighth of it at the least and all of it once they are `quick` apart. A tremble (the compass's 1 uT, a hand's)
    is not followed; a turn is, at once. (Kevin, 2026-12-28: "add some smoothing on the compass".) The vector, not
    the bearing: 359 and 1 are two degrees apart."""
    if was is None:
        return new
    share = min(1.0, max(0.125, size(tuple(n - w for n, w in zip(new, was))) / quick))
    return tuple(w + share * (n - w) for w, n in zip(was, new))


def shown_of(page, held, r, calm):
    """What a page draws from: on Compass and Level the field and down CALMED (`calm`: the two as last shown, kept
    here), on the others and while A holds them as they were read (and calm begins afresh)."""
    if page not in ("Compass", "Level") or held is not None or "down" not in r:
        calm[:] = [None, None]
        return r
    calm[:] = [calmed(calm[0], r["field"], 8.0) if "field" in r else None, calmed(calm[1], r["down"], 0.15)]
    return dict(r, down=calm[1], **({"field": calm[0]} if "field" in r else {}))


def level_of(force, zero=None):
    """What the chip's force (g, its own axes) with the thing lying FACE DOWN and still, its glass flat on a level
    table, says of the chip -> (the force's zero error, how the chip leans against the panel: nine, rows; what the
    chip reads -> what it would read lying square). One pose cannot tell the two apart (a zero error and a lean
    look alike face down, and are opposite ways face up), so:
      - `zero` known (iron.py finds it from a turning every way: the force's readings lie on a ball of one g about
        it): what is left of the force IS the way through the panel as the chip has it, and the lean is the turn
        that takes that to the chip's own z. The least such turn: about the way through the panel a chip may lie
        any way round for all the force says (that is Tilt turn's, and no force can see it).
      - not known: all of it is taken for the zero's, and the chip for lying square. Right face down, where it was
        measured, and out by twice the chip's lean face up: Iron calibrate first is the better level.
    ponytail: the table is taken to be level. A second reading with the thing turned half round, still face down,
    would take the table's own slope out (the chip's part stays, the table's turns over)."""
    way = 1.0 if force[2] > 0 else -1.0  # which way the chip's z looks when the panel's back is up
    one = [[1.0, 0.0, 0.0], [0.0, 1.0, 0.0], [0.0, 0.0, 1.0]]
    if zero is None:
        return (force[0], force[1], force[2] - way), one
    n = tuple(force[k] - zero[k] for k in range(3))
    n = tuple(v / size(n) for v in n)
    v, c = cross(n, (0.0, 0.0, way)), n[2] * way  # the turn n -> (0, 0, way): about v, by the angle whose cosine is c
    k = [[0.0, -v[2], v[1]], [v[2], 0.0, -v[0]], [-v[1], v[0], 0.0]]
    return tuple(zero), [[one[i][j] + k[i][j] + sum(k[i][m] * k[m][j] for m in range(3)) / (1 + c) for j in range(3)] for i in range(3)]


def thinned(points, size=4.0):
    """One point for every cube of `size` that holds any: the middle of those in it. A thing that lay still for half
    a turning has half its readings in one place, and a fit of them all fits that place and lets the rest go.
    (2026-12-28, Kevin's turning, 24,547 readings of which most lay face up: the sphere through them all had its
    middle 4 uT from the sphere through these, and an ellipsoid through them all was a third longer one way than
    the other, where through these it is a ball to 3 %: "it says magnet near even though it isnt".)"""
    cells = {}
    for p in points:
        key = (p[0] // size, p[1] // size, p[2] // size)
        s = cells.get(key)
        if s is None:
            cells[key] = [p[0], p[1], p[2], 1]
        else:
            s[0] += p[0]; s[1] += p[1]; s[2] += p[2]; s[3] += 1
    return [(s[0] / s[3], s[1] / s[3], s[2] / s[3]) for s in cells.values()]


def sphere(points):
    """The sphere nearest a cloud of points, by least squares -> (its middle, its radius, how far off it the points
    lie: rms), or None where they do not say (too few; all in a plane or on a line)."""
    if len(points) < 20:
        return None
    mid = tuple(sum(p[a] for p in points) / len(points) for a in range(3))  # (about their own middle: the sums stay small)
    rel = [tuple(p[a] - mid[a] for a in range(3)) for p in points]
    rows = [(2 * x, 2 * y, 2 * z, 1.0, x * x + y * y + z * z) for x, y, z in rel]  # |p|^2 = 2 c.p + (r^2 - |c|^2): a line in c and the rest
    a = [[sum(r[i] * r[j] for r in rows) for j in range(5)] for i in range(4)]
    for i in range(4):
        best = max(range(i, 4), key=lambda k: abs(a[k][i]))
        if abs(a[best][i]) < 1e-9:
            return None
        a[i], a[best] = a[best], a[i]
        for k in range(4):
            if k != i:
                share = a[k][i] / a[i][i]
                a[k] = [u - share * v for u, v in zip(a[k], a[i])]
    c = tuple(a[i][4] / a[i][i] for i in range(3))
    squared = a[3][4] / a[3][3] + dot(c, c)
    if squared <= 0:
        return None
    r = math.sqrt(squared)
    rms = math.sqrt(sum((size(tuple(p[i] - c[i] for i in range(3))) - r) ** 2 for p in rel) / len(rel))
    return tuple(c[i] + mid[i] for i in range(3)), r, rms


def sides(points, middle):
    """From how much of the way round the readings have seen the field: of the 24 patches of a ball about `middle`
    (the six faces of a box about it, each in quarters), how many hold a reading. (Kevin's turnings, 2026-12-28:
    a minute that saw 16 of them had its ball's middle within 0.7 uT of the whole recording's; one that saw 6,
    though each axis had seen both ways, was 3.5 uT out.)"""
    seen = set()
    for p in points:
        v = (p[0] - middle[0], p[1] - middle[1], p[2] - middle[2])
        k = max(range(3), key=lambda a: abs(v[a]))
        seen.add((k, v[k] > 0, v[(k + 1) % 3] > 0, v[(k + 2) % 3] > 0))
    return len(seen)


def own_field(points):
    """What the compass read while the thing was turned -> the thing's own field (the middle of the sphere the
    readings lie on, each place they lie in counting once: thinned), or None while they do not say: not turned
    every way yet (10 of the ball's 24 patches seen: sides; a turn flat on a desk sees four), or no sphere of the
    earth's size, or one the readings lie more than an eighth of its radius off (a magnet about: the probe's is
    no sphere).
    ponytail: a sphere, so the thing's steel is taken to pull every way alike; an ellipsoid when a calibrated rose is
    seen to be right one way and wrong another."""
    points = thinned(points)
    if len(points) < 60 or any(max(p[a] for p in points) - min(p[a] for p in points) < 0.6 * EARTH_UT[0] for a in range(3)):
        return None  # (the cheap look first: this is asked every second)
    got = sphere(points)
    if not got:
        return None
    c, r, rms = got
    if sides(points, c) < 10 or not EARTH_UT[0] <= r <= EARTH_UT[1] or rms > r / 8:
        return None
    return c, r, rms


def tilt(down, level=(0.0, 0.0)):
    """Lying down -> ("flat", degrees off level, the bubble's place as a share of its ring's radius: x right, y down the
    picture; 1 is `FULL_TILT` degrees). Standing -> ("standing", degrees the picture's top leans off straight up, to
    the right more than 0). `level`: the lean (down's x and y) that B called level."""
    n = size(down)
    if n < 0.2:
        return ("flat", 0.0, (0.0, 0.0))
    x, y, z = (v / n for v in down)
    if not lying(down):
        return ("standing", math.degrees(math.atan2(-x, y)))
    x, y = x - level[0], y - level[1]
    off = math.degrees(math.asin(min(1.0, math.hypot(x, y))))
    share = min(1.0, off / FULL_TILT)
    return ("flat", off, (-x / math.hypot(x, y) * share, -y / math.hypot(x, y) * share) if math.hypot(x, y) > 1e-6 else (0.0, 0.0))


FULL_TILT = 20.0  # degrees off level at which the bubble reaches its ring


def rose(bearing, radius):
    """The compass's rose under a mark at the top, turned for a bearing: [(compass degrees, x, y)] for every 30
    degrees, the ring's middle at 0, 0, y down the picture. North is at the top when the bearing is 0."""
    return [(deg, radius * math.sin(math.radians(deg - bearing)), -radius * math.cos(math.radians(deg - bearing))) for deg in range(0, 360, 30)]


def check():
    global TRIM
    import random, tempfile
    TRIM = os.path.join(tempfile.mkdtemp(), "compass")  # (none there yet: the readings as they are read)
    m = read_motion("down 0.010 -0.020 -0.990\nspin 1.5 -2 0\nwarm 31.2\nfield 20.0 0.0 -40.0 beyond\nshakes 3\nchip MPU-9250 at 0x68\nwhat is this\ndown 1 2\n")
    assert m == {"down": (0.01, -0.02, -0.99), "spin": (1.5, -2.0, 0.0), "warm": 31.2, "field": (20.0, 0.0, -40.0), "beyond": True, "shakes": 3, "chip": "MPU-9250 at 0x68"}, m
    # the chip's own readings and how it lies, as a Hubba of 2026-12-28 and after writes them; what it does not know of them is passed over
    m = read_motion("field 1 2 3\nturn 7\nraw force 0.0100 -0.0200 1.0300\nraw field 4.50 -6.00 7.25\nraw noise 1 2 3\nraw field 1 2\nturn x\n")
    assert m == {"field": (1.0, 2.0, 3.0), "beyond": False, "turn": 7, "force": (0.01, -0.02, 1.03), "raw": (4.5, -6.0, 7.25)}, m
    assert read_motion("") == {} and read_motion("field 1 2 3\n")["beyond"] is False
    assert read_motion("down -0.13 2.00 0.67\nodd\n") == {"down": (-0.13, 2.0, 0.67), "odd": True} and "odd" not in m
    near = lambda a, b: abs((a - b + 180) % 360 - 180) < 1e-6
    face_up, standing = (0.0, 0.0, -1.0), (0.0, 1.0, 0.0)
    # lying face up: north towards the picture's top is 0; north to its right, the top points west; to its left, east; behind, south
    assert near(heading(face_up, (0, -20, -40))[0], 0) and near(heading(face_up, (20, 0, -40))[0], 270) and near(heading(face_up, (-20, 0, -40))[0], 90) and near(heading(face_up, (0, 20, -40))[0], 180)
    # standing, looked into: north behind the picture is 0; north to the looker's right, they face west
    assert near(heading(standing, (0, 40, -20))[0], 0) and near(heading(standing, (20, 40, 0))[0], 270) and near(heading(standing, (0, 40, 20))[0], 180)
    bearing, dip, strength = heading(face_up, (0, -30, -40))
    assert near(bearing, 0) and abs(dip - math.degrees(math.atan2(40, 30))) < 1e-6 and abs(strength - 50) < 1e-9  # (the field dips into the ground north of the equator)
    assert heading(face_up, (0, 0, -40)) is None and heading((0, 0, 0), (1, 1, 1)) is None  # straight down: no north in it; no down: no level
    assert [compass_word(b) for b in (0, 22.4, 22.6, 90, 180, 270, 337.6, 359)] == ["N", "N", "NE", "E", "S", "W", "N", "N"]
    assert tilt(face_up) == ("flat", 0.0, (0.0, 0.0)) and tilt((0, 0, 1))[0] == "flat"
    kind, off, bubble = tilt((math.sin(math.radians(10)), 0, -math.cos(math.radians(10))))  # the right edge low by 10 degrees: the bubble goes left, half way
    assert kind == "flat" and abs(off - 10) < 1e-6 and abs(bubble[0] + 0.5) < 1e-6 and abs(bubble[1]) < 1e-9
    assert tilt((1, 0, -0.01))[0] == "standing" and abs(tilt(standing)[1]) < 1e-9 and abs(tilt((-0.5, 0.866, 0))[1] - 30) < 0.01
    lean = (math.sin(math.radians(10)), 0.0)
    assert tilt((lean[0], 0, -math.cos(math.radians(10))), lean)[1] < 1e-6  # B on a slope: that slope is level from then on
    at = {deg: (round(x, 6), round(y, 6)) for deg, x, y in rose(90, 10)}
    assert at[90] == (0, -10) and at[0] == (-10, 0) and at[180] == (10, 0) and len(at) == 12  # facing east: E is at the top, N to the left
    # the compass's own field: the earth's 48 uT (22 level, 43 down) turned every way about (7, 21, 30), each reading a uT of noise
    rnd = random.Random(7)
    def turned(n, flat):
        out = []
        for i in range(n):
            if flat:  # a turn on a desk: the level part goes round, the part down stays
                v = (22 * math.cos(i * 0.05), 22 * math.sin(i * 0.05), -43.0)
            else:
                while True:
                    v = tuple(rnd.uniform(-1, 1) for _ in range(3))
                    if 0.2 < size(v) <= 1:
                        break
                v = tuple(48 * x / size(v) for x in v)
            out.append(tuple(v[a] + (7.0, 21.0, 30.0)[a] + rnd.gauss(0, 1) for a in range(3)))
        return out
    every_way = turned(300, False)
    c, r, rms = own_field(every_way)
    assert max(abs(c[a] - (7.0, 21.0, 30.0)[a]) for a in range(3)) < 0.5 and abs(r - 48) < 0.5 and rms < 1.5, (c, r, rms)
    assert own_field(turned(300, True)) is None and own_field(every_way[:50]) is None  # flat on a desk, a whole turn: the third axis is anywhere; too few
    assert own_field([(p[0], p[1], p[2] + (60 if i % 3 == 0 else 0)) for i, p in enumerate(every_way)]) is None  # a magnet coming and going: no sphere
    assert own_field([tuple(3 * v for v in p) for p in every_way]) is None  # three times the earth's field: not the earth's
    # a thing that lies still for most of a turning, where the field is a little other than on the way round (a bench's
    # iron: 4 uT): those readings are one point and no more
    c0 = (7.0, 21.0, 30.0)
    rest = tuple(c0[a] + (every_way[0][a] - c0[a]) * (1 + 4 / 48) for a in range(3))
    piled = every_way + [tuple(rest[a] + rnd.gauss(0, 1) for a in range(3)) for _ in range(6000)]
    fair, unfair = own_field(every_way)[0], sphere(piled)[0]
    assert max(abs(own_field(piled)[0][a] - fair[a]) for a in range(3)) < 0.5 and max(abs(unfair[a] - fair[a]) for a in range(3)) > 1.5, (own_field(piled)[0], fair, unfair)
    assert len(thinned([(0.1, 0.1, 0.1), (3.9, 3.9, 3.9), (4.1, 0.0, 0.0), (-0.1, 0.0, 0.0)])) == 3 and thinned([(1.0, 1.0, 1.0), (3.0, 3.0, 3.0)]) == [(2.0, 2.0, 2.0)]
    assert sphere([(1.0, 2.0, 3.0)] * 30) is None and sphere(turned(300, True)[:25]) is not None  # (a point is no sphere; a ring has one, which own_field does not believe)
    # ...kept, in the chip's axes; one of before those (no "axes chip") is not used; a new one is taken up by an app that is open
    assert trim() is None
    open(TRIM, "w").write("7.0 21.0 30.0 48.0 1.0\n")
    assert trim() is None
    open(TRIM, "w").write("7.0 21.0 30.0 48.0 1.0\naxes chip\n")
    os.utime(TRIM, (1, 1))
    assert trim() == ((7.0, 21.0, 30.0), None)
    open(TRIM, "w").write("7 21 30 45.0 1.0  2 0 0  0 1 0.5  0 0.5 1\naxes chip\n")  # the calibration asked for by hand: a matrix after the middle (iron.py)
    os.utime(TRIM, (2, 2))
    assert trim() == ((7.0, 21.0, 30.0), ([2.0, 0.0, 0.0], [0.0, 1.0, 0.5], [0.0, 0.5, 1.0]))
    open(TRIM, "w").write("nothing to read\naxes chip\n")
    os.utime(TRIM, (3, 3))
    assert trim() is None
    # what is shown, smoothed: a tremble about a reading is an eighth of itself; a turn is followed at once
    shown = (20.0, 0.0, -40.0)
    for k in range(40):
        shown = calmed(shown, (20.0 + (1 if k % 2 else -1), 0.0, -40.0), 8.0)
    assert abs(shown[0] - 20.0) < 0.2 and calmed(None, (1.0, 2.0, 3.0), 8.0) == (1.0, 2.0, 3.0)
    assert calmed((20.0, 0.0, -40.0), (0.0, 20.0, -40.0), 8.0) == (0.0, 20.0, -40.0) and calmed((0.0, 0.0, -1.0), (0.0, 0.03, -1.0), 0.15) == (0.0, 0.006, -1.0)
    # ...and the Level page's bubble likewise (shown_of): a force trembling 0.004 g either way (a quarter of a degree) is
    # shown within a twentieth of a degree; ten degrees of tilt are shown at once; All, and a page A holds, as read
    calm, lies = [None, None], lambda x: {"down": (x, 0.0, -1.0), "field": (20.0, 0.0, -40.0)}
    for k in range(30):
        shown = shown_of("Level", None, lies(0.004 if k % 2 else -0.004), calm)
    ten = dict(lies(0.0), down=(math.sin(math.radians(10)), 0.0, -math.cos(math.radians(10))))
    assert tilt(shown["down"])[1] < 0.05 and abs(tilt(shown_of("Level", None, ten, calm)["down"])[1] - 10) < 1e-6
    assert shown_of("All", None, lies(0.004), calm) == lies(0.004) and calm == [None, None] and shown_of("Level", lies(0.1), lies(0.1), calm) == lies(0.1)
    # the level, face down: a chip that leans 3 degrees about its y and 2 about its x, and whose force reads 0.02 -0.01 0.015
    # too much. With that zero known (iron.py's, from a turning) the lean comes out, and Hubba's sum with the two
    # (tilt.h: lean x (force - zero)) is one g straight through the panel; face UP likewise (the test of a split)
    ry = lambda d: [[math.cos(math.radians(d)), 0.0, math.sin(math.radians(d))], [0.0, 1.0, 0.0], [-math.sin(math.radians(d)), 0.0, math.cos(math.radians(d))]]
    rx = lambda d: [[1.0, 0.0, 0.0], [0.0, math.cos(math.radians(d)), -math.sin(math.radians(d))], [0.0, math.sin(math.radians(d)), math.cos(math.radians(d))]]
    lean = [[sum(ry(3)[i][k] * rx(2)[k][j] for k in range(3)) for j in range(3)] for i in range(3)]
    zero = (0.02, -0.01, 0.015)
    reads = lambda square: tuple(sum(lean[k][a] * square[k] for k in range(3)) + zero[a] for a in range(3))  # (what lies square, as this chip reads it: lean's other way, and its zero)
    got_zero, got_lean = level_of(reads((0.0, 0.0, 1.0)), zero)
    squared = lambda force, z, l: tuple(sum(l[a][k] * (force[k] - z[k]) for k in range(3)) for a in range(3))
    assert got_zero == zero and max(abs(squared(reads(s), got_zero, got_lean)[a] - s[a]) for s in ((0.0, 0.0, 1.0), (0.0, 0.0, -1.0)) for a in range(3)) < 1e-9
    assert abs(got_lean[1][0] - got_lean[0][1]) < 1e-3  # (the least turn: none about the chip's z, whatever the true one has of it)
    # ...not known: all of it the zero's, the chip taken for square: right face down, out by twice the lean face up
    all_zero, square = level_of(reads((0.0, 0.0, 1.0)))
    assert square == [[1.0, 0.0, 0.0], [0.0, 1.0, 0.0], [0.0, 0.0, 1.0]] and max(abs(squared(reads((0.0, 0.0, 1.0)), all_zero, square)[a] - (0.0, 0.0, 1.0)[a]) for a in range(3)) < 1e-9
    up = squared(reads((0.0, 0.0, -1.0)), all_zero, square)
    assert abs(math.degrees(math.atan2(math.hypot(up[0], up[1]), -up[2])) - 2 * math.degrees(math.acos(lean[2][2]))) < 0.1
    assert level_of((0.01, 0.02, -0.98))[0] == (0.01, 0.02, -0.98 + 1.0)  # (a chip whose z looks the other way)
    print("motion.py: all of it passed")


def main():
    from Xlib import X, XK, Xutil, display
    light = os.environ.get("DESK_SKIN") == "light"
    W, H, x, y = 125, 118, 2, 22
    m = re.search(r"-geometry[ =](\d+)x(\d+)(?:\+(-?\d+)\+(-?\d+))?", " ".join(sys.argv[1:]))
    if m:
        W, H, x, y = (int(v) if v else was for v, was in zip(m.groups(), (W, H, x, y)))
    d = display.Display()
    screen = d.screen()
    win = screen.root.create_window(x, y, W, H, 0, screen.root_depth, X.InputOutput, X.CopyFromParent, background_pixel=0,
                                    event_mask=X.ExposureMask | X.StructureNotifyMask | X.KeyPressMask | X.ButtonPressMask)
    win.set_wm_name("Motion")
    win.set_wm_class("motion", "Motion")
    win.change_property(d.intern_atom("_HUBBA_NO_TURN"), d.intern_atom("CARDINAL"), 32, [1])  # the desktop's Auto rotate leaves the picture as it is here: the thing is tilted to be read (Kevin, 2026-12-27, of Sand: "the auto flip shouldn't happen in things like sand")
    win.set_wm_normal_hints(flags=Xutil.USPosition | Xutil.USSize)
    delete = d.intern_atom("WM_DELETE_WINDOW")
    win.set_wm_protocols([delete])
    face = lambda *names: d.open_font(next(n for n in names if d.list_fonts(n, 1)))
    small, mid, big = face("5x7", "fixed"), face("6x10", "fixed"), face("10x20", "9x15", "fixed")
    gc = win.create_gc(foreground=0xFFFFFF, background=0, font=mid, graphics_exposures=False)
    win.map()
    page, held, level, most, seen = 0, None, (0.0, 0.0), [0.0, 0.0, 0.0], None
    calm = [None, None]  # the Compass and Level pages' field and down as last shown (calmed: shown_of)
    cloud, looked, set_at = [], 0.0, 0.0  # the Compass page's: (when, what the compass read) of the last CLOUD_S; when a sphere was last looked for in them; when one was kept
    pix = [win.create_pixmap(W, H, screen.root_depth)]

    def text(f, colour, at_x, at_y, words, centre=False):
        gc.change(font=f, foreground=colour)
        if centre:
            at_x -= f.query_text_extents(words.encode()).overall_width // 2
        pix[0].draw_text(gc, int(at_x), int(at_y), words.encode("latin-1", "replace"))

    def line(colour, *points):
        gc.change(foreground=colour)
        pix[0].poly_line(gc, X.CoordModeOrigin, [(int(round(a)), int(round(b))) for a, b in points])

    def ring(colour, cx, cy, r):
        gc.change(foreground=colour)
        pix[0].arc(gc, int(cx - r), int(cy - r), int(2 * r), int(2 * r), 0, 360 * 64)

    def box(colour, at_x, at_y, w, h):
        gc.change(foreground=colour)
        pix[0].fill_rectangle(gc, int(round(at_x)), int(round(at_y)), max(1, int(round(w))), max(1, int(round(h))))

    def now_reads():
        """The file as it is: {} when there is none, or it is stale (the chip stopped answering)."""
        try:
            if time.time() - os.stat(RUN + "/motion").st_mtime > STALE_S:
                return {}
            with open(RUN + "/motion") as f:
                return read_motion(f.read())
        except OSError:
            return {}

    def draw(r):
        room = W - GUTTER  # (the pages' dots have the right-hand edge)
        cx = room // 2
        box(0, 0, 0, W, H)
        first = H - len(PAGES) * PITCH + PITCH - DOT >> 1  # the pages' dots: rings, the showing page's filled and in its colour of the rainbow
        for i in range(len(PAGES)):
            at_x, at_y, colour = W - GUTTER + 1, first + i * PITCH, RAINBOW[page % len(RAINBOW)] if i == page else 0xFFFFFF
            if i == page:
                box(colour, at_x + 1, at_y, DOT - 2, DOT), box(colour, at_x, at_y + 1, DOT, DOT - 2)
            else:
                for side in ((at_x + 1, at_y, DOT - 2, 1), (at_x + 1, at_y + DOT - 1, DOT - 2, 1), (at_x, at_y + 1, 1, DOT - 2), (at_x + DOT - 1, at_y + 1, 1, DOT - 2)):
                    box(colour, *side)
        text(small, 0xFFFFFF, 3, 8, PAGES[page].upper() + ("  HELD" if held is not None else ""))
        if "down" not in r:  # no chip: what there would be, and what to wire
            for i, words in enumerate(("No motion sensor", "answers.", "", "An MPU-9250 (the board", "marked MPU-92/65) on", "P2.09 clock, P2.11 data,", "3.3 V and ground:", "controls-wiring.html", "", "Then: compass, level,", "turn, every number.")):
                text(mid if i < 2 else small, 0xFFFFFF, 4, 26 + i * 10, words)
            return
        if r.get("odd"):  # a chip answers, but what it reads is not a thing at rest or in a hand: its numbers are not shown as if they were
            for i, words in enumerate(("The sensor answers", "but reads wrong.", "", r.get("chip", ""), "", "Force %.2f g in all" % size(r["down"]), "(a thing at rest: 1.00).", "",
                                       "Most likely its 3.3 V", "or ground does not", "reach it: a meter on", "its VCC and GND pins", "should read 3.3 V.")):
                text(mid if i < 2 else small, RAINBOW[0] if i < 2 else 0xFFFFFF, 4, 26 + i * 10, words)
            return
        down = r["down"]
        radius = max(12, min(cx - 6, (H - 54) // 2))
        cy = 14 + radius
        if PAGES[page] == "Compass":
            got = heading(down, r["field"]) if "field" in r else None
            if not got:
                for i, words in enumerate(("This chip has no compass." if "field" not in r else "The field points straight", "" if "field" not in r else "down: no north in it.", r.get("chip", ""))):
                    text(small, 0xFFFFFF, 4, 30 + i * 10, words)
                return
            bearing, dip, strength = got
            doubt = r.get("beyond") or not EARTH_UT[0] <= strength <= EARTH_UT[1]  # not the earth's field alone: a magnet is near the chip
            ring(0xFFFFFF, cx, cy, radius)
            for deg, dx, dy in rose(bearing, radius):
                inner = 0.8 if deg % 90 == 0 else 0.9
                line(RAINBOW[0] if deg == 0 else 0xFFFFFF, (cx + dx * inner, cy + dy * inner), (cx + dx, cy + dy))
                if deg % 90 == 0:
                    text(mid, RAINBOW[0] if deg == 0 else 0xFFFFFF, cx + dx * 0.62, cy + dy * 0.62 + 4, "NESW"[deg // 90], True)
            line(RAINBOW[7], (cx, cy - radius - 5), (cx - 3, cy - radius - 1), (cx + 3, cy - radius - 1), (cx, cy - radius - 5))  # the mark the rose turns under
            text(big, 0xFFFFFF, cx, cy + radius + 20, "%03.0f %s" % (bearing % 360, compass_word(bearing)), True)
            fresh, unset = set_at and time.monotonic() - set_at < 4, trim() is None  # its own field just found and kept; none kept yet
            text(small, RAINBOW[5] if fresh else RAINBOW[7] if unset else RAINBOW[0] if doubt else 0xFFFFFF, cx, cy + radius + 30,
                 "CALIBRATED" if fresh else "NOT CALIBRATED" if unset else "MAGNET NEAR" if doubt else ("the top points" if lying(down) else "you look"), True)
            text(small, 0xFFFFFF, cx, H - 2, "turn it every way" if unset and not fresh else "%.0f uT  dip %.0f" % (strength, dip), True)
        elif PAGES[page] == "Level":
            got = tilt(down, level)
            if got[0] == "flat":
                _, off, (bx, by) = got
                ring(0xFFFFFF, cx, cy, radius), ring(0xFFFFFF, cx, cy, radius // 4)
                line(0xFFFFFF, (cx - radius, cy), (cx - radius // 4, cy)), line(0xFFFFFF, (cx + radius // 4, cy), (cx + radius, cy))
                line(0xFFFFFF, (cx, cy - radius), (cx, cy - radius // 4)), line(0xFFFFFF, (cx, cy + radius // 4), (cx, cy + radius))
                colour = RAINBOW[5] if off < 1 else RAINBOW[7] if off < 5 else RAINBOW[0]
                gc.change(foreground=colour)
                pix[0].fill_arc(gc, int(cx + bx * radius - 4), int(cy + by * radius - 4), 9, 9, 0, 360 * 64)
                text(big, 0xFFFFFF, cx, cy + radius + 20, "%.1f" % off, True)
                text(small, 0xFFFFFF, cx, cy + radius + 30, "degrees off level" + (" (B's)" if level != (0.0, 0.0) else ""), True)
            else:
                lean = got[1]
                ring(0xFFFFFF, cx, cy, radius)
                a = math.radians(lean)
                line(RAINBOW[4] if abs(lean) >= 1 else RAINBOW[5], (cx - radius * math.cos(a), cy - radius * math.sin(a)), (cx + radius * math.cos(a), cy + radius * math.sin(a)))  # the horizon, as it lies across the picture
                line(0xFFFFFF, (cx - 6, cy), (cx + 6, cy)), line(0xFFFFFF, (cx, cy - 6), (cx, cy + 6))
                text(big, 0xFFFFFF, cx, cy + radius + 20, "%+.1f" % lean, True)
                text(small, 0xFFFFFF, cx, cy + radius + 30, "degrees off upright", True)
            text(small, 0xFFFFFF, cx, H - 2, "down %+.2f %+.2f %+.2f g" % down, True)
        elif PAGES[page] == "Turn":
            if "spin" not in r:
                text(small, 0xFFFFFF, 4, 30, "This chip tells no rate of turn.")
                return
            half = room // 2 - 8
            for i, (name, v) in enumerate(zip("xyz", r["spin"])):
                most[i] = max(most[i], abs(v))
                top = 24 + i * 34
                text(mid, RAINBOW[(0, 5, 3)[i]], 4, top + 4, name)
                text(mid, 0xFFFFFF, room - 4 - mid.query_text_extents(("%+.0f" % v).encode()).overall_width, top + 4, "%+.0f" % v)
                box(0xFFFFFF, cx - half, top + 12, 2 * half + 1, 1)  # a hairline the bar's length, thick as far as the rate: the Light SDK's bar, from the middle
                box(0xFFFFFF, cx, top + 8, 1, 9)
                reach = max(-1.0, min(1.0, v / 250.0)) * half
                box(RAINBOW[(0, 5, 3)[i]], cx + min(0, reach), top + 10, abs(reach) + 1, 5)
                for side in (-1, 1):  # the most it has reached, either way
                    box(0xFFFFFF, cx + side * min(1.0, most[i] / 250.0) * half, top + 9, 1, 7)
                text(small, 0xFFFFFF, cx, top + 26, "most %.0f deg/s" % most[i], True)
            text(small, 0xFFFFFF, cx, H - 2, "B: the most, afresh", True)
        else:  # every number
            got = heading(down, r["field"]) if "field" in r else None
            kind = tilt(down)
            rows = ["down  %+.3f %+.3f %+.3f g" % down, "      %.3f g in all" % size(down)]
            rows += ["spin  %+.1f %+.1f %+.1f" % r["spin"], "      degrees a second"] if "spin" in r else ["spin  none"]
            rows += ["field %+.1f %+.1f %+.1f" % r["field"], "      %.1f uT%s" % (size(r["field"]), ", BEYOND" if r.get("beyond") else "")] if "field" in r else ["field none (no compass)"]
            rows += ["north %03.0f %s, dip %.0f" % (got[0], compass_word(got[0]), got[1])] if got else []
            rows += ["tilt  %.1f off level" % kind[1] if kind[0] == "flat" else "lean  %+.1f off upright" % kind[1]]
            rows += ["warm  %.1f C" % r["warm"]] if "warm" in r else []
            rows += ["shakes %d" % r.get("shakes", 0), r.get("chip", "")]
            for i, words in enumerate(rows):
                text(small, 0xFFFFFF, 3, 20 + i * 9, words[: room // 5])

    def show():
        nonlocal seen, looked, set_at
        r = held if held is not None else now_reads()
        # The compass sets itself (the docstring's Compass page): what it read in the last CLOUD_S, and once a second
        # a look whether the thing has been turned every way in them (own_field). Then the sphere's middle is kept.
        now = time.monotonic()
        if PAGES[page] != "Compass" or held is not None:
            del cloud[:]  # (what was read before another page is not of this turning)
        elif "raw" in r and not r.get("beyond") and not (trim() and trim()[1]):  # (the chip's own readings; and not over a calibration asked for by hand: iron.py's holds until Settings forgets it)
            if not cloud or cloud[-1][1] != r["raw"]:
                cloud.append((now, r["raw"]))
            while now - cloud[0][0] > CLOUD_S:
                del cloud[0]
            if now - looked >= 1.0:
                looked = now
                got = own_field([p for _, p in cloud])
                try:
                    if got:
                        with open(TRIM + ".new", "w") as f:
                            f.write("%.2f %.2f %.2f %.1f %.1f\naxes chip\n" % (got[0] + got[1:]))
                        os.replace(TRIM + ".new", TRIM)
                        del cloud[:]
                        set_at = now
                except OSError:
                    pass  # (nowhere to keep it: the rose is as it was)
        r = seen = shown_of(PAGES[page], held, r, calm)  # (what A holds and B calls level is what is shown)
        draw(r)
        win.copy_area(gc, pix[0], 0, 0, W, H, 0, 0)

    pressed_at = {}  # A and B, when each last did its thing: a held key repeats (the server's, 25 a second), and one press is one
    NEXT = {XK.XK_Right, XK.XK_Down, XK.XK_Tab, XK.XK_F3, XK.XK_space, XK.XK_Return, XK.XK_Next}
    BEFORE = {XK.XK_Left, XK.XK_Up, XK.XK_Prior}
    while True:
        show()
        d.flush()
        select.select([d.fileno()], [], [], 0.1)
        while d.pending_events():
            e = d.next_event()
            if e.type == X.ClientMessage and e.data[1][0] == delete:
                return
            if e.type == X.ConfigureNotify and (e.width, e.height) != (W, H):
                W, H = e.width, e.height
                pix[0] = win.create_pixmap(W, H, screen.root_depth)
            elif e.type == X.ButtonPress:
                page = (page + (-1 if e.detail == 4 else 1)) % len(PAGES) if e.detail in (1, 4, 5) else page
            elif e.type == X.KeyPress:
                key = d.keycode_to_keysym(e.detail, 0)
                if key in (XK.XK_Escape, ord("q")):
                    return
                if key in NEXT or key in BEFORE:
                    page = (page + (1 if key in NEXT else -1)) % len(PAGES)
                elif key in (XK.XK_F1, XK.XK_F2) and time.monotonic() - pressed_at.get(key, 0.0) < 0.5:
                    pressed_at[key] = time.monotonic()  # (the same press, repeating)
                elif key == XK.XK_F1:  # A: the readings held still, or let go
                    pressed_at[key] = time.monotonic()
                    held = None if held is not None else dict(seen or {})
                elif key == XK.XK_F2:  # B: this is level; these are the most
                    pressed_at[key] = time.monotonic()
                    r = seen or {}
                    if PAGES[page] == "Level" and "down" in r and lying(r["down"]) and size(r["down"]) > 0.2:
                        n = size(r["down"])
                        level = (0.0, 0.0) if level != (0.0, 0.0) else (r["down"][0] / n, r["down"][1] / n)
                    most[:] = [0.0, 0.0, 0.0]


def level_run():
    """Settings, Controls, Level: after the Yes the thing is laid FACE DOWN on a level table (nobody can see the
    panel then: a short click says it has begun to measure, a long one that it is done, two short that half a
    minute passed and it never lay face down and still). Two seconds of the chip's own force (`raw force`), each
    axis steady to a hundredth of a g, and what that says of the chip is kept (LEVEL; level_of has the sum): the
    desktop hands it to Hubba, and from then on down is down for every reader. What it is at is the one line of the
    file `leveling` in the run folder, for the Settings row."""
    import json

    def says(words):
        with open(RUN + "/leveling.new", "w") as f:  # (NOT `level`: that file is Hubba's own, the panel's brightness as it stands)
            f.write(words + "\n")
        os.replace(RUN + "/leveling.new", RUN + "/leveling")

    def tell(lines):  # to Hubba: the `say` file, written whole
        with open(RUN + "/say.new", "w") as f:
            f.write(lines + "\n")
        os.replace(RUN + "/say.new", RUN + "/say")

    end, got, began = time.monotonic() + 30, [], False
    while time.monotonic() < end:
        try:
            r = read_motion(open(RUN + "/motion").read()) if time.time() - os.stat(RUN + "/motion").st_mtime < STALE_S else {}
        except OSError:
            r = {}
        if "force" not in r:
            says("no chip" if "down" not in r else "old hubba")  # (a Hubba of before 2026-12-28 has no `raw force` line)
            return tell("click 8 70 8")
        if r["down"][2] > 0.9 * size(r["down"]):  # face down
            got.append((time.monotonic(), r["force"]))
            got = [g for g in got if time.monotonic() - g[0] <= 2.0]
            steady = len(got) >= 30 and all(max(g[1][a] for g in got) - min(g[1][a] for g in got) < 0.03 for a in range(3))
            if steady and got[-1][0] - got[0][0] > 1.8:
                mean = tuple(sum(g[1][a] for g in got) / len(got) for a in range(3))
                try:
                    known = json.load(open(IRON))["force"]["zero"]  # (iron.py's, from a turning every way)
                except (OSError, ValueError, KeyError, TypeError):
                    known = None
                zero, lean = level_of(mean, known)
                with open(LEVEL + ".new", "w") as f:
                    f.write("%.4f %.4f %.4f\naxes chip\nlean %s\n" % (tuple(zero) + (" ".join("%.6f" % v for row in lean for v in row),)))
                os.replace(LEVEL + ".new", LEVEL)
                says("done")
                return tell("click 70")
            if not began:
                began = True
                tell("click 8")
            says("hold still")
        else:
            got, began = [], False
            says("face down %d" % max(0, round(end - time.monotonic())))
        time.sleep(0.04)
    says("not still")
    tell("click 8 70 8")


if __name__ == "__main__":
    if "--check" in sys.argv:
        check()
    elif "--level" in sys.argv:
        level_run()
    else:
        try:
            main()
        except Exception as gone_away:  # the X server stopped under it: that is the end, and nothing to say
            if type(gone_away).__name__ != "ConnectionClosedError":
                raise
