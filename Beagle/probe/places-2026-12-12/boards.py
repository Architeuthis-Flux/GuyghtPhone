# The four sensor boards in flat.png (10 px/mm): each board's hole grid (2.54 mm) as a ruler and a frame, and the
# red parts on it. Prints, per board: the grid's pitch both ways and its angle; each part in the board's own grid.
import sys, math, json
from PIL import Image, ImageFilter, ImageChops, ImageDraw
import geo, geo2
S, M = 10, 6
im = Image.open("flat.png").convert("RGB")
grey = im.convert("L")
# a hole: dark in the middle of a bright pad. Surround less centre, big where a hole is.
dog = ImageChops.subtract(grey.filter(ImageFilter.GaussianBlur(7)), grey.filter(ImageFilter.GaussianBlur(2.2)))
D = dog.load(); RGB = im.load()

def flat_of_px(p):  # panel.jpg pixel -> flat.png pixel
    x, y = geo.apply(geo.PX_TO_MM, p); return ((x + geo.WID / 2 + M) * S, (y + geo.LEN / 2 + M) * S)

# rough boxes of the four boards, in panel.jpg pixels as read off the picture: (left, top, right, bottom)
ROUGH = {"left upper": (165, 300, 530, 905), "left lower": (185, 925, 550, 1500), "right upper": (960, 255, 1350, 880), "right lower": (955, 895, 1355, 1500)}

G = grey.load()
RING = [(round(7 * math.cos(k * math.pi / 4)), round(7 * math.sin(k * math.pi / 4))) for k in range(8)]

def holes(box):
    """Holes of the 2.54 mm grid: a dark middle with a bright pad all round. Each (x, y), to a fraction of a pixel."""
    x0, y0, x1, y1 = box; out = []
    for y in range(y0 + 8, y1 - 8):
        for x in range(x0 + 8, x1 - 8):
            v = D[x, y]
            if v < 20 or any(v < D[x + dx, y + dy] for dx in (-2, -1, 0, 1, 2) for dy in (-2, -1, 0, 1, 2)): continue
            ring = sorted(G[x + dx, y + dy] for dx, dy in RING)
            mid = G[x, y]
            if ring[2] < 95 or ring[2] - mid < 50: continue  # six of the eight spots round it are bright pad
            T = (ring[2] + mid) / 2; sw = sx = sy = 0
            for dy in range(-6, 7):
                for dx in range(-6, 7):
                    if dx * dx + dy * dy <= 36:
                        w = max(0, T - G[x + dx, y + dy]); sw += w; sx += w * dx; sy += w * dy
            if sw and math.hypot(sx / sw, sy / sw) < 3: out.append((x + sx / sw, y + sy / sw))
    return out

