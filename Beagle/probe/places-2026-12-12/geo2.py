# panel.jpg pixels -> millimetres on the panel's back, done properly: the lens's bulge taken out (lens.py), then the
# white rim's OUTER corners taken as the panel's outline, 168.75 x 200 mm. Frame P as in geo.py: X to the picture's
# right, Y down the picture, from the panel's middle. Lengths here are in the outline's plane; see `lifted`.
import json, math
import geo
L = json.load(open("lens.json")); K, C = L["k"], L["centre"]
def straight(p):
    dx, dy = p[0] - C[0], p[1] - C[1]; s = 1 + K * (dx * dx + dy * dy); return (C[0] + dx * s, C[1] + dy * s)
def frame(which, wid=geo.WID, length=geo.LEN):
    mm = [(-wid / 2, -length / 2), (wid / 2, -length / 2), (wid / 2, length / 2), (-wid / 2, length / 2)]
    return geo.homography(L[which], mm), geo.homography(mm, L[which])
PX_TO_MM, MM_TO_PX = frame("outer")
def mm_of_px(p): return geo.apply(PX_TO_MM, straight(p))             # a panel.jpg pixel
def mm_of_flat(p):                                                    # a flat.png pixel (rectify.py's picture)
    return mm_of_px(geo.apply(geo.MM_TO_PX, (p[0] / 10 - 6 - geo.WID / 2, p[1] / 10 - 6 - geo.LEN / 2)))
def camera():
    """Where the camera is over the panel, mm in frame P and its distance, from the outline's homography (the lens
    looking at C, square pixels). Also the focal length by its two rules, which agree if the outline's shape is right."""
    Hc = [[MM_TO_PX[0][k] - C[0] * MM_TO_PX[2][k] for k in range(3)], [MM_TO_PX[1][k] - C[1] * MM_TO_PX[2][k] for k in range(3)], MM_TO_PX[2][:]]
    h1, h2, h3 = [[Hc[r][c] for r in range(3)] for c in range(3)]
    f2a = -(h1[0] * h2[0] + h1[1] * h2[1]) / (h1[2] * h2[2])
    f2b = (h1[0] ** 2 + h1[1] ** 2 - h2[0] ** 2 - h2[1] ** 2) / (h2[2] ** 2 - h1[2] ** 2)
    f = math.sqrt(f2a); k = lambda h: [h[0] / f, h[1] / f, h[2]]
    r1, r2, t = k(h1), k(h2), k(h3); lam = 1 / math.sqrt(sum(a * a for a in r1))
    r1 = [a * lam for a in r1]; r2 = [a * lam for a in r2]; t = [a * lam for a in t]
    r3 = [r1[1] * r2[2] - r1[2] * r2[1], r1[2] * r2[0] - r1[0] * r2[2], r1[0] * r2[1] - r1[1] * r2[0]]
    return f, (math.sqrt(f2b) if f2b > 0 else float("nan")), [-sum(R[j] * t[j] for j in range(3)) for R in (r1, r2, r3)]
if __name__ == "__main__":
    fa, fb, Cam = camera()
    print(f"focal length {fa:.0f} px by squareness, {fb:.0f} px by the sides' ratio; camera at X {Cam[0]:.0f}, Y {Cam[1]:.0f} mm, {abs(Cam[2]):.0f} mm from the panel")
    inner = [geo.apply(PX_TO_MM, c) for c in L["inner"]]
    print("the black board inside the rim:", " ".join("(%.2f, %.2f)" % c for c in inner))
    print("  its width %.2f and %.2f mm, its length %.2f and %.2f mm" % (inner[1][0] - inner[0][0], inner[2][0] - inner[3][0], inner[3][1] - inner[0][1], inner[2][1] - inner[1][1]))
