#!/usr/bin/env python3
"""Iron: the involved calibration of the compass and the sixteen sensors against one another, asked for by hand
(Kevin, 2026-12-28: "let me trigger a more involved hard and soft iron calibration. using the magnetometer array
and the compass"). Settings, Magnets, "Iron calibrate" starts it (`--run`); nothing here draws.

WHAT IT IS GIVEN: a minute of the thing turned every way with the probe FAR AWAY. All that changes at any sensor is
then how the EARTH's field lies in the thing, and that is one field for all of them. Kept meanwhile:
  - the compass (the tilt chip's: ../tilt.h) EXACTLY AS THE CHIP READS IT, in the chip's own axes (the `motion`
    file's "raw field"), each new reading with this program's steady clock. Not the file's "field", which is in the
    picture's axes: Auto rotate turns those half round with the picture, twice in Kevin's first minute, and the
    compass's own 40 uT was then the other way about ("it says magnet near even though it isnt");
  - every reading of the sixteen (Hubba's own log, "fit log N": `tmag.log`, a row a round with the same clock).

WHAT IT FINDS:
  1. THE COMPASS. Its readings lie on an ellipsoid: the middle is the thing's OWN field there (hard iron: the chip's
     zero, magnets and steel that turn with the thing), and how far it is from a ball is what steel about it does to
     the earth's field (soft iron), with the chip's axes reading unalike. `ellipsoid()`: the middle c and the
     SYMMETRIC matrix W that makes a ball of it, so that W (reading - c) is the earth's field. (Symmetric: any other
     root of the same ellipsoid turns the field as well, and nothing in the compass alone says by how much.)
  2. EACH OF THE SIXTEEN, against that. A sensor's reading is its own zero and its own three by three of the earth's
     field: reading = o + A field, twelve numbers a sensor, by least squares (`regress`). o is the sensor's zero
     with NO earth in it (a zero taken the usual way has the earth's field as the thing then lay); A's rows are how
     much each of its axes reads and which way it points. A uniform field tells a gain from a place, which the fit's
     own audit of a sensor against a magnet cannot (locator/MagArray.h, gainTrim).
  3. THE COMPASS'S TURN. What the sixteen A have in common is how the compass's axes lie against the array's: its
     nearest whole turn is the wiring's (which axis is which), and what is left over is the chip not lying square
     behind the panel, in degrees. A compass turned so is wrong by that much at every bearing, and no turning of
     the thing in the earth's field alone can find it.
The compass's reading comes a little late (a round of Hubba's, its file, this program's look): one lag for the
whole recording, the one at which the sixteen follow the compass best.

WHAT IS KEPT (all in the home folder; nothing of Hubba's data folder, nothing of the settings file):
    ~/.guyghtos-compass     "cx cy cz field rms w11 .. w33", then "axes chip": the desktop hands c and W to Hubba
                            (probe.py's kept_levers), which takes c off every reading and puts it through W
                            (../tilt.h); motion.py's Compass page no longer sets itself by a sphere
    ~/.guyghtos-iron        all of it, JSON. Of it the desktop hands Hubba `lean` (how the chip lies against the
                            panel: the force, the rate of turn and the field are all turned by it) and, where
                            Settings' "Compass in fit" is on, `map` and `size` (the compass's word on the earth's
                            field for the fit: ../fit.cpp's earth_round)
    ~/iron-calibration.txt  the same for a reader
    ~/hubba-iron-tmag.log, ~/hubba-iron-motion.log   the recording itself, to be solved again elsewhere

    python3 iron.py --run            the whole of it; what it is at is the one line of the file `iron` in the run folder
    python3 iron.py --solve TMAG MOTION [--keep]   a recording solved again (prints; keeps only with --keep)
    python3 iron.py --forget         back to the compass setting itself
    python3 iron.py --check
"""
import json, math, os, sys, time

RUN = os.environ.get("HUBBA_RUN", "/run/hubba")
HOME = os.path.expanduser("~")
COMPASS = os.environ.get("HUBBA_COMPASS") or HOME + "/.guyghtos-compass"
IRON = os.environ.get("HUBBA_IRON") or HOME + "/.guyghtos-iron"
STATUS = os.environ.get("HUBBA_STATUS", "/tmp/hubba-status")
SECONDS = 60          # of turning
EARTH_UT = (25.0, 65.0)
SIDES = 12            # of the ball's 24 patches the compass must have seen the field from
TURN = [270] * 8 + [90] * 8  # ../tmag_pins.h's: how each part lies, for its own axes to become the fit's


def to_fit(x, y, z, turn):
    """A part's own reading in the fit's axes: ../tmag.h's to_array, then ../fit.cpp's tmag_round (-x, y, -z)."""
    a = math.radians(turn)
    c, s = math.cos(a), math.sin(a)
    return -(x * c - y * s), x * s + y * c, z


# ---- the little of matrices this needs (the board has no numpy) ----
def gauss(a, b):
    """a x = b: a square, b a list of right-hand columns as rows of equal length -> x likewise, or None."""
    n = len(a)
    m = [list(a[i]) + list(b[i]) for i in range(n)]
    for i in range(n):
        best = max(range(i, n), key=lambda k: abs(m[k][i]))
        if abs(m[best][i]) < 1e-300:
            return None
        m[i], m[best] = m[best], m[i]
        for k in range(n):
            if k != i and m[k][i]:
                share = m[k][i] / m[i][i]
                m[k] = [u - share * v for u, v in zip(m[k], m[i])]
    return [[v / m[i][i] for v in m[i][n:]] for i in range(n)]


