# The lens's bulge, from the panel's eight straight edges: the one number k that makes them straightest, with
# p_straight = c + (p - c)(1 + k r^2) about the middle of the whole frame. Then the corners of both rectangles.
import json, math, sys
C = (1920 - 1940, 1080 - 230)
E = json.load(open("edges.json"))
def straight(p, k):
    dx, dy = p[0] - C[0], p[1] - C[1]; s = 1 + k * (dx * dx + dy * dy); return (C[0] + dx * s, C[1] + dy * s)
def line(pts, horiz):  # robust least squares, v = a + b u; returns a, b, residuals of the points kept
    P = [(p[0], p[1]) if horiz else (p[1], p[0]) for p in pts]
    for _ in range(4):
        n = len(P); su = sum(p[0] for p in P); sv = sum(p[1] for p in P); suu = sum(p[0] ** 2 for p in P); suv = sum(p[0] * p[1] for p in P)
        b = (n * suv - su * sv) / (n * suu - su * su); a = (sv - b * su) / n
        res = [p[1] - a - b * p[0] for p in P]; med = sorted(abs(r) for r in res)[n // 2]
        P = [p for p, r in zip(P, res) if abs(r) <= max(1.5, 3 * med)]
    res = [p[1] - a - b * p[0] for p in P]
    return a, b, res
def cost(k, show=False):
    tot = n = 0
    for which in ("inner", "outer"):
        for side, pts in E[which].items():
            a, b, res = line([straight(p, k) for p in pts], side in ("top", "bottom"))
            tot += sum(r * r for r in res); n += len(res)
            if show: print(f"  {which} {side}: {len(res)}/{len(pts)} kept, rms {(sum(r*r for r in res)/len(res))**0.5:.2f} px")
    return (tot / n) ** 0.5
if __name__ == "__main__":
    print("as the lens gave it: rms %.3f px" % cost(0, True))
    ks = [i * 0.25e-9 for i in range(-160, 41)]
    k = min(ks, key=cost)
    print("straightest at k = %.2e: rms %.3f px (r = 1200 px moves %.1f px)" % (k, cost(k, True), k * 1200 ** 3))
    for kk in (k - 1e-9, k + 1e-9): print("   k = %.2e: rms %.3f" % (kk, cost(kk)))
    def corners(which):
        L = {s: line([straight(p, k) for p in pts], s in ("top", "bottom"))[:2] for s, pts in E[which].items()}
        def cross(h, v):
            y = (h[0] + h[1] * v[0]) / (1 - h[1] * v[1]); return (v[0] + v[1] * y, y)
        return [cross(L["top"], L["left"]), cross(L["top"], L["right"]), cross(L["bottom"], L["right"]), cross(L["bottom"], L["left"])]
    out = {"k": k, "centre": C, "inner": corners("inner"), "outer": corners("outer")}
    for w in ("inner", "outer"): print(w, " ".join("(%.1f, %.1f)" % c for c in out[w]))
    json.dump(out, open("lens.json", "w"))
