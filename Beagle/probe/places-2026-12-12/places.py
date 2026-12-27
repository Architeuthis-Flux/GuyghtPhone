# The sixteen parts' places from parts.json, brought down from the height they stand at (the camera looks at a slant,
# so a thing nearer the lens is seen further from the camera's foot), then written as tmag_pins.h's table four ways
# round: the picture cannot say which column is S1 to S8, nor which end S1 is at (a recording did: way C).
import json, math, sys
import geo2
P = json.load(open("parts.json"))
fa, fb, Cam = geo2.camera(); CX, CY, CZ = Cam[0], Cam[1], abs(Cam[2])
TOP = 1.15  # mm: a SOT-23-6's top above its board (the red paint is on the top)
OLD = [(-68.1, 45.1), (-52.1, 45.4), (-31.9, 45.1), (-10.7, 45.5), (11.1, 44.7), (26.8, 45.8), (46.4, 45.6), (67.6, 46.0),
       (-70.8, -46.0), (-49.4, -45.7), (-28.8, -44.7), (-12.4, -44.7), (10.5, -43.3), (32.1, -42.3), (52.5, -41.9), (68.5, -40.7)]
def down(m, k): return (CX + (m[0] - CX) / (1 + k), CY + (m[1] - CY) / (1 + k))
pitch = {n: (math.hypot(*b["a"]) + math.hypot(*b["b"])) / 2 / 25.4 - 1 for n, b in P.items()}
kg = sum(pitch.values()) / 4
def table(per_board):
    out = {}
    for n, b in P.items():
        k = pitch[n] if per_board else kg
        out[n] = [down(p["mm"], k + TOP / CZ) for p in b["parts"]]
    return out
def as_table(T, way):
    left = sorted(T["left upper"] + T["left lower"], key=lambda p: p[1]); right = sorted(T["right upper"] + T["right lower"], key=lambda p: p[1])
    if way == "A": rows = right + left; return [(p[1], p[0]) for p in rows]          # the guide's numbering: x = down the picture, y = to its right
    if way == "B": rows = left[::-1] + right[::-1]; return [(-p[1], -p[0]) for p in rows]  # the half turn of that
    if way == "C": return [(p[1], -p[0]) for p in left + right]                       # the two rows the other way round (a mirror view): the one that fits
    return [(-p[1], p[0]) for p in right[::-1] + left[::-1]]                          # D: the half turn of C
if __name__ == "__main__":
    print(f"camera {CZ:.0f} mm from the panel, its foot at X {CX:.0f} Y {CY:.0f}; the boards' holes read {', '.join('%s %.2f %%' % (n, 100 * k) for n, k in pitch.items())} big")
    print("  so they stand %s mm above the rim's back (all four: %.1f mm)" % (", ".join("%.1f" % (k * CZ) for k in pitch.values()), kg * CZ))
    # check: the same four footprints on each board, in the board's own grid, once each part is brought down to its board
    print("each part in its board's grid (columns from the middle line, rows from the board's pad-1 end), brought down from the part's top:")
    for n, b in P.items():
        o, a, bb = b["o"], b["a"], b["b"]; det = a[0] * bb[1] - a[1] * bb[0]; k = pitch[n]; row = []
        j0, j1 = b["rows"]; cols_mid = 5.5 if "left" in n else (-5.5 if n == "right upper" else -4.5)
        for p in b["parts"]:
            m = (CX + (p["mm"][0] - CX) * (1 + k) / (1 + k + TOP / CZ), CY + (p["mm"][1] - CY) * (1 + k) / (1 + k + TOP / CZ))  # where its footprint is seen, among the holes
            i = ((10 * m[0] - o[0]) * bb[1] - (10 * m[1] - o[1]) * bb[0]) / det; j = (a[0] * (10 * m[1] - o[1]) - a[1] * (10 * m[0] - o[0])) / det
            u, v = (i - cols_mid, 29 - (j - j0)) if "left" in n else (-(i - cols_mid), j - j0)
            row.append((u, v))
        print("  %-12s" % n, "  ".join("%+.2f, %5.2f" % r for r in (row[::-1] if "left" in n else row)))
    for per_board in (False, True):
        T = table(per_board)
        print("\nheights %s:" % ("each board's own" if per_board else "one for all four"))
        for way in "ABCD":
            t = as_table(T, way)
            print(f"  way {way}: " + " ".join("{%.1ff, %.1ff}," % p for p in t[:8])); print("         " + " ".join("{%.1ff, %.1ff}," % p for p in t[8:]))
            d = [math.hypot(p[0] - q[0], p[1] - q[1]) for p, q in zip(t, OLD)]
            print("         from the table as it is: %.1f mm rms, %.1f at the worst; lines %.1f mm apart (were %.1f)" % (math.sqrt(sum(x * x for x in d) / 16), max(d), sum(p[1] for p in t[:8]) / 8 - sum(p[1] for p in t[8:]) / 8, sum(p[1] for p in OLD[:8]) / 8 - sum(p[1] for p in OLD[8:]) / 8))
        json.dump({w: as_table(T, w) for w in "ABCD"}, open("table_%s.json" % ("own" if per_board else "one"), "w"))
    one, own = as_table(table(False), "A"), as_table(table(True), "A")
    print("\nthe two ways of taking the height differ by at most %.2f mm in a part's place" % max(math.hypot(p[0] - q[0], p[1] - q[1]) for p, q in zip(one, own)))
