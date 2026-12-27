# The sixteen red parts: each one's middle in millimetres (frame P, in the outline's plane: not yet brought down
# from the boards' height) and in its own board's hole grid. Draws them on parts.png to be checked by eye.
import math, json
from PIL import ImageDraw
import boards, geo2
RGB = boards.RGB
def is_red(x, y):
    r, g, b = RGB[x, y]; return r > 120 and r - max(g, b) > 55
def blobs(box):
    x0, y0, x1, y1 = box; seen = set(); out = []
    for y in range(y0, y1):
        for x in range(x0, x1):
            if (x, y) in seen or not is_red(x, y): continue
            stack, blob = [(x, y)], []; seen.add((x, y))
            while stack:
                p = stack.pop(); blob.append(p)
                for q in ((p[0] + 1, p[1]), (p[0] - 1, p[1]), (p[0], p[1] + 1), (p[0], p[1] - 1)):
                    if q not in seen and x0 <= q[0] < x1 and y0 <= q[1] < y1 and is_red(*q): seen.add(q); stack.append(q)
            if len(blob) >= 150: out.append(blob)
    return out
if __name__ == "__main__":
    im = boards.im.copy(); dr = ImageDraw.Draw(im); found = {}
    for name in boards.ROUGH:
        box, flat_of, o, a, b, rows, rms = boards.board_grid(name)
        I = sorted(set(r[0] for r in rows)); cols = [i for i in I if sum(1 for r in rows if r[0] == i) >= 20]
        J = [j for j in sorted(set(r[1] for r in rows)) if sum(1 for r in rows if r[1] == j) >= 3]
        mid_i = (cols[0] + cols[-1]) / 2
        det = a[0] * b[1] - a[1] * b[0]
        print(f"{name}: columns {cols[0]}..{cols[-1]} (middle {mid_i}), rows {J[0]}..{J[-1]} ({J[-1] - J[0] + 1})")
        found[name] = {"o": o, "a": a, "b": b, "mid_i": mid_i, "rows": (J[0], J[-1]), "parts": []}
        for blob in blobs(box):
            xs = [p[0] for p in blob]; ys = [p[1] for p in blob]
            cx, cy = sum(xs) / len(xs) + 0.5, sum(ys) / len(ys) + 0.5          # the blob's middle
            bx, by = (min(xs) + max(xs) + 1) / 2, (min(ys) + max(ys) + 1) / 2  # its box's middle
            m = geo2.mm_of_flat((cx, cy)); mb = geo2.mm_of_flat((bx, by))
            i = ((10 * m[0] - o[0]) * b[1] - (10 * m[1] - o[1]) * b[0]) / det; j = (a[0] * (10 * m[1] - o[1]) - a[1] * (10 * m[0] - o[0])) / det
            if abs(i - mid_i) > 1.2: continue
            w, h = (max(xs) - min(xs) + 1) / 10, (max(ys) - min(ys) + 1) / 10
            print(f"  part at {m[0]:+7.2f} {m[1]:+7.2f} mm (box middle {mb[0]-m[0]:+.2f} {mb[1]-m[1]:+.2f}); {len(blob)} px, {w:.1f} x {h:.1f} mm; grid column {i - mid_i:+.3f} from the middle, row {j - J[0]:.3f} from the first")
            found[name]["parts"].append({"mm": m, "box_mm": mb, "i": i - mid_i, "j_first": j - J[0], "j_last": J[-1] - j, "flat": (cx, cy)})
            dr.line((cx - 12, cy, cx + 12, cy), fill=(0, 255, 0)); dr.line((cx, cy - 12, cx, cy + 12), fill=(0, 255, 0))
            dr.rectangle((min(xs), min(ys), max(xs), max(ys)), outline=(0, 255, 255))
    im.save("parts.png"); json.dump(found, open("parts.json", "w"))