def eig3(sym):
    """A symmetric 3x3 -> (its three values, the matrix whose COLUMNS are their vectors): Jacobi's turns."""
    a = [list(row) for row in sym]
    v = [[1.0 if i == j else 0.0 for j in range(3)] for i in range(3)]
    for _ in range(60):
        p, q = max(((0, 1), (0, 2), (1, 2)), key=lambda pq: abs(a[pq[0]][pq[1]]))
        if abs(a[p][q]) <= 1e-15 * (abs(a[0][0]) + abs(a[1][1]) + abs(a[2][2])):
            break
        t = 0.5 * math.atan2(2 * a[p][q], a[q][q] - a[p][p])
        c, s = math.cos(t), math.sin(t)
        for k in range(3):
            a[k][p], a[k][q] = c * a[k][p] - s * a[k][q], s * a[k][p] + c * a[k][q]
        for k in range(3):
            a[p][k], a[q][k] = c * a[p][k] - s * a[q][k], s * a[p][k] + c * a[q][k]
        for k in range(3):
            v[k][p], v[k][q] = c * v[k][p] - s * v[k][q], s * v[k][p] + c * v[k][q]
    return [a[0][0], a[1][1], a[2][2]], v


def mul(a, b):
    return [[sum(a[i][k] * b[k][j] for k in range(len(b))) for j in range(len(b[0]))] for i in range(len(a))]


def tr(a):
    return [list(col) for col in zip(*a)]


def apply(m, v):
    return tuple(sum(m[i][k] * v[k] for k in range(3)) for i in range(3))


def of_values(sym, f):
    """f of a symmetric matrix: the same vectors, f of each value."""
    vals, vec = eig3(sym)
    return mul(mul(vec, [[f(vals[i]) if i == j else 0.0 for j in range(3)] for i in range(3)]), tr(vec))


def det3(m):
    return (m[0][0] * (m[1][1] * m[2][2] - m[1][2] * m[2][1]) - m[0][1] * (m[1][0] * m[2][2] - m[1][2] * m[2][0])
            + m[0][2] * (m[1][0] * m[2][1] - m[1][1] * m[2][0]))


def polar(a):
    """a = u p: u the nearest matrix that only turns (or turns and mirrors), p symmetric (the stretch)."""
    p = of_values(mul(tr(a), a), lambda v: math.sqrt(max(v, 1e-300)))
    return mul(a, of_values(p, lambda v: 1 / v)), p


# ---- 1: the compass ----
def ellipsoid(points):
    """The ellipsoid nearest a cloud of readings -> (its middle c, the symmetric W of determinant 1 that makes a
    ball of it, the ball's radius, how far off it the readings lie: rms, its three half-axes), or None where the
    readings are of no ellipsoid (too few, in a plane, or a saddle)."""
    n = len(points)
    if n < 60:
        return None
    mid = [sum(p[a] for p in points) / n for a in range(3)]
    scale = math.sqrt(sum(sum((p[a] - mid[a]) ** 2 for a in range(3)) for p in points) / n) or 1.0
    dd = [[0.0] * 9 for _ in range(9)]
    d1 = [0.0] * 9
    for p in points:  # x'Qx + 2 g.x = 1, a line in Q's six and g's three
        x, y, z = ((p[a] - mid[a]) / scale for a in range(3))
        row = (x * x, y * y, z * z, 2 * x * y, 2 * x * z, 2 * y * z, 2 * x, 2 * y, 2 * z)
        for i in range(9):
            d1[i] += row[i]
            ri = row[i]
            di = dd[i]
            for j in range(i, 9):
                di[j] += ri * row[j]
    for i in range(9):
        for j in range(i):
            dd[i][j] = dd[j][i]
    v = gauss(dd, [[x] for x in d1])
    if not v:
        return None
    v = [x[0] for x in v]
    q = [[v[0], v[3], v[4]], [v[3], v[1], v[5]], [v[4], v[5], v[2]]]
    c = gauss(q, [[-v[6]], [-v[7]], [-v[8]]])
    if not c:
        return None
    c = [x[0] for x in c]
    k = 1 + sum(c[i] * q[i][j] * c[j] for i in range(3) for j in range(3))
    vals, _ = eig3(q)
    if k <= 0 or min(vals) <= 0:
        return None
    w0 = of_values([[x / k for x in row] for row in q], math.sqrt)  # |w0 (x - c)| = 1
    size = det3(w0) ** (1 / 3)
    w = [[x / size for x in row] for row in w0]
    radius = scale / size
    middle = tuple(mid[a] + scale * c[a] for a in range(3))
    off = [math.sqrt(sum(u * u for u in apply(w, tuple(p[a] - middle[a] for a in range(3))))) - radius for p in points]
    axes = sorted(scale / math.sqrt(x / k) for x in vals)
    return middle, w, radius, math.sqrt(sum(e * e for e in off) / n), axes


