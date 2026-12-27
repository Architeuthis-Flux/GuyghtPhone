# Edge points of the panel in panel.jpg, for two rectangles: "inner", where the black board ends against the white
# rim, and "outer", where the white rim ends against the desk. Written to edges.json, a list of (x, y) a side.
import json
from PIL import Image
im = Image.open("panel.jpg").convert("L"); px = im.load()
INNER = {"top": (158.66, -0.03936), "bottom": (1598.52, 0.00709), "left": (73.88, 0.04252), "right": (1421.74, -0.00515)}  # edges.py's lines

def step_at(get, ts):  # where brightness falls most, walking ts in order: bright before, dark after
    vals = [get(t) for t in ts]; best, at = 0, None
    for i in range(3, len(vals) - 3):
        d = sum(vals[i - 3:i]) - sum(vals[i:i + 3])
        if d > best: best, at = d, i
    if at is None: return None, 0
    # to a fraction of a pixel: where the walk crosses halfway between the two levels
    hi, lo = sum(vals[at - 3:at]) / 3, sum(vals[at:at + 3]) / 3; mid = (hi + lo) / 2
    for i in range(at - 3, at + 3):
        if vals[i] >= mid > vals[i + 1]: return ts[i] + (ts[i + 1] - ts[i]) * (vals[i] - mid) / (vals[i] - vals[i + 1]), best / 3
    return ts[at], best / 3

out = {"inner": {}, "outer": {}}
for side, (a, b) in INNER.items():
    horiz = side in ("top", "bottom"); sign = 1 if side in ("top", "left") else -1  # +1: the panel is towards bigger numbers
    inner, outer = [], []
    for u in range(200 if horiz else 260, 1400 if horiz else 1540, 8):
        e = a + b * u
        get = (lambda t: px[u, int(t)]) if horiz else (lambda t: px[int(t), u])
        # inner: from the rim into the board
        ts = [int(e - sign * 14) + sign * k for k in range(28)]
        t, d = step_at(get, ts)
        if t is not None and d > 25: inner.append((u, t) if horiz else (t, u))
        # outer: from the rim out to the desk (bright rim first, then whatever is outside)
        ts = [int(e - sign * 8) - sign * k for k in range(40)]
        t, d = step_at(get, ts)
        if t is not None and d > 12: outer.append((u, t) if horiz else (t, u))
    out["inner"][side], out["outer"][side] = inner, outer
    print(side, len(inner), "inner,", len(outer), "outer points")
json.dump(out, open("edges.json", "w"))
