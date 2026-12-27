# Where the panel's black PCB ends against the bright rim, on each of its four sides: edge points, a line through
# each side, how straight (the lens), and the four corners. Pixels of panel.jpg.
import sys
from PIL import Image
im = Image.open(sys.argv[1]).convert("L")
W, H = im.size
px = im.load()

def edge_along(fixed, lo, hi, step, vertical):
    """Walk from lo to hi along one line; return where brightness falls most steeply from bright rim to dark board
    (or rises, whichever way step goes: we look for the biggest drop over 4 px going inward)."""
    best, at = 0, None
    get = (lambda t: px[t, fixed]) if not vertical else (lambda t: px[fixed, t])
    rng = range(lo, hi, step)
    vals = [get(t) for t in rng]
    for i in range(3, len(vals) - 3):
        d = sum(vals[i - 3:i]) - sum(vals[i:i + 3])  # bright before, dark after
        if d > best: best, at = d, list(rng)[i]
    return at, best / 3

def fit_line(pts):  # least squares through (u, v): v = a + b u; returns a, b, worst and rms residual
    n = len(pts); su = sum(p[0] for p in pts); sv = sum(p[1] for p in pts)
    suu = sum(p[0] ** 2 for p in pts); suv = sum(p[0] * p[1] for p in pts)
    b = (n * suv - su * sv) / (n * suu - su * su); a = (sv - b * su) / n
    res = [p[1] - a - b * p[0] for p in pts]
    return a, b, res

def side(name, pts_uv):
    # drop wild points (wires over the edge) twice, then report
    pts = pts_uv
    for _ in range(3):
        a, b, res = fit_line(pts)
        s = sorted(abs(r) for r in res)[len(res) // 2] * 1.5 + 1.0
        pts = [p for p, r in zip(pts, res) if abs(r) <= max(2.5, 2 * s)]
    a, b, res = fit_line(pts)
    rms = (sum(r * r for r in res) / len(res)) ** 0.5
    # a bow: mean residual of the middle third less the mean of the outer thirds
    us = sorted(p[0] for p in pts); lo3, hi3 = us[len(us) // 3], us[2 * len(us) // 3]
    mid = [r for p, r in zip(pts, res) if lo3 <= p[0] <= hi3]; out = [r for p, r in zip(pts, res) if not lo3 <= p[0] <= hi3]
    print(f"{name}: {len(pts)}/{len(pts_uv)} points, v = {a:.2f} + {b:.5f} u, rms {rms:.2f} px, bow {sum(mid)/len(mid) - sum(out)/len(out):+.2f} px")
    return a, b

# top: walk down each column from y=40 to 330; left: walk right from x=20 to 250; and so on.
top = [(x, edge_along(x, 60, 330, 1, True)) for x in range(150, 1400, 12)]
bot = [(x, edge_along(x, 1680, 1480, -1, True)) for x in range(200, 1400, 12)]
lef = [(y, edge_along(y, 20, 260, 1, False)) for y in range(250, 1550, 12)]
rig = [(y, edge_along(y, 1530, 1330, -1, False)) for y in range(250, 1550, 12)]
keep = lambda L: [(u, e[0]) for u, e in L if e[0] is not None and e[1] > 25]
T = side("top   ", keep(top)); B = side("bottom", keep(bot)); L = side("left  ", keep(lef)); R = side("right ", keep(rig))
def cross(h, v):  # h: y = a + b x ; v: x = c + d y
    a, b = h; c, d = v
    y = (a + b * c) / (1 - b * d); return (c + d * y, y)
for n, c in (("top left", cross(T, L)), ("top right", cross(T, R)), ("bottom right", cross(B, R)), ("bottom left", cross(B, L))):
    print(f"{n}: {c[0]:.1f} {c[1]:.1f}")