# ---- 2: each of the sixteen against it ----
def regress(times, rows, stamps, field, lag, step=1, stray=None):
    """Each sensor's reading = o + A field, the field being the compass's at that row's time (between its two
    readings either side, `lag` later by the compass's clock) -> (per sensor: o, A, the rms left over, rows used),
    the sum of all that is left over, squared."""
    n = len(rows[0]) // 3
    xx = [0.0] * 10  # of all rows; and per sensor of the rows it gave no reading in
    gone = [[0.0] * 10 for _ in range(n)]
    xy = [[0.0] * 12 for _ in range(n)]
    yy, used = [0.0] * n, [0] * n
    j, last, total = 0, len(stamps) - 2, 0
    for r in range(0, len(times), step):
        t = times[r] + lag
        if t < stamps[0] or t >= stamps[-1]:
            continue
        while j < last and stamps[j + 1] <= t:
            j += 1
        if stray and (stray[j] or stray[j + 1]):  # (the compass was not reading the earth's field just then)
            continue
        f = (t - stamps[j]) / (stamps[j + 1] - stamps[j])
        a, b = field[j], field[j + 1]
        x0, x1, x2 = a[0] + f * (b[0] - a[0]), a[1] + f * (b[1] - a[1]), a[2] + f * (b[2] - a[2])
        p = (x0 * x0, x0 * x1, x0 * x2, x0, x1 * x1, x1 * x2, x1, x2 * x2, x2, 1.0)
        for k in range(10):
            xx[k] += p[k]
        total += 1
        row = rows[r]
        for i in range(n):
            y0 = row[3 * i]
            if y0 != y0:  # (no reading of this one this round)
                g = gone[i]
                for k in range(10):
                    g[k] += p[k]
                continue
            y1, y2 = row[3 * i + 1], row[3 * i + 2]
            s = xy[i]
            s[0] += x0 * y0; s[1] += x1 * y0; s[2] += x2 * y0; s[3] += y0
            s[4] += x0 * y1; s[5] += x1 * y1; s[6] += x2 * y1; s[7] += y1
            s[8] += x0 * y2; s[9] += x1 * y2; s[10] += x2 * y2; s[11] += y2
            yy[i] += y0 * y0 + y1 * y1 + y2 * y2
            used[i] += 1
    out, left = [], 0.0
    for i in range(n):
        m = [xx[k] - gone[i][k] for k in range(10)]
        full = [[m[0], m[1], m[2], m[3]], [m[1], m[4], m[5], m[6]], [m[2], m[5], m[7], m[8]], [m[3], m[6], m[8], m[9]]]
        got = gauss(full, [[xy[i][4 * a + k] for a in range(3)] for k in range(4)]) if used[i] > 50 else None
        if not got:
            out.append(None)
            continue
        rss = max(0.0, yy[i] - sum(got[k][a] * xy[i][4 * a + k] for a in range(3) for k in range(4)))
        left += rss
        out.append(([got[3][a] for a in range(3)], [[got[k][a] for k in range(3)] for a in range(3)], math.sqrt(rss / max(1, 3 * used[i] - 12)), used[i]))
    return out, left


def best_lag(times, rows, stamps, field, stray=None):
    """The one lag at which the sixteen follow the compass best -> (seconds, is it a clear one). Looked for over
    every fifth row, a fiftieth of a second apart, then between the best three."""
    lags = [k * 0.02 for k in range(-3, 14)]
    left = [regress(times, rows, stamps, field, lag, 5, stray)[1] for lag in lags]
    k = min(range(len(lags)), key=lambda i: left[i])
    if k in (0, len(lags) - 1):
        return 0.06, False
    a, b, c = left[k - 1], left[k], left[k + 1]
    bend = a - 2 * b + c
    return lags[k] + (0.01 * (a - c) / bend if bend > 0 else 0.0), max(left[0], left[-1]) > 1.003 * b


def nearest_whole(u):
    """The whole turn nearest a matrix: each row's biggest, as 1 or -1 (which axis is which, and which way)."""
    out = [[0.0] * 3 for _ in range(3)]
    for i in range(3):
        k = max(range(3), key=lambda j: abs(u[i][j]))
        out[i][k] = 1.0 if u[i][k] > 0 else -1.0
    return out


# ---- the whole of it ----
def read_tmag(path):
    """Hubba's log -> (each T row's time in seconds, its sixteen readings in the FIT's axes, mT: nan where none)."""
    times, rows = [], []
    turned = [(math.cos(math.radians(t)), math.sin(math.radians(t))) for t in TURN]
    for line in open(path):
        w = line.split()
        if len(w) != 2 + 3 * len(TURN) or w[0] != "T":
            continue
        v = [float(x) for x in w[2:]]
        row = []
        for i, (c, s) in enumerate(turned):
            x, y, z = v[3 * i], v[3 * i + 1], v[3 * i + 2]
            row += (-(x * c - y * s), x * s + y * c, z)
        times.append(float(w[1]))
        rows.append(row)
    return times, rows


def read_motion_log(path):
    """This program's own recording of the `motion` file -> [(time, the compass as the chip read it, the force
    likewise, both in the chip's axes; the rate of turn)]."""
    out = []
    for line in open(path):
        w = line.split()
        if len(w) >= 10:
            v = [float(x) for x in w[:10]]
            out.append((v[0], tuple(v[1:4]), tuple(v[4:7]), tuple(v[7:10])))
    return out


