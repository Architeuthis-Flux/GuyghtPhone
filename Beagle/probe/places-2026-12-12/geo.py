# The picture's geometry: panel.jpg pixels <-> millimetres on the panel's back, from the PCB's four corners.
# Frame "P" (the picture's): origin the panel's middle, X to the picture's right (the 168.75 mm side), Y DOWN the
# picture (the 200 mm side). The table's frame is a quarter turn of this, chosen later.
import math
CORNERS_PX = [(80.5, 155.5), (1421.2, 102.7), (1413.4, 1608.5), (141.9, 1599.5)]  # tl tr br bl, from edges.py
WID, LEN = 168.75, 200.0
CORNERS_MM = [(-WID / 2, -LEN / 2), (WID / 2, -LEN / 2), (WID / 2, LEN / 2), (-WID / 2, LEN / 2)]
CENTRE_PX = (1920 - 1940, 1080 - 230)  # the whole frame's middle, in the crop's pixels: where the lens looks, near enough

def solve(A, b):  # Gauss, with pivoting
    n = len(A); M = [row[:] + [b[i]] for i, row in enumerate(A)]
    for c in range(n):
        p = max(range(c, n), key=lambda r: abs(M[r][c])); M[c], M[p] = M[p], M[c]
        for r in range(n):
            if r != c:
                f = M[r][c] / M[c][c]
                for k in range(c, n + 1): M[r][k] -= f * M[c][k]
    return [M[i][n] / M[i][i] for i in range(n)]

def homography(src, dst):  # 3x3 taking src points to dst points (4 or more: least squares)
    A, b = [], []
    for (x, y), (u, v) in zip(src, dst):
        A.append([x, y, 1, 0, 0, 0, -u * x, -u * y]); b.append(u)
        A.append([0, 0, 0, x, y, 1, -v * x, -v * y]); b.append(v)
    if len(A) > 8:  # normal equations
        At = list(zip(*A)); A, b = [[sum(p * q for p, q in zip(r, c)) for c in At] for r in At], [sum(p * q for p, q in zip(r, b)) for r in At]
    h = solve(A, b)
    return [h[0:3], h[3:6], [h[6], h[7], 1.0]]

def apply(Hm, p):
    x, y = p; w = Hm[2][0] * x + Hm[2][1] * y + Hm[2][2]
    return ((Hm[0][0] * x + Hm[0][1] * y + Hm[0][2]) / w, (Hm[1][0] * x + Hm[1][1] * y + Hm[1][2]) / w)

MM_TO_PX = homography(CORNERS_MM, CORNERS_PX)
PX_TO_MM = homography(CORNERS_PX, CORNERS_MM)

def camera():
    """Where the camera is over the panel (mm, frame P, z towards the camera), from the corners' homography with the
    lens looking at CENTRE_PX and square pixels. Returns (focal px by the two rules, camera x y z)."""
    cx, cy = CENTRE_PX
    Hc = [[MM_TO_PX[0][k] - cx * MM_TO_PX[2][k] for k in range(3)], [MM_TO_PX[1][k] - cy * MM_TO_PX[2][k] for k in range(3)], MM_TO_PX[2][:]]
    h1, h2, h3 = [[Hc[r][c] for r in range(3)] for c in range(3)]
    f2a = -(h1[0] * h2[0] + h1[1] * h2[1]) / (h1[2] * h2[2])                       # the two sides square to each other
    f2b = (h1[0] ** 2 + h1[1] ** 2 - h2[0] ** 2 - h2[1] ** 2) / (h2[2] ** 2 - h1[2] ** 2)  # and in the ratio 168.75 : 200
    f = math.sqrt(f2a)
    k = lambda h: [h[0] / f, h[1] / f, h[2]]
    r1, r2, t = k(h1), k(h2), k(h3)
    lam = 1 / math.sqrt(sum(a * a for a in r1)); r1 = [a * lam for a in r1]; r2 = [a * lam for a in r2]; t = [a * lam for a in t]
    r3 = [r1[1] * r2[2] - r1[2] * r2[1], r1[2] * r2[0] - r1[0] * r2[2], r1[0] * r2[1] - r1[1] * r2[0]]
    C = [-(r1[i] * t[0] + r2[i] * t[1] + r3[i] * t[2]) for i in range(3)] if False else [-(sum(R[j] * t[j] for j in range(3))) for R in (r1, r2, r3)]
    return math.sqrt(f2a), math.sqrt(f2b) if f2b > 0 else float("nan"), C

def lifted(p_mm, h, C):  # a point seen at p_mm on the PCB's plane that is really h mm nearer the camera: where it is
    k = h / abs(C[2])
    return (p_mm[0] + (C[0] - p_mm[0]) * k, p_mm[1] + (C[1] - p_mm[1]) * k)

if __name__ == "__main__":
    fa, fb, C = camera()
    print(f"focal length {fa:.0f} px (squareness), {fb:.0f} px (ratio of the sides)")
    print(f"camera over the panel at X {C[0]:.0f}, Y {C[1]:.0f} mm, {abs(C[2]):.0f} mm away")
    for h in (2, 4, 6):
        for name, p in (("middle", (0, 0)), ("far left", (-60, 0)), ("far right", (60, 0)), ("top", (0, -80)), ("bottom", (0, 80))):
            q = lifted(p, h, C); print(f"  a point {h} mm up at {name}: seen {p[0]-q[0]:+.2f}, {p[1]-q[1]:+.2f} mm off", end=";")
        print()
    # check: the corners go to themselves
    assert all(abs(a - b) < 1e-6 for c, m in zip(CORNERS_PX, CORNERS_MM) for a, b in zip(apply(PX_TO_MM, c), m))