def lattice(pts, pitch=25.4):
    """Fit x = o + i a + j b to the holes. Grow the grid outward from a hole that has all four neighbours, stepping
    from hole to hole (so a pitch a little off 25.4 cannot walk the far rows off), then least squares over every
    hole within 2.5 px of its place."""
    cell = {}
    for p in pts: cell.setdefault((int(p[0] // 13), int(p[1] // 13)), []).append(p)
    def near(q, gate):
        best = None
        for cx in range(int((q[0] - gate) // 13), int((q[0] + gate) // 13) + 1):
            for cy in range(int((q[1] - gate) // 13), int((q[1] + gate) // 13) + 1):
                for p in cell.get((cx, cy), ()):
                    d = math.hypot(p[0] - q[0], p[1] - q[1])
                    if d < gate and (best is None or d < best[0]): best = (d, p)
        return best and best[1]
    def grow(seed):
        at = {(0, 0): seed}; todo = [(0, 0)]; a, b = (pitch, 0.0), (0.0, pitch)
        while todo:
            i, j = todo.pop(0); p = at[(i, j)]
            for di, dj in ((1, 0), (-1, 0), (0, 1), (0, -1)):
                k = (i + di, j + dj)
                if k in at: continue
                back = at.get((i - di, j - dj))  # step as the last step this way went, if there was one
                step = (p[0] - back[0], p[1] - back[1]) if back else (di * a[0] + dj * b[0], di * a[1] + dj * b[1])
                q = near((p[0] + step[0], p[1] + step[1]), 3.0)
                if q and q not in at.values(): at[k] = q; todo.append(k)
        return at
    seeds = [p for p in pts if all(near((p[0] + dx, p[1] + dy), 2.5) for dx, dy in ((pitch, 0), (-pitch, 0), (0, pitch), (0, -pitch)))]
    best = {}
    for s in seeds[::max(1, len(seeds) // 12)]:
        at = grow(s)
        if len(at) > len(best): best = at
    rows = [(i, j, p[0], p[1]) for (i, j), p in best.items()]
    for gate in (None, 3.0, 2.5, 2.5):
        if gate:
            det = a[0] * b[1] - a[1] * b[0]; rows = []
            for p in pts:
                i = round(((p[0] - o[0]) * b[1] - (p[1] - o[1]) * b[0]) / det); j = round((a[0] * (p[1] - o[1]) - a[1] * (p[0] - o[0])) / det)
                if math.hypot(o[0] + i * a[0] + j * b[0] - p[0], o[1] + i * a[1] + j * b[1] - p[1]) < gate: rows.append((i, j, p[0], p[1]))
        R3 = [(1, r[0], r[1]) for r in rows]
        A = [[sum(r[m] * r[n] for r in R3) for n in range(3)] for m in range(3)]
        ls = lambda k: geo.solve([row[:] for row in A], [sum(r[m] * row[k] for r, row in zip(R3, rows)) for m in range(3)])
        (ox, ax, bx), (oy, ay, by) = ls(2), ls(3)
        o, a, b = (ox, oy), (ax, ay), (bx, by)
    res = [math.hypot(o[0] + r[0] * a[0] + r[1] * b[0] - r[2], o[1] + r[0] * a[1] + r[1] * b[1] - r[3]) for r in rows]
    return o, a, b, rows, (sum(e * e for e in res) / len(res)) ** 0.5

def red_parts(box, o, a, b, centre_i):
    """Red blobs within 4 mm of the board's centre line: (x, y, size) each, biggest first."""
    x0, y0, x1, y1 = box; seen = set(); blobs = []
    def is_red(x, y):
        r, g, bl = RGB[x, y]; return r > 120 and r - max(g, bl) > 55
    for y in range(y0, y1):
        cx = o[0] + centre_i * a[0] + ((y - o[1]) / b[1]) * b[0]
        for x in range(int(cx - 40), int(cx + 40)):
            if (x, y) in seen or not is_red(x, y): continue
            stack, blob = [(x, y)], []
            seen.add((x, y))
            while stack:
                px, py = stack.pop(); blob.append((px, py))
                for qx, qy in ((px + 1, py), (px - 1, py), (px, py + 1), (px, py - 1)):
                    if (qx, qy) not in seen and x0 <= qx < x1 and y0 <= qy < y1 and abs(qx - cx) < 60 and is_red(qx, qy):
                        seen.add((qx, qy)); stack.append((qx, qy))
            if len(blob) >= 120:
                xs = [p[0] for p in blob]; ys = [p[1] for p in blob]
                blobs.append((sum(xs) / len(xs), sum(ys) / len(ys), len(blob), min(xs), max(xs), min(ys), max(ys)))
    return blobs

def board_grid(name):
    """A board's holes, in tenths of a millimetre in frame P (lens and outline corrected: geo2), and the grid through them."""
    r = ROUGH[name]
    c = [flat_of_px(p) for p in ((r[0], r[1]), (r[2], r[1]), (r[2], r[3]), (r[0], r[3]))]
    box = (int(min(p[0] for p in c)), int(min(p[1] for p in c)), int(max(p[0] for p in c)), int(max(p[1] for p in c)))
    flat = holes(box); mm10 = [tuple(10 * v for v in geo2.mm_of_flat(p)) for p in flat]
    o, a, b, rows, rms = lattice(mm10)
    return box, dict(zip(mm10, flat)), o, a, b, rows, rms

if __name__ == "__main__":
    out = {}; draw_im = im.copy(); dr = ImageDraw.Draw(draw_im)
    for name in ROUGH:
        box, flat_of, o, a, b, rows, rms = board_grid(name)
        I = sorted(set(r[0] for r in rows)); J = sorted(set(r[1] for r in rows))
        count_i = {i: sum(1 for r in rows if r[0] == i) for i in I}; count_j = {j: sum(1 for r in rows if r[1] == j) for j in J}
        print(f"{name}: {len(flat_of)} holes found, {len(rows)} on the grid, rms {rms / 10:.3f} mm")
        print(f"  pitch across {math.hypot(*a) / 10:.4f} mm, down {math.hypot(*b) / 10:.4f} mm; turned {math.degrees(math.atan2(a[1], a[0])):+.2f} deg (across), {math.degrees(math.atan2(-b[0], b[1])):+.2f} deg (down)")
        print("  columns:", " ".join(f"{i}:{count_i[i]}" for i in I)); print("  rows:", " ".join(f"{j}:{count_j[j]}" for j in J))
        for r in rows:
            f = flat_of[(r[2], r[3])]; dr.ellipse((f[0] - 3, f[1] - 3, f[0] + 3, f[1] + 3), outline=(0, 255, 0))
        out[name] = {"box": box, "o": o, "a": a, "b": b, "rows": [(r[0], r[1]) for r in rows]}
    draw_im.save("holes.png"); json.dump(out, open("grids.json", "w"))