def compass_fit(readings):
    """The compass's readings of a turning -> ((its own field c, the matrix w, the earth's field's size, what is
    left over, the half-axes, "ball" or "ellipsoid", the ball's numbers, the ellipsoid's or None, how many places
    the readings lie in), None), or (None, why not)."""
    # The compass's readings, ONE FOR EVERY PLACE THEY LIE IN (motion.py's thinned: a thing that lay still for half
    # the minute has half its readings in one place, and a fit of them all fits that place). As a ball first: four
    # numbers, which a hand's turning always settles. As an ellipsoid, nine, only where that is clearly the better
    # of the two (what is left over a fifth less) and no wild one (the long half-axis within 1.3 of the short): on
    # the first real turnings (Kevin, 2026-12-28) an ellipsoid through uneven readings was a third longer one way
    # than the other and its middle 7 uT off, where the readings lie on a ball to 3 %.
    from motion import sides, sphere, thinned
    every = thinned(readings)
    # ...AND WHAT IS NOT THE EARTH'S FIELD IS SET ASIDE. (Kevin's first run, 2026-12-28: "it says magnet near even
    # though it isnt". For two spells of two seconds in the minute the compass alone read 100 to 140 uT off, the
    # sixteen all the while on their ball to 3 uT and the nearest of them, S1, 9 uT off: something small and close
    # to the chip, for a moment. 58 readings of 757, and the ball through all of them had its middle 28 uT out.)
    # The ball of the best four fifths, again and again until those are the same four fifths; then every reading
    # within 6 uT of it (or four times what those lie off it) is of the earth's field, and the rest are not.
    keep, round_one = every, None
    for _ in range(30):
        round_one = sphere(keep)
        if not round_one:
            return None, "not all ways"
        off = sorted((abs(math.dist(p, round_one[0]) - round_one[1]), p) for p in every)
        best = [p for _, p in off[: max(20, len(every) * 4 // 5)]]
        if set(best) == set(keep):
            break
        keep = best
    near = max(6.0, 4 * round_one[2])
    points = [p for p in every if abs(math.dist(p, round_one[0]) - round_one[1]) <= near]
    round_one = sphere(points)
    if not round_one or len(points) < 0.75 * len(every):  # (a quarter of the places and more not on any ball: that is a magnet about, all through)
        return None, "magnet near"
    one = [[1.0, 0.0, 0.0], [0.0, 1.0, 0.0], [0.0, 0.0, 1.0]]
    c, w, radius, rms, axes, shape = round_one[0], one, round_one[1], round_one[2], [round_one[1]] * 3, "ball"
    as_ball = {"offset": list(c), "field": radius, "rms": rms}
    long_one = ellipsoid(points)
    as_ellipsoid = long_one and {"offset": list(long_one[0]), "field": long_one[2], "rms": long_one[3], "axes": long_one[4]}
    if long_one and long_one[3] < 0.8 * rms and long_one[4][2] < 1.3 * long_one[4][0] and sides(points, long_one[0]) >= SIDES:
        c, w, radius, rms, axes = long_one
        shape = "ellipsoid"
    if sides(points, c) < SIDES:  # (seen from half the way round, at the least: motion.py's sides has what less than that is worth)
        return None, "not all ways"
    if not EARTH_UT[0] <= radius <= EARTH_UT[1] or rms > radius / 10:
        return None, "magnet near"
    return (c, w, radius, rms, axes, shape, as_ball, as_ellipsoid, len(points), max(6.0, 4 * rms)), None


def solve(times, rows, motion):
    """-> (what was found: a dict, None) or (None, why not, in a few words for the Settings row)."""
    new = [m for i, m in enumerate(motion) if i == 0 or m[1] != motion[i - 1][1]]  # the compass's own readings: where it changed
    if len(new) < 300 or len(times) < 2000:
        return None, "too short"
    fitted, why = compass_fit([m[1] for m in new])
    if not fitted:
        return None, why
    c, w, radius, rms, axes, shape, as_ball, as_ellipsoid, places, near = fitted
    stamps = [m[0] for m in new]
    through = [apply(w, tuple(m[1][a] - c[a] for a in range(3))) for m in new]
    stray = [abs(math.sqrt(sum(v * v for v in u)) - radius) > near for u in through]  # the compass's readings that are not of the earth's field: the sixteen are not held against those
    spells = []  # ...and when, for a reader: [from, to] in seconds of the recording
    for k, is_stray in enumerate(stray):
        if is_stray and spells and stamps[k] - spells[-1][1] < 0.5:
            spells[-1][1] = stamps[k]
        elif is_stray:
            spells.append([stamps[k], stamps[k]])
    spells = [[round(a - stamps[0], 1), round(b - stamps[0], 1)] for a, b in spells]
    field = [tuple(v / 1000 for v in u) for u in through]  # mT, as the sixteen read
    # THE FORCE'S ZERO: turned every way, what the chip's force reads lies on a ball of one g about what it reads that
    # is no force (as the compass's does about the thing's own field). A hand's turning shakes it (0.05 g off the ball
    # on Kevin's two runs of 2026-12-28) and the middle is right all the same: -0.037 -0.008 -0.014 and -0.037 -0.012
    # -0.015 g. For the level (motion.py's level_of), which one pose cannot split into a zero and a lean. Left out: the
    # spells the compass was strange in (in a recording of before the chip's own lines that is the picture turned,
    # and its force with it), and what is not near one g at all (a knock).
    from motion import sides, sphere, thinned
    aside = [(a + stamps[0] - 0.3, b + stamps[0] + 0.3) for a, b in spells]
    pull = thinned([m[2] for m in motion if 0.85 < math.sqrt(sum(v * v for v in m[2])) < 1.15 and not any(a <= m[0] <= b for a, b in aside)], 0.08)
    ball = sphere(pull)
    force = {"zero": list(ball[0]), "size": ball[1], "rms": ball[2], "places": len(pull)} if ball and sides(pull, ball[0]) >= SIDES and 0.9 < ball[1] < 1.1 else None
    lag, clear = best_lag(times, rows, stamps, field, stray)
    sensors, _ = regress(times, rows, stamps, field, lag, 1, stray)
    have = [s for s in sensors if s]
    if len(have) < 8:
        return None, "sensors silent"
    common = [[sum(s[1][i][j] for s in have) / len(have) for j in range(3)] for i in range(3)]
    u, _ = polar(common)
    whole = nearest_whole(u)
    small = mul(tr(whole), u)  # what is left of the turn once the axes are named: the array's field = whole . small . compass's. THE CHIP'S LEAN: what it reads -> what it would read lying square
    over = mul(common, tr(small))  # the compass made square (Hubba does: lean x ball x (reading - own)) -> the earth's field as an average sensor reads it
    turn = [math.degrees(math.atan2(small[2][1] - small[1][2], small[1][1] + small[2][2])),
            math.degrees(math.atan2(small[0][2] - small[2][0], small[0][0] + small[2][2])),
            math.degrees(math.atan2(small[1][0] - small[0][1], small[0][0] + small[1][1]))]
    return {"compass": {"offset": list(c), "matrix": w, "field": radius, "rms": rms, "axes": list(axes), "readings": len(new), "places": places, "aside": sum(stray), "aside_at": spells,
                        "shape": shape, "ball": as_ball, "ellipsoid": as_ellipsoid},
            "lag": lag, "lag_clear": clear, "rounds": len(times),
            "common": common, "whole": whole, "mirror": det3(u) < 0, "turn": turn, "axes": "chip",
            "lean": small, "map": [[v / 1000 for v in row] for row in over], "size": [radius, rms],  # (lean and map: as the sixteen have the chip lying; the desktop hands Hubba the level's lean, from the force, and makes the map for that one from `common`: probe.py)
            "force": force,
            "sensors": [None if not s else {"zero": s[0], "matrix": s[1], "rms": s[2], "rounds": s[3],
                                            "gain": [math.sqrt(sum(x * x for x in s[1][a])) for a in range(3)]} for s in sensors]}, None


def report(r):
    c = r["compass"]
    e = c.get("ellipsoid")
    out = ["Iron calibration, %s" % r.get("when", ""), "",
           "The compass (%d readings in %d places), taken as %s:" % (c["readings"], c.get("places", 0), "an ELLIPSOID" if c.get("shape") == "ellipsoid" else "a BALL"),
           "  its own field (hard iron)  %+.1f %+.1f %+.1f uT" % tuple(c["offset"]),
           "  the earth's field          %.1f uT, the readings %.1f uT off it" % (c["field"], c["rms"]),
           "  set aside                  %d readings that were not the earth's field%s" % (c.get("aside", 0), "".join(", %.0f to %.0f s" % tuple(x) for x in c.get("aside_at", [])[:6])),
           "  as a ball                  middle %+.1f %+.1f %+.1f, radius %.1f, %.2f uT off" % (tuple(c["ball"]["offset"]) + (c["ball"]["field"], c["ball"]["rms"])) if c.get("ball") else "",
           "  as an ellipsoid            no ellipsoid in them" if not e else
           "  as an ellipsoid            middle %+.1f %+.1f %+.1f, half-axes %.1f %.1f %.1f, %.2f uT off" % (tuple(e["offset"]) + tuple(e["axes"]) + (e["rms"],)),
           "  (soft iron is the half-axes being unalike; the ellipsoid is taken only where it leaves a fifth less over than the ball)",
           "  the matrix the readings go through:"] + ["    %+.3f %+.3f %+.3f" % tuple(row) for row in c["matrix"]] + [
           "", "The force: " + ("not turned every way enough to say" if not r.get("force") else "what it reads that is no force (its zero error) %+.4f %+.4f %+.4f g; one g reads %.3f; %.3f g off the ball in %d places (a hand's turning)" % (tuple(r["force"]["zero"]) + (r["force"]["size"], r["force"]["rms"], r["force"]["places"]))),
           "", "The sixteen against the compass (%d rounds, the compass %.0f ms late%s):" % (r["rounds"], 1000 * r["lag"], "" if r["lag_clear"] else ", NOT a clear lag"),
           "  the array's axes are the chip's so%s:" % (", in a mirror" if r["mirror"] else "")] + ["    %+.0f %+.0f %+.0f" % tuple(row) for row in r["whole"]] + [
           "  and beyond that the chip leans against the array by",
           "    %+.1f degrees about its own x, %+.1f about its y, %+.1f about its z" % tuple(r["turn"]),
           "", "  each sensor: its zero with no earth in it (mT, the fit's axes), what each axis reads of the", "  earth's field (1.00: as the compass does), what is left over a reading (mT)"]
    for i, s in enumerate(r["sensors"]):
        out.append("  S%-2d silent" % (i + 1) if not s else "  S%-2d  zero %+.4f %+.4f %+.4f   reads %.2f %.2f %.2f   left %.4f" % ((i + 1,) + tuple(s["zero"]) + tuple(s["gain"]) + (s["rms"],)))
    return "\n".join(out) + "\n"


def keep(r):
    c = r["compass"]
    for path, text in ((IRON, json.dumps(r, indent=1) + "\n"), (HOME + "/iron-calibration.txt", report(r)),
                       (COMPASS, " ".join("%.3f" % v for v in list(c["offset"]) + [c["field"], c["rms"]] + [x for row in c["matrix"] for x in row]) + "\naxes chip\n")):
        with open(path + ".new", "w") as f:
            f.write(text)
        os.replace(path + ".new", path)


def forget():
    """Back to the compass setting itself by a sphere: the triggered calibration's files go, and the compass's own
    file keeps only its middle."""
    for path in (IRON, HOME + "/iron-calibration.txt"):
        if os.path.exists(path):
            os.remove(path)
    try:
        words = open(COMPASS).read().split()[:5]
        with open(COMPASS + ".new", "w") as f:
            f.write(" ".join(words) + "\naxes chip\n")
        os.replace(COMPASS + ".new", COMPASS)
    except OSError:
        pass


def says(words):  # what it is at, for the Settings row
    with open(RUN + "/iron.new", "w") as f:
        f.write(words + "\n")
    os.replace(RUN + "/iron.new", RUN + "/iron")


def tell(lines):  # to Hubba: the `say` file, written whole (settings.py's say)
    with open(RUN + "/say.new", "w") as f:
        f.write(lines + "\n")
    os.replace(RUN + "/say.new", RUN + "/say")


def run():
    def fit_line():
        try:
            return next((line for line in open(STATUS).read().splitlines() if line.startswith("fit")), "")
        except OSError:
            return ""
    for left in range(5, 0, -1):
        says("away %d" % left)
        time.sleep(1)
    if "no magnet" not in fit_line():  # the probe is felt (in its holder too: its field there would go into every zero found)
        says("probe away!")
        return tell("click 8 70 8")
    try:
        os.remove(RUN + "/tmag.log")
    except OSError:
        pass
    tell("fit log %d" % (SECONDS * 100))
    motion, was, end = [], None, time.monotonic() + SECONDS + 1.5
    with open(HOME + "/hubba-iron-motion.log", "w") as out:
        while time.monotonic() < end:
            try:
                at, text = time.monotonic(), open(RUN + "/motion").read()
            except OSError:
                text = ""
            if text != was:
                was = text
                got = {" ".join(w[:-3]): w[-3:] for w in (line.split() for line in text.splitlines()) if len(w) >= 4}
                if "raw field" not in got and "field" in got:  # a Hubba of before 2026-12-28: no reading in the chip's own axes
                    says("old hubba")
                    return tell("click 8 70 8")
                if all(k in got for k in ("raw field", "raw force", "spin")) and "beyond" not in text:
                    out.write("%.4f %s %s %s\n" % (at, " ".join(got["raw field"]), " ".join(got["raw force"]), " ".join(got["spin"])))
            says("turn %d" % max(0, round(end - 1.5 - time.monotonic())))
            time.sleep(0.015)
    says("working")
    size = -1
    for _ in range(40):  # Hubba's log is whole when it has stopped growing (its last row is a Z)
        time.sleep(0.25)
        try:
            now = os.path.getsize(RUN + "/tmag.log")
        except OSError:
            now = -2
        if now == size and now > 0:
            break
        size = now
    try:
        with open(RUN + "/tmag.log") as src, open(HOME + "/hubba-iron-tmag.log", "w") as dst:
            dst.write(src.read())
        times, rows = read_tmag(HOME + "/hubba-iron-tmag.log")
    except OSError:
        says("no log")
        return tell("click 8 70 8")
    got, why = solve(times, rows, read_motion_log(HOME + "/hubba-iron-motion.log"))
    if not got:
        says(why)
        return tell("click 8 70 8")
    got["when"] = time.strftime("%Y-%m-%d %H:%M")
    try:
        got["tilt_turn"] = next((line.split("=", 1)[1].strip() for line in open(os.environ.get("DESK_SETTINGS") or HOME + "/.guyghtos") if line.startswith("tilt_turn=")), "4")
    except OSError:
        got["tilt_turn"] = "4"
    keep(got)
    says("done")
    tell("click 70")


def made_up(rnd, seconds, start=100.0, soft=None):
    """A thing made of numbers, turned every way: for the check, and for trying the whole of `run` with no thing.
    The earth's field 45 uT. Its compass: its own field (7, -21, 30) uT, x reading 13 % short and a little of y in
    it, the chip lying 10 degrees round behind the panel, each reading 0.5 uT of noise and seen 70 ms late. Its
    sixteen: each its own zero, its own gains (0.8 to 1.5), a few degrees askew, in the fit's mirror, 19 uT of
    noise a reading; the fourth gives none in a tenth of the rounds.
    -> (what is true of it, [(time, a round's readings in the PARTS' own axes)], [(time seen, the compass as read)])"""
    turn_z = lambda deg: [[math.cos(math.radians(deg)), -math.sin(math.radians(deg)), 0.0], [math.sin(math.radians(deg)), math.cos(math.radians(deg)), 0.0], [0.0, 0.0, 1.0]]
    earth = (22.0, 5.0, -39.0)
    soft = soft or [[0.87, 0.03, 0.0], [0.03, 1.0, 0.01], [0.0, 0.01, 1.02]]
    own, late, chip = (7.0, -21.0, 30.0), 0.07, turn_z(10)
    mirror = [[0.0, -1.0, 0.0], [-1.0, 0.0, 0.0], [0.0, 0.0, 1.0]]  # the fit's axes of the chip's, lying square: a mirror
    zeros = [tuple(rnd.uniform(-0.2, 0.2) for _ in range(3)) for _ in TURN]
    gains = [tuple(rnd.uniform(0.8, 1.5) for _ in range(3)) for _ in TURN]
    skew = [turn_z(rnd.uniform(-6, 6)) for _ in TURN]
    pose = [[1.0, 0.0, 0.0], [0.0, 1.0, 0.0], [0.0, 0.0, 1.0]]
    spin = [1.0, 0.6, -0.8]
    poses, t, dt = [], 0.0, 0.01
    while t < seconds:
        poses.append((t, [row[:] for row in pose]))
        spin = [max(-2.2, min(2.2, v + rnd.gauss(0, 0.08))) for v in spin]  # rad/s, wandering: up to 125 degrees a second an axis
        wx, wy, wz = (v * dt for v in spin)
        pose = polar(mul(pose, [[1.0, -wz, wy], [wz, 1.0, -wx], [-wy, wx, 1.0]]))[0]
        t += dt
    rounds, compass = [], []
    for k, (t, m) in enumerate(poses):
        b = apply(tr(m), earth)  # the earth's field in the thing's axes (the chip's, were it lying square)
        in_fit = apply(mirror, b)
        row = []
        for i, turn in enumerate(TURN):
            f = apply(skew[i], in_fit)
            f = tuple(zeros[i][a] + gains[i][a] * f[a] / 1000 + rnd.gauss(0, 0.019) for a in range(3))
            a = math.radians(turn)  # back into the part's own axes: to_fit's other way
            c, s = math.cos(a), math.sin(a)
            o0, o1 = -f[0], f[1]
            row += (o0 * c + o1 * s, -o0 * s + o1 * c, f[2]) if not (i == 3 and rnd.random() < 0.1) else (float("nan"),) * 3
        rounds.append((start + t, row))
        if k % 8 == 0:  # the compass: every eighth round
            up = apply(soft, apply(chip, b))
            pull = apply(chip, apply(tr(m), (0.0, 0.0, 1.0)))  # the force: one g along what points up, as the chip lies; with what it reads that is none, and a hand's shaking
            compass.append((start + t + late, tuple(own[a] + up[a] + rnd.gauss(0, 0.5) for a in range(3)), tuple(pull[a] + (0.02, -0.01, 0.015)[a] + rnd.gauss(0, 0.04) for a in range(3))))  # (as the chip reads them: its own axes)
    return {"earth": earth, "soft": soft, "own": own, "late": late, "mirror": mirror, "zeros": zeros, "gains": gains}, rounds, compass


def check():
    import random
    rnd = random.Random(5)
    # the matrices
    s = [[4.0, 1.0, 0.5], [1.0, 3.0, 0.2], [0.5, 0.2, 2.0]]
    vals, vec = eig3(s)
    back = mul(mul(vec, [[vals[i] if i == j else 0.0 for j in range(3)] for i in range(3)]), tr(vec))
    assert max(abs(back[i][j] - s[i][j]) for i in range(3) for j in range(3)) < 1e-12
    root = of_values(s, math.sqrt)
    assert max(abs(mul(root, root)[i][j] - s[i][j]) for i in range(3) for j in range(3)) < 1e-12
    x = gauss([[2.0, 1.0], [1.0, 3.0]], [[3.0], [5.0]])
    assert abs(x[0][0] - 0.8) < 1e-12 and abs(x[1][0] - 1.4) < 1e-12 and gauss([[1.0, 2.0], [2.0, 4.0]], [[1.0], [2.0]]) is None
    turn_z = lambda deg: [[math.cos(math.radians(deg)), -math.sin(math.radians(deg)), 0.0], [math.sin(math.radians(deg)), math.cos(math.radians(deg)), 0.0], [0.0, 0.0, 1.0]]
    u, p = polar(mul(turn_z(20), [[1.2, 0.1, 0.0], [0.1, 0.9, 0.0], [0.0, 0.0, 1.5]]))
    assert max(abs(u[i][j] - turn_z(20)[i][j]) for i in range(3) for j in range(3)) < 1e-9
    assert max(abs(a - b) for a, b in zip(to_fit(1, 2, 3, 270), (-2, -1, 3))) < 1e-9  # (270: the fit's x is the part's -y, its y the part's -x)
    assert max(abs(a - b) for a, b in zip(to_fit(1, 2, 3, 90), (2, 1, 3))) < 1e-9
    truth, rounds, compass = made_up(rnd, 40.0)
    mirror, zeros, gains, late, soft, earth = (truth[k] for k in ("mirror", "zeros", "gains", "late", "soft", "earth"))
    times, rows = [t for t, _ in rounds], [row for _, row in rounds]
    motion = [(t, raw, pull, (0.0, 0.0, 0.0)) for t, raw, pull in compass]
    # (rows in the fit's axes, as read_tmag makes them)
    fit_rows = [[v for i in range(len(TURN)) for v in to_fit(row[3 * i], row[3 * i + 1], row[3 * i + 2], TURN[i])] for row in rows]
    got, why = solve(times, fit_rows, motion)
    assert got, why
    c = got["compass"]
    assert max(abs(c["offset"][a] - (7.0, -21.0, 30.0)[a]) for a in range(3)) < 0.6, c["offset"]
    assert c["shape"] == "ellipsoid" and c["ball"]["rms"] > 2 * c["rms"], (c["shape"], c["ball"], c["rms"])  # (13 % short one way: no ball)
    assert abs(c["field"] - 45.3 * det3(soft) ** (1 / 3)) < 0.6 and c["rms"] < 1.0, (c["field"], c["rms"])
    assert abs(c["axes"][0] / c["axes"][2] - 0.87 / 1.02) < 0.03, c["axes"]
    assert abs(got["lag"] - late) < 0.02 and got["lag_clear"], got["lag"]
    assert got["mirror"] and got["whole"] == mirror, got["whole"]
    lean_is = [[math.cos(math.radians(10)), math.sin(math.radians(10)), 0.0], [-math.sin(math.radians(10)), math.cos(math.radians(10)), 0.0], [0.0, 0.0, 1.0]]  # (the chip lies 10 degrees round: what it reads, turned back by as much, is what it would read square)
    assert max(abs(got["lean"][i][j] - lean_is[i][j]) for i in range(3) for j in range(3)) < 0.03 and got["axes"] == "chip" and nearest_whole(got["map"]) == mirror, (got["lean"], got["map"])
    assert max(abs(got["force"]["zero"][a] - (0.02, -0.01, 0.015)[a]) for a in range(3)) < 0.012 and abs(got["force"]["size"] - 1) < 0.01, got["force"]  # (the force's zero error, through a hand's shaking of 0.04 g a reading: to a hundredth)
    assert abs(got["size"][0] - c["field"]) < 1e-9 and 0.0009 < abs(got["map"][0][1]) < 0.0014  # (a mT of the fit's frame for a uT of the compass's: a thousandth, by the sensors' gains)
    assert abs(got["turn"][2] + 10) < 1.5 and abs(got["turn"][0]) < 1.5 and abs(got["turn"][1]) < 1.5, got["turn"]  # (the compass's field is turned 10 degrees: the array's is that much the other way against it)
    scale = c["field"] / math.sqrt(sum(v * v for v in earth))  # (the compass's ball is the earth's field through its own gains: what the sixteen are measured in)
    for i, s in enumerate(got["sensors"]):
        assert max(abs(s["zero"][a] - zeros[i][a]) for a in range(3)) < 0.004, (i, s["zero"], zeros[i])
        assert max(abs(s["gain"][a] * scale - gains[i][a]) for a in range(3)) < 0.06, (i, s["gain"], gains[i])
        assert 0.015 < s["rms"] < 0.024, s["rms"]
    assert got["sensors"][3]["rounds"] < got["sensors"][2]["rounds"]  # (the one that gave no reading in a tenth of the rounds)
    assert "S16" in report(dict(got, when="a check")) and "in a mirror" in report(dict(got, when="a check"))
    # what is not a calibration: a turn flat on a desk; a magnet about
    flat = [(m[0], (m[1][0], m[1][1], 8.0 + rnd.gauss(0, 0.5)), m[2], m[3]) for m in motion]
    assert solve(times, fit_rows, flat)[1] in ("not all ways", "magnet near")
    assert solve(times, fit_rows, [(m[0], tuple(v + (60 if k % 3 == 0 else 0) for v in m[1]), m[2], m[3]) for k, m in enumerate(motion)])[1] == "magnet near"
    assert solve(times[:500], fit_rows[:500], motion)[1] == "too short"
    # something small and close to the chip for two spells of two seconds (100 uT and more on the compass alone): those
    # readings are set aside, said, and the rest is as it was to a hair
    was = got
    spelled = [(m[0], tuple(v + (-120.0 if a == 1 else 40.0 if a == 0 else 0.0) for a, v in enumerate(m[1])) if 110 < m[0] < 112.3 or 117 < m[0] < 119.3 else m[1], m[2], m[3]) for m in motion]
    got, why = solve(times, fit_rows, spelled)
    assert got and 40 < got["compass"]["aside"] < 70 and len(got["compass"]["aside_at"]) == 2, (why, got and got["compass"]["aside"], got and got["compass"]["aside_at"])
    assert max(abs(got["compass"]["offset"][a] - was["compass"]["offset"][a]) for a in range(3)) < 0.3 and abs(got["turn"][2] - was["turn"][2]) < 0.5
    assert max(abs(s["zero"][a] - o["zero"][a]) for s, o in zip(got["sensors"], was["sensors"]) for a in range(3)) < 0.002
    assert was["compass"]["aside"] == 0 and solve(times, fit_rows, [(m[0], tuple(v + (60 if k % 3 == 0 else 0) for v in m[1]), m[2], m[3]) for k, m in enumerate(motion)])[1] == "magnet near"  # (a third of them: no moment's stray)
    # a compass that IS a ball, the thing lying still for most of the minute where the field is 4 uT other (a bench's
    # iron): taken as a ball, its middle right, and never "magnet near"
    truth, rounds, compass = made_up(rnd, 40.0, soft=[[1.0, 0.0, 0.0], [0.0, 1.0, 0.0], [0.0, 0.0, 1.0]])
    first = compass[0][1]
    lain = [(compass[-1][0] + 0.08 * (k + 1), tuple((7.0, -21.0, 30.0)[a] + (first[a] - (7.0, -21.0, 30.0)[a]) * (1 + 4 / 45) + rnd.gauss(0, 0.5) for a in range(3)), compass[0][2]) for k in range(3000)]
    got, why = solve([t for t, _ in rounds], [[v for i in range(len(TURN)) for v in to_fit(row[3 * i], row[3 * i + 1], row[3 * i + 2], TURN[i])] for _, row in rounds],
                     [(t, raw, pull, (0.0, 0.0, 0.0)) for t, raw, pull in compass + lain])
    assert got and got["compass"]["shape"] == "ball" and max(abs(got["compass"]["offset"][a] - (7.0, -21.0, 30.0)[a]) for a in range(3)) < 0.6, (why, got and got["compass"])
    print("iron.py: all of it passed")


if __name__ == "__main__":
    if "--check" in sys.argv:
        check()
    elif "--run" in sys.argv:
        try:
            run()
        except Exception as wrong:  # (the row must not stand at "working" for ever)
            says("failed")
            raise
    elif "--forget" in sys.argv:
        forget()
    elif "--solve" in sys.argv:
        at = sys.argv.index("--solve")
        t0 = time.time()
        times, rows = read_tmag(sys.argv[at + 1])
        got, why = solve(times, rows, read_motion_log(sys.argv[at + 2]))
        print(report(dict(got, when="solved again")) if got else "no calibration: " + why)
        print("(%.1f s)" % (time.time() - t0))
        if got and "--keep" in sys.argv:
            keep(dict(got, when=time.strftime("%Y-%m-%d %H:%M")))
    else:
        print(__doc__)
