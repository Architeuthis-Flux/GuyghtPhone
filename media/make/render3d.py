#!/usr/bin/env python3
"""Pictures of the case's printed parts, drawn from the files in mech/ with nothing but numpy and PIL: no GPU, no
Blender. One command makes everything under media/models/ again (about ten minutes, all cores, at low priority):

    nice -n 15 python3 media/make/render3d.py            all of it: sheet thumbs heroes turn web standing
    nice -n 15 python3 media/make/render3d.py sheet      only that step (any of the six names, several if wanted)
    python3 media/make/render3d.py --check               the reader and the rasteriser against a cube, in a second

What each step writes (mech/ itself is only read):
    sheet    all-files.png, all-files-2.png   every file of mech/ from one three-quarter view, with its size
             thumbs/NAME.png                  the same pictures one by one (the table of docs/case.md)
             files.json                       each file's bodies, triangles, size in mm and date
    heroes   NAME.png for every name of SCENES   the parts alone, as the design puts them together, pulled apart
             family.png                       the four parts side by side
    turn     NAME.gif, NAME.mp4, NAME-poster.png   a turn about the upright axis for each name of TURNS (ffmpeg)
    web      web/NAME.bin, viewer.html        thinned meshes and the page that shows them (WebGL, no library;
                                              the page is viewer.template.html with the list of parts put in).
                                              Its first scene is the case standing, with web/screen.png on its
                                              screen: viewer.html?show=standing&bare is that alone, which the
                                              main page lays over standing.png to be turned
    standing standing.png, standing-back.png  the shell and the newest back stood on the back's flap, from the front with
                                              the first list on its screen (the simulated film media/screens/home.mp4;
                                              ffmpeg) and from behind

Every file here is in the design's own frame (they were all saved out of one design), so the parts are put
together by drawing them where they are: nothing is placed by eye. z is the thickness, and its high side is the
device's back; the screen lies in the other side.

How it draws: a .3mf is a zip of XML (objects, components and build items with their transforms, a unit); an .stl
is triangles. Every triangle is put on the picture's grid at twice the size wanted: triangles are grouped by the size
of the box of pixels they cover (powers of two), each group tested against its pixels at once, and the nearest kept
for each pixel (a sort). Then a light from the upper left, a weaker one from the right, darker creases and
outlines from the depths, and the picture is shrunk to half, which smooths its edges.

Needs: python3 with numpy and PIL; ffmpeg for the turn step; RENDER3D_CACHE names the folder the read meshes are
kept in between runs (the system's temporary folder otherwise).
"""
import glob, hashlib, io, json, math, multiprocessing, os, re, struct, subprocess, sys, tempfile, time, zipfile

import numpy as np
from PIL import Image, ImageDraw, ImageFilter, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
REPO = os.path.dirname(os.path.dirname(HERE))
MECH, OUT = os.path.join(REPO, "mech"), os.path.join(REPO, "media", "models")
CACHE = os.environ.get("RENDER3D_CACHE") or os.path.join(tempfile.gettempdir(), "render3d-cache")
BG = (236, 234, 229)  # the pictures' ground: a warm light grey, at home on a white page and on a dark one
CLAY = (0.80, 0.78, 0.74)  # one part alone
VIEW = (-35.0, 32.0)  # the three-quarter view: turned about the upright axis, and looked down on, degrees
STAND_FILL = 0.92  # how much of a frame that is set from outside its thing fills (picture(); the web page's standing scene goes by it too)
UNITS = {"micron": 1e-3, "millimeter": 1.0, "centimeter": 10.0, "inch": 25.4, "foot": 304.8, "meter": 1000.0}

SLATE, SAND, BRICK, BRICK2, SAGE, MUSTARD = (0.43, 0.48, 0.55), (0.82, 0.80, 0.75), (0.78, 0.50, 0.40), (0.68, 0.42, 0.36), (0.55, 0.66, 0.52), (0.80, 0.68, 0.38)
# The parts: name -> (what it is called, the files of mech/ that make it, a colour for each file). Which file is which
# was read off the sheet, the files' sizes and the dates they were saved (docs/case.md says how sure each is).
PARTS = {
    "shell": ("Shell", ["HubbaShell copy.3mf"], [SLATE]),
    "cover": ("Flat cover", ["HubbaCover.3mf"], [SAND]),
    "back": ("Deep back", ["back (1).3mf", "back.3mf"], [BRICK, BRICK2]),
    "newback": ("Newest back", ["back (1) (1).3mf", "back (1) (1) (1) (3).3mf", "back (1) (1) (2).3mf"], [BRICK, SAGE, MUSTARD]),
    "pieces": ("The shell in four pieces", ["Body255.3mf", "Body247.3mf", "Body240.3mf", "Body261.3mf"], [SLATE, BRICK, SAGE, MUSTARD]),
}
# The pictures: name -> (the parts in it, mm each is lifted over the one before it, mm each file is moved out from the
# middle, turned over to show the screen's side, the picture's height for a width of 1200)
SCENES = {
    "shell": (["shell"], 0, 0, False, 900), "shell-inside": (["shell"], 0, 0, True, 900), "cover": (["cover"], 0, 0, False, 900),
    "back": (["back"], 0, 0, False, 900), "newback": (["newback"], 0, 0, False, 900), "pieces": (["pieces"], 0, 14, False, 900),
    "together": (["shell", "back"], 0, 0, False, 900), "together-flat": (["shell", "cover"], 0, 0, False, 900),
    "together-new": (["shell", "newback"], 0, 0, False, 900), "apart": (["shell", "back"], 70, 0, False, 1050),
}
TURNS = ["shell", "back", "together", "together-new"]  # the scenes that get a turning film
# When each file was saved out of the design (the working folder's own dates; a copy's date says nothing). A file
# that is not here gets its own date.
DATES = {"Body3.3mf": "2026-12-13 00:30", "1.3mf": "2026-12-13 00:55", "2.3mf": "2026-12-13 00:56", "3.3mf": "2026-12-13 00:56", "4.3mf": "2026-12-13 00:56", "5.3mf": "2026-12-13 00:56",
         "hubbashell.stl": "2026-12-13 01:35", "hubbashell (~recovered).stl": "2026-12-13 11:05", "Body17.3mf": "2026-12-13 11:05", "hubbashell.3mf": "2026-12-13 12:58",
         "Body19.3mf": "2026-12-13 12:58", "Body20.3mf": "2026-12-13 12:58", "bb.3mf": "2026-12-13 12:59", "Body18.3mf": "2026-12-13 12:59", "Body4.3mf": "2026-12-13 12:59",
         "Body21.3mf": "2026-12-13 18:10", "Body24.3mf": "2026-12-13 18:10", "HubbaShell copy.3mf": "2026-12-14 14:41", "HubbaCover.3mf": "2026-12-14 14:42",
         "Body240.3mf": "2026-12-22 15:30", "Body104.3mf": "2026-12-22 15:31", "Body246.3mf": "2026-12-22 15:41", "Body247.3mf": "2026-12-23 11:13", "Body239.3mf": "2026-12-23 12:06",
         "Body261.3mf": "2026-12-23 12:46", "Body255.3mf": "2026-12-23 12:47", "back (1).3mf": "2026-12-23 20:31", "back.3mf": "2026-12-23 20:31",
         "back (2) (1).3mf": "2026-12-24 10:58", "back (2) (2).3mf": "2026-12-24 11:05", "back (2).3mf": "2026-12-24 11:05",
         "back (1) (1) (2).3mf": "2026-12-27 17:49", "back (1) (1).3mf": "2026-12-27 18:20", "back (1) (1) (1) (3).3mf": "2026-12-27 18:20"}

# ---- reading ----------------------------------------------------------------------------------------------------

def matrix(text):  # a 3MF transform, "m00 m01 m02 m10 ... m32": a point p becomes p @ M[:3] + M[3]
    m = np.array(text.split(), dtype=np.float64).reshape(4, 3) if text else np.vstack([np.eye(3), np.zeros(3)])
    return m


def then(a, b):  # the transform a, then b, as one
    return np.vstack([a[:3] @ b[:3], a[3] @ b[:3] + b[3]])


def read_3mf(data):
    """A .3mf's bytes -> [(the body's name, vertices in mm (n, 3), triangles (m, 3))], one for each mesh the build
    places, each where the build and its components put it."""
    z = zipfile.ZipFile(io.BytesIO(data))
    text = z.read(next(n for n in z.namelist() if n.lower().endswith(".model"))).decode("utf-8", "replace")
    unit = re.search(r'<model\b[^>]*\bunit="(\w+)"', text)
    scale = UNITS[unit.group(1)] if unit else 1.0
    objects = {}
    for m in re.finditer(r"<object\b([^>]*)>(.*?)</object>", text, re.S):
        attrs, body = dict(re.findall(r'([\w:]+)="([^"]*)"', m.group(1))), m.group(2)
        if "<mesh" in body:
            v = np.array(re.findall(r'<vertex\s+x="([^"]+)"\s+y="([^"]+)"\s+z="([^"]+)"', body), dtype=np.float64)
            f = np.array(re.findall(r'<triangle\s+v1="(\d+)"\s+v2="(\d+)"\s+v3="(\d+)"', body), dtype=np.int64)
            if len(v) != body.count("<vertex") or len(f) != body.count("<triangle"):  # another writer's order of x, y, z: read by name
                def named(tag, names):
                    return [[dict(re.findall(r'(\w+)="([^"]*)"', t))[n] for n in names] for t in re.findall(r"<%s\b([^>]*)/?>" % tag, body)]
                v, f = np.array(named("vertex", "xyz"), dtype=np.float64), np.array(named("triangle", ("v1", "v2", "v3")), dtype=np.int64)
            objects[attrs["id"]] = ("mesh", attrs.get("name", ""), v.reshape(-1, 3) * scale, f.reshape(-1, 3))
        else:
            objects[attrs["id"]] = ("parts", attrs.get("name", ""), [(c.get("objectid"), matrix(c.get("transform"))) for c in
                                                                    (dict(re.findall(r'([\w:]+)="([^"]*)"', t)) for t in re.findall(r"<component\b([^>]*)/?>", body))])
    out = []

    def place(oid, m, depth=0):
        kind, name, *rest = objects[oid]
        if kind == "mesh":
            out.append((name, rest[0] @ m[:3] + m[3] * scale, rest[1]))
        elif depth < 16:
            for child, cm in rest[0]:
                place(child, then(cm, m), depth + 1)

    build = re.search(r"<build\b[^>]*>(.*?)</build>", text, re.S)
    items = [dict(re.findall(r'([\w:]+)="([^"]*)"', t)) for t in re.findall(r"<item\b([^>]*)/?>", build.group(1))] if build else []
    for item in items or [{"objectid": oid} for oid, o in objects.items() if o[0] == "mesh"]:
        place(item["objectid"], matrix(item.get("transform")))
    return out


def read_stl(data, name):  # binary or text -> [(name, vertices, triangles)], the corners that are one point made one
    if len(data) >= 84 and 84 + 50 * struct.unpack_from("<I", data, 80)[0] == len(data):
        tri = np.frombuffer(data, dtype=np.dtype([("n", "<f4", 3), ("v", "<f4", (3, 3)), ("a", "<u2")]), offset=84)["v"].reshape(-1, 3).astype(np.float64)
    else:
        tri = np.array(re.findall(rb"vertex\s+(\S+)\s+(\S+)\s+(\S+)", data), dtype=np.float64)
    v, inverse = np.unique(np.round(tri, 4), axis=0, return_inverse=True)
    return [(name, v, inverse.reshape(-1, 3).astype(np.int64))]


def load(path):
    """A file of mech/ -> [(body, vertices, triangles)], kept in CACHE by the file's own bytes."""
    data = open(path, "rb").read()
    kept = os.path.join(CACHE, hashlib.sha1(data).hexdigest()[:20] + ".npz")
    if os.path.exists(kept):
        z = np.load(kept, allow_pickle=False)
        return [(str(n), z["v%d" % i], z["f%d" % i]) for i, n in enumerate(z["names"])]
    bodies = read_3mf(data) if path.lower().endswith(".3mf") else read_stl(data, os.path.splitext(os.path.basename(path))[0])
    os.makedirs(CACHE, exist_ok=True)
    np.savez(kept, names=np.array([b[0] for b in bodies]), **{"v%d" % i: b[1] for i, b in enumerate(bodies)}, **{"f%d" % i: b[2] for i, b in enumerate(bodies)})
    return bodies


def joined(bodies, colours=None):  # several bodies as one mesh -> (vertices, triangles, a colour for each triangle)
    v, f, c, n = [], [], [], 0
    for i, (_, bv, bf) in enumerate(bodies):
        v.append(bv), f.append(bf + n), c.append(np.tile(np.array(colours[i] if colours else CLAY), (len(bf), 1)))
        n += len(bv)
    return np.vstack(v), np.vstack(f), np.vstack(c)


# ---- drawing ----------------------------------------------------------------------------------------------------

def turned(az, el):  # the world (z up) -> the eye (x right, y up, z toward the eye), turned az about z and looked down on by el
    a, e = math.radians(az), math.radians(el)
    rz = np.array([[math.cos(a), -math.sin(a), 0], [math.sin(a), math.cos(a), 0], [0, 0, 1]])
    tip = np.array([[1, 0, 0], [0, math.cos(e), -math.sin(e)], [0, math.sin(e), math.cos(e)]])
    return tip @ np.array([[1, 0, 0], [0, 0, 1], [0, -1, 0]]) @ rz


def raster(p, f, w, h):
    """Triangles f of points p (x, y in pixels, the third their nearness) -> for each pixel the nearness of the
    nearest triangle over its middle (-inf: none) and that triangle's number (-1), both (h, w)."""
    ids = np.arange(len(f))
    while True:  # a triangle wider than 256 pixels is cut in four: the groups below stay small
        a, b, c = p[f[:, 0]], p[f[:, 1]], p[f[:, 2]]
        big = (np.maximum(np.maximum(a, b), c)[:, :2] - np.minimum(np.minimum(a, b), c)[:, :2]).max(1) > 256
        if not big.any():
            break
        n, (ab, bc, ca) = len(p), [(x[big] + y[big]) / 2 for x, y in ((a, b), (b, c), (c, a))]
        m = int(big.sum())
        i, j, k = n + np.arange(m), n + m + np.arange(m), n + 2 * m + np.arange(m)
        p, fb = np.vstack([p, ab, bc, ca]), f[big]
        f = np.vstack([f[~big], np.column_stack([fb[:, 0], i, k]), np.column_stack([i, fb[:, 1], j]), np.column_stack([k, j, fb[:, 2]]), np.column_stack([i, j, k])])
        ids = np.concatenate([ids[~big]] + [ids[big]] * 4)
    lo, hi = np.minimum(np.minimum(a, b), c)[:, :2], np.maximum(np.maximum(a, b), c)[:, :2]
    x0, y0 = np.clip(np.floor(lo[:, 0] - 0.5).astype(np.int64), 0, w - 1), np.clip(np.floor(lo[:, 1] - 0.5).astype(np.int64), 0, h - 1)
    x1, y1 = np.clip(np.ceil(hi[:, 0] - 0.5).astype(np.int64), 0, w - 1), np.clip(np.ceil(hi[:, 1] - 0.5).astype(np.int64), 0, h - 1)
    area = (b[:, 0] - a[:, 0]) * (c[:, 1] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (c[:, 0] - a[:, 0])
    seen = (np.abs(area) > 1e-9) & (hi[:, 0] >= 0) & (hi[:, 1] >= 0) & (lo[:, 0] <= w) & (lo[:, 1] <= h)
    kw, kh = np.ceil(np.log2(np.maximum(x1 - x0 + 1, 1))).astype(np.int64), np.ceil(np.log2(np.maximum(y1 - y0 + 1, 1))).astype(np.int64)
    near, which = np.full(w * h, -np.inf), np.full(w * h, -1, dtype=np.int64)
    for group in np.unique(kw[seen] * 32 + kh[seen]):
        bw, bh = 2 ** (group // 32), 2 ** (group % 32)
        members = np.nonzero(seen & (kw * 32 + kh == group))[0]
        for start in range(0, len(members), max(1, 1_500_000 // (bw * bh))):
            t = members[start:start + max(1, 1_500_000 // (bw * bh))]
            xs, ys = x0[t, None] + np.arange(bw) + 0.5, y0[t, None] + np.arange(bh) + 0.5
            sign = np.sign(area[t])
            inside, weights = (xs[:, None, :] < w) & (ys[:, :, None] < h), []
            for u, v in ((b, c), (c, a), (a, b)):  # each edge's side of the pixel's middle, as a share of the triangle: the weights of a, b and c
                ex, ey = (u[t, 1] - v[t, 1]) / area[t], (v[t, 0] - u[t, 0]) / area[t]
                e = ex[:, None, None] * (xs[:, None, :] - u[t, 0, None, None]) + ey[:, None, None] * (ys[:, :, None] - u[t, 1, None, None])
                inside &= e >= -1e-7
                weights.append(e)
            tt, yy, xx = np.nonzero(inside)
            if not len(tt):
                continue
            depth = sum(wt[tt, yy, xx] * q[t[tt], 2] for wt, q in zip(weights, (a, b, c)))
            pixel = (y0[t[tt]] + yy) * w + x0[t[tt]] + xx
            order = np.lexsort((-depth, pixel))
            pixel, depth, tri = pixel[order], depth[order], ids[t[tt]][order]
            first = np.concatenate([[True], pixel[1:] != pixel[:-1]])
            pixel, depth, tri = pixel[first], depth[first], tri[first]
            nearer = depth > near[pixel]
            near[pixel[nearer]], which[pixel[nearer]] = depth[nearer], tri[nearer]
    return near.reshape(h, w), which.reshape(h, w)


def corner_normals(v, f, crease=18.0):
    """Each triangle's three normals (m, 3, 3): its corner's, the mean of the triangles that meet there (each by the
    angle it has at the corner, so a long thin triangle counts no more than a small one), where that is within
    `crease` degrees of the triangle's own: a rounded face looks round. Else its own: an edge, and a chamfer, stays one."""
    p = v[f]
    own = np.cross(p[:, 1] - p[:, 0], p[:, 2] - p[:, 0])
    own /= np.maximum(np.linalg.norm(own, axis=1, keepdims=True), 1e-12)
    at = np.zeros((len(v), 3))
    for k in range(3):
        e1, e2 = p[:, (k + 1) % 3] - p[:, k], p[:, (k + 2) % 3] - p[:, k]
        angle = np.arccos(np.clip(np.einsum("mc,mc->m", e1, e2) / np.maximum(np.linalg.norm(e1, axis=1) * np.linalg.norm(e2, axis=1), 1e-12), -1, 1))
        for c in range(3):
            at[:, c] += np.bincount(f[:, k], weights=own[:, c] * angle, minlength=len(v))
    at /= np.maximum(np.linalg.norm(at, axis=1, keepdims=True), 1e-12)
    corners = at[f]
    smooth = np.einsum("mkc,mc->mk", corners, own) > math.cos(math.radians(crease))
    return np.where(smooth[:, :, None], corners, own[:, None, :])


def picture(v, f, colour, size, view=VIEW, fit=None, shadow=True, ground=BG):
    """The mesh as a picture (w, h) from `view`. fit: (the middle, half the width and half the height in mm that
    the frame is to hold) for a frame that is set from outside (a turn's, the same for all its frames); None: the
    mesh's own outline fills it. The ground is `ground`, or clear if that is None."""
    w, h = size[0] * 2, size[1] * 2  # drawn at twice the size, and shrunk at the end
    r = turned(*view)
    middle, radius = (fit[0], fit[1:]) if fit else ((v.min(0) + v.max(0)) / 2, None)
    eye = (v - middle) @ r.T
    if radius is None:  # the mesh's own outline fills the frame, a margin left
        scale = 0.86 * min(w / max(np.ptp(eye[:, 0]), 1e-9), h / max(np.ptp(eye[:, 1]), 1e-9))
        eye[:, 0] -= (eye[:, 0].min() + eye[:, 0].max()) / 2
        eye[:, 1] -= (eye[:, 1].min() + eye[:, 1].max()) / 2
    else:
        scale = STAND_FILL * min(w / (2 * radius[0]), h / (2 * radius[1]))
    p = np.column_stack([w / 2 + scale * eye[:, 0], h / 2 - scale * eye[:, 1], scale * eye[:, 2]])
    near, which = raster(p, f, w, h)
    hit = which >= 0
    yy, xx = np.nonzero(hit)
    t = which[hit]
    a, b, c = p[f[t, 0]], p[f[t, 1]], p[f[t, 2]]
    area = (b[:, 0] - a[:, 0]) * (c[:, 1] - a[:, 1]) - (b[:, 1] - a[:, 1]) * (c[:, 0] - a[:, 0])
    wb = ((xx + 0.5 - a[:, 0]) * (c[:, 1] - a[:, 1]) - (yy + 0.5 - a[:, 1]) * (c[:, 0] - a[:, 0])) / area
    wc = ((b[:, 0] - a[:, 0]) * (yy + 0.5 - a[:, 1]) - (b[:, 1] - a[:, 1]) * (xx + 0.5 - a[:, 0])) / area
    cn = corner_normals(v, f)[t] @ r.T
    n = cn[:, 0] * (1 - wb - wc)[:, None] + cn[:, 1] * wb[:, None] + cn[:, 2] * wc[:, None]
    n /= np.maximum(np.linalg.norm(n, axis=1, keepdims=True), 1e-12)
    n[n[:, 2] < 0] *= -1  # (a face seen from behind is lit as from its front: the files' insides are not all the right way out)
    key, fill = np.array([-0.50, 0.62, 0.60]), np.array([0.70, 0.10, 0.50])
    key, fill = key / np.linalg.norm(key), fill / np.linalg.norm(fill)
    half = key + np.array([0, 0, 1.0])
    light = 0.30 + 0.62 * np.clip(n @ key, 0, None) + 0.20 * np.clip(n @ fill, 0, None) + 0.10 * np.clip(n @ (half / np.linalg.norm(half)), 0, None) ** 24
    # darker in the creases: how much nearer the neighbours are, at four distances and eight ways
    depth = np.where(hit, near, -1e9)
    dark, count = np.zeros((h, w)), 0
    for reach in (3, 7, 15, 31):
        for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (-1, -1), (1, -1), (-1, 1)):
            rise = np.roll(depth, (dy * reach, dx * reach), (0, 1)) - depth
            dark += np.clip(rise / reach - 0.25, 0, 1) * (rise < 4 * reach)
            count += 1
    light *= 1 - 0.75 * (dark / count)[hit]
    rgb = np.clip((colour[t] if np.ndim(colour) == 2 else np.array(colour)[None, :]) * light[:, None], 0, 1)
    img = np.zeros((h, w, 4))
    img[yy, xx, :3], img[yy, xx, 3] = rgb, 1.0
    # an outline where the depth jumps (the outline itself, and one thing in front of another) or the face turns sharply
    normal = np.zeros((h, w, 3))
    normal[yy, xx] = n
    edge = np.zeros((h, w), dtype=bool)
    for dx, dy in ((1, 0), (0, 1)):
        other = np.roll(depth, (dy, dx), (0, 1))
        jump = (np.abs(other - depth) > 5) | ((np.einsum("yxc,yxc->yx", normal, np.roll(normal, (dy, dx), (0, 1))) < 0.55) & hit & np.roll(hit, (dy, dx), (0, 1)))
        edge |= jump | np.roll(jump, (-dy, -dx), (0, 1))
    img[edge & hit, :3] *= 0.45
    out = Image.fromarray((img * 255).astype(np.uint8), "RGBA")
    if ground is None:
        return out.resize(size, Image.LANCZOS)
    page = Image.new("RGB", (w, h), ground)
    if shadow:  # what the part hides of the floor it stands on, seen from the same place, blurred
        floor = np.column_stack([v[:, 0], v[:, 1], np.full(len(v), v[:, 2].min())])
        fe = (floor - middle) @ r.T
        if radius is None:
            fe[:, 0] -= ((v - middle) @ r.T)[:, 0].min() / 2 + ((v - middle) @ r.T)[:, 0].max() / 2
            fe[:, 1] -= ((v - middle) @ r.T)[:, 1].min() / 2 + ((v - middle) @ r.T)[:, 1].max() / 2
        under = raster(np.column_stack([w / 2 + scale * fe[:, 0], h / 2 - scale * fe[:, 1] + 0.012 * h, scale * fe[:, 2]]), f, w, h)[1] >= 0
        soft = Image.fromarray((under * 90).astype(np.uint8), "L").filter(ImageFilter.GaussianBlur(w / 110))
        page.paste(Image.new("RGB", (w, h), (40, 38, 36)), (0, 0), soft)
    page.paste(out, (0, 0), out)
    return page.resize(size, Image.LANCZOS)


def font(size):
    return ImageFont.load_default(size)


def slug(name):  # a file's name as a picture's: with its ending, for hubbashell.3mf and hubbashell.stl are two files
    return re.sub(r"[^a-z0-9]+", "-", name.lower()).strip("-")


# ---- the steps --------------------------------------------------------------------------------------------------

def mech_files():
    return sorted((p for p in glob.glob(os.path.join(MECH, "*")) if p.lower().endswith((".3mf", ".stl"))), key=lambda p: os.path.basename(p).lower())


def one_thumb(path):  # (for a pool) a file's small picture and its facts
    bodies, name = load(path), os.path.basename(path)
    v, f, c = joined(bodies)
    picture(v, f, c, (360, 270), shadow=False).save(os.path.join(OUT, "thumbs", slug(name) + ".png"))
    return {"file": name, "thumb": "thumbs/" + slug(name) + ".png", "bodies": [b[0] for b in bodies], "triangles": int(len(f)),
            "mm": [round(float(x), 1) for x in v.max(0) - v.min(0)], "low": [round(float(x), 1) for x in v.min(0)], "bytes": os.path.getsize(path),
            "saved": DATES.get(name) or time.strftime("%Y-%m-%d %H:%M", time.localtime(os.path.getmtime(path)))}


def sheet(pool):
    os.makedirs(os.path.join(OUT, "thumbs"), exist_ok=True)
    facts = pool.map(one_thumb, mech_files())
    assert len({fact["thumb"] for fact in facts}) == len(facts), "two files of mech/ would share one picture's name"
    json.dump(facts, open(os.path.join(OUT, "files.json"), "w"), indent=1)
    per, cols, tw, th, pad = 18, 3, 360, 270, 62
    for n in range(0, len(facts), per):
        some = facts[n:n + per]
        page = Image.new("RGB", (cols * tw, -(-len(some) // cols) * (th + pad)), BG)
        draw = ImageDraw.Draw(page)
        for i, fact in enumerate(some):
            x, y = i % cols * tw, i // cols * (th + pad)
            page.paste(Image.open(os.path.join(OUT, fact["thumb"])), (x, y))
            draw.text((x + 10, y + th), fact["file"], fill=(20, 20, 20), font=font(17))
            draw.text((x + 10, y + th + 21), "%g x %g x %g mm" % tuple(fact["mm"]), fill=(70, 70, 70), font=font(14))
            draw.text((x + 10, y + th + 39), "%s triangles, saved %s" % (format(fact["triangles"], ","), fact["saved"][:10]), fill=(110, 110, 110), font=font(13))
        page.save(os.path.join(OUT, "all-files%s.png" % ("" if n == 0 else "-%d" % (n // per + 1))))


def scene(name):
    """A scene of SCENES -> (vertices, triangles, a colour a triangle), every file where the design has it; then the
    lift and the moving out, which are for the eye and are said so wherever the picture is shown."""
    names, lift, out, over, _ = SCENES[name]
    bodies, colours = [], []
    for rank, one in enumerate(names):
        _, files, cols = PARTS[one]
        loaded = [load(os.path.join(MECH, file)) for file in files]
        every = np.vstack([b[1] for bs in loaded for b in bs])
        middle = (every.min(0) + every.max(0)) / 2
        for bs, col in zip(loaded, cols):
            own = np.vstack([b[1] for b in bs])
            away = ((own.min(0) + own.max(0)) / 2 - middle) * np.array([1, 1, 0])
            move = out * away / max(float(np.linalg.norm(away)), 1e-9) + np.array([0, 0, rank * (lift + 0.05)])  # (0.05 mm: of two faces in one plane, the later part's shows)
            for b in bs:
                bodies.append((b[0], b[1] + move, b[2])), colours.append(col)
    v, f, c = joined(bodies, colours)
    return (v * np.array([1, -1, -1]) if over else v), f, c


def one_hero(name):
    picture(*scene(name), (1200, SCENES[name][4])).save(os.path.join(OUT, name + ".png"))


def heroes(pool):
    pool.map(one_hero, list(SCENES))
    shown = ["shell", "cover", "back", "newback"]
    page = Image.new("RGB", (600 * len(shown), 450 + 46), BG)
    draw = ImageDraw.Draw(page)
    for i, name in enumerate(shown):
        page.paste(Image.open(os.path.join(OUT, name + ".png")).resize((600, 450), Image.LANCZOS), (600 * i, 0))
        draw.text((600 * i + 300, 458), PARTS[name][0], fill=(30, 30, 30), font=font(24), anchor="ma")
    page.save(os.path.join(OUT, "family.png"))


FRAMES, TURN_SIZE = 120, (720, 540)  # a turn's frames (five seconds at 24 a second) and their size
TURNING = {}  # the scenes that turn (filled before the pool is made: its workers are copies of this process)


def one_frame(job):
    name, i = job
    v, f, c = TURNING[name]
    middle = (v.min(0) + v.max(0)) / 2
    across = float(np.linalg.norm((v - middle)[:, :2], axis=1).max())  # the furthest point from the upright axis: what the turn sweeps
    tall = across * math.sin(math.radians(VIEW[1])) + float(np.ptp(v[:, 2])) / 2 * math.cos(math.radians(VIEW[1]))
    return i, picture(v, f, c, TURN_SIZE, view=(VIEW[0] + 360.0 * i / FRAMES, VIEW[1]), fit=(middle, across, tall)).tobytes()


def turn(pool):
    w, h = TURN_SIZE
    for name in TURNS:
        frames = [None] * FRAMES
        for i, raw in pool.imap_unordered(one_frame, [(name, i) for i in range(FRAMES)], chunksize=2):
            frames[i] = raw
        Image.frombytes("RGB", (w, h), frames[0]).save(os.path.join(OUT, name + "-poster.png"))
        feed = ["ffmpeg", "-v", "error", "-y", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", "%dx%d" % (w, h), "-r", "24", "-i", "-"]
        subprocess.run(feed + ["-c:v", "libx264", "-pix_fmt", "yuv420p", "-crf", "22", "-preset", "slow", "-movflags", "+faststart", os.path.join(OUT, name + ".mp4")], input=b"".join(frames), check=True)
        subprocess.run(feed + ["-vf", "fps=12,scale=480:-1:flags=lanczos,split[a][b];[a]palettegen=max_colors=64:stats_mode=diff[p];[b][p]paletteuse=dither=bayer:bayer_scale=5:diff_mode=rectangle",
                               "-loop", "0", os.path.join(OUT, name + ".gif")], input=b"".join(frames), check=True)


def thinned(v, f, most):
    """The mesh with no more than `most` triangles, for the web: the points that fall in one small cube become their
    mean (the cube as small as will do), and the triangles that closed up, or come twice, go."""
    def at(cell):
        q = np.floor((v - v.min(0)) / cell).astype(np.int64)
        _, inverse = np.unique(q[:, 0] + q[:, 1] * 4096 + q[:, 2] * 4096 * 4096, return_inverse=True)
        nf = inverse[f]
        nf = nf[(nf[:, 0] != nf[:, 1]) & (nf[:, 1] != nf[:, 2]) & (nf[:, 0] != nf[:, 2])]
        nf = nf[np.unique(np.sort(nf, axis=1), axis=0, return_index=True)[1]]
        count = np.maximum(np.bincount(inverse), 1)
        return np.stack([np.bincount(inverse, weights=v[:, k]) / count for k in range(3)], axis=1), nf
    if len(f) <= most:
        return v, f
    lo, hi = float(np.ptp(v, axis=0).max()) / 4000, float(np.ptp(v, axis=0).max()) / 3
    for _ in range(18):
        mid = (lo * hi) ** 0.5
        lo, hi = (lo, mid) if len(at(mid)[1]) <= most else (mid, hi)
    nv, nf = at(hi)
    used, inverse = np.unique(nf, return_inverse=True)
    return nv[used], inverse.reshape(-1, 3)


WEB_MOST = {"shell": 70_000, "cover": 40_000, "back": 36_000, "newback": 30_000, "pieces": 22_000}  # triangles a file, at the most
WEB_SCENES = [("together", "Shell and deep back"), ("together-flat", "Shell and flat cover"), ("together-new", "Shell and the newest back"),
              ("shell", "Shell alone"), ("pieces", "The shell in its four printed pieces"), ("back", "Deep back alone"), ("newback", "Newest back alone")]


def web(_pool=None):
    os.makedirs(os.path.join(OUT, "web"), exist_ok=True)
    parts = {}
    for name, (title, files, cols) in PARTS.items():
        parts[name] = []
        for n, (file, col) in enumerate(zip(files, cols)):
            v, f, _ = joined(load(os.path.join(MECH, file)))
            v, f = thinned(v, f, WEB_MOST[name])
            low, span = v.min(0), np.maximum(np.ptp(v, axis=0), 1e-9)
            q = np.round((v - low) / span * 65535).astype("<u2").tobytes()
            # the file: "GPM1", how many points and triangles, the box's low corner and its size (mm, six floats), the points as
            # 16-bit shares of the box, zeros to a multiple of four, the triangles (16-bit numbers with under 65536 points, else 32)
            stem = name + ("-%d" % (n + 1) if len(files) > 1 else "")
            open(os.path.join(OUT, "web", stem + ".bin"), "wb").write(
                b"GPM1" + struct.pack("<II6f", len(v), len(f), *low, *span) + q + b"\0" * (-len(q) % 4) + f.astype("<u2" if len(v) < 65536 else "<u4").tobytes())
            parts[name].append({"file": stem + ".bin", "from": file, "colour": [round(x, 3) for x in col], "triangles": int(len(f))})
    data = {"parts": parts, "scenes": [{"name": n, "title": t, "parts": SCENES[n][0], "out": SCENES[n][2]} for n, t in WEB_SCENES]}
    # The case standing on its flap, as standing.png has it, to turn about (the main page lays it over that picture:
    # ?show=standing&bare). `stand`: the turn that stands the design up (stood(): a point p of the design is at
    # stand @ p, less the floor). `frame`: standing.png's own frame, so that the page can begin as the same picture:
    # its middle as the design has it, half its width and height in mm, the picture's size, and how much of it the
    # case fills. `floor`: how high the table is under stand @ p. `screen`: the picture in the hollow and its corners
    # in the design.
    v, _, _, lean, floor, glass = stood()
    view = STANDING[WEB_STANDS][0]
    stand = np.array([[-1, 0, 0], [0, math.sin(lean), math.cos(lean)], [0, math.cos(lean), -math.sin(lean)]])
    middle, rx, ry = stand_frame(v, view, whole_turn=True)
    middle = (middle + [0, 0, floor]) @ stand  # as the design has it (stand is a turn: its inverse is itself turned over)
    lit_screen().save(os.path.join(OUT, "web", "screen.png"), optimize=True)
    data["scenes"].insert(0, {"name": "standing", "title": "Standing on its flap", "parts": ["shell", "newback"], "out": 0, "view": list(view),
                              "ink": [round(x, 3) for x in INK], "ground": list(BG), "floor": round(float(floor), 3), "stand": [round(float(x), 6) for x in stand.ravel()],
                              "frame": {"at": [round(float(x), 3) for x in middle], "rx": round(float(rx), 3), "ry": round(float(ry), 3), "size": list(STAND_SIZE), "fill": STAND_FILL},
                              "screen": {"file": "screen.png", "corners": [[round(float(x), 3) for x in p] for p in glass]}})
    page = open(os.path.join(HERE, "viewer.template.html")).read()
    assert page.count("/*DATA*/{}") == 1
    open(os.path.join(OUT, "viewer.html"), "w").write(page.replace("/*DATA*/{}", json.dumps(data)))


INK = (0.17, 0.17, 0.19)  # the plastic is black, and the standing picture from the front is the one drawn to look like the device
# the picture: its view, and whether it is in the plastic's black (from behind it is in the parts' own colours, as the other pictures are)
STANDING, STAND_SIZE = {"standing": ((52.0, 14.0), True), "standing-back": ((135.0, 16.0), False)}, (1200, 900)
WEB_STANDS = "standing"  # the one of them that the web page begins as, and turns (web(), stand_frame())


def lit_screen(film=os.path.join(REPO, "media", "screens", "home.mp4"), frames=120, edge=22):
    """The first list as LEDs with nothing over it. The film has a wand in every frame, so each pixel is its middle
    value over the first four seconds, in which the wand and its light are over any one place less than half the
    time and no folder has been opened yet. `edge`: the case's face that Beagle/sim/film.py draws round the panel."""
    w, h = Image.open(film[:-4] + ".png").size
    raw = subprocess.run(["ffmpeg", "-v", "error", "-i", film, "-frames:v", str(frames), "-f", "rawvideo", "-pix_fmt", "rgb24", "-"], capture_output=True, check=True).stdout
    still = np.median(np.frombuffer(raw, np.uint8).reshape(-1, h, w, 3), axis=0).astype(np.uint8)
    return Image.fromarray(still[edge:h - edge, edge:w - edge])


def stood():
    """The shell and the newest back standing on a table: on the shell's bottom edge, leaning back on the end of
    the flap, which is at the angle its file has it. Nothing is placed by eye here either: the lean is the one at
    which the shell's lowest point and the flap's are level. The screen is a picture laid into the hollow of the
    shell's face (lit_screen()).
    -> (the points stood up, the triangles, a colour for each, the lean in radians, how high the design's floor is,
    the screen's four corners as the design has them: the picture's top left, top right, bottom left, bottom right).
    The last four points and the last two triangles are the screen."""
    files = PARTS["shell"][1] + PARTS["newback"][1]
    loaded = [load(os.path.join(MECH, file)) for file in files]
    shell, flap = np.vstack([b[1] for b in loaded[0]]), np.vstack([b[1] for b in loaded[-1]])
    up = lambda v, lean: v[:, 1] * math.cos(lean) - v[:, 2] * math.sin(lean)  # height, leaning back by `lean` from upright
    lo, hi = 0.0, math.radians(80)
    for _ in range(50):
        mid = (lo + hi) / 2
        lo, hi = (mid, hi) if up(shell, mid).min() < up(flap, mid).min() else (lo, mid)
    lean, floor = lo, up(shell, lo).min()
    assert abs(up(flap, lean).min() - floor) < 0.01 and all(up(np.vstack([b[1] for b in bs]), lean).min() > floor - 0.01 for bs in loaded), "the case does not rest on its edge and its flap"
    # the screen: the hollow in the shell's face (its inner edge, read off the face's own points), just under the rim.
    # Seen from the front the design's +x is on the left, so the picture's corners go left to right from high x to low
    face = shell[np.abs(shell[:, 2] - shell[:, 2].min()) < 0.05]
    row, col = face[np.abs(face[:, 1]) < 30], face[np.abs(face[:, 0]) < 30]
    x0, x1, y0, y1 = row[row[:, 0] < 0][:, 0].max(), row[row[:, 0] > 0][:, 0].min(), col[col[:, 1] < 0][:, 1].max(), col[col[:, 1] > 0][:, 1].min()
    glass = np.array([[x1, y1], [x0, y1], [x1, y0], [x0, y0]])  # the picture's top left, top right, bottom left, bottom right
    glass = np.column_stack([glass, np.full(4, shell[:, 2].min() + 0.6)])
    own = [col for bs, col in zip(loaded, PARTS["shell"][2] + PARTS["newback"][2]) for _ in bs] + [(0.02, 0.02, 0.02)]
    v, f, c = joined([b for bs in loaded for b in bs] + [("screen", glass, np.array([[0, 1, 2], [1, 3, 2]]))], own)
    v = np.column_stack([-v[:, 0], v[:, 1] * math.sin(lean) + v[:, 2] * math.cos(lean), up(v, lean) - floor])  # stood up, the screen toward the eye, the floor at 0
    return v, f, c, lean, floor, glass


def stand_frame(v, view, whole_turn=False):
    """The frame a standing picture is set in -> (its middle in the world, half its width, half its height, mm).
    whole_turn: a frame that holds the thing from every side at the view's height, turned about its own middle: the
    web page begins as this picture and turns it, and nothing of it may leave the frame as it goes round."""
    if not whole_turn:
        r = turned(*view)
        eye = v @ r.T
        return ((eye.min(0) + eye.max(0)) / 2) @ r, np.ptp(eye[:, 0]) / 2, np.ptp(eye[:, 1]) / 2
    middle = (v.min(0) + v.max(0)) / 2
    far = [np.abs((v - middle) @ turned(az, view[1]).T).max(0) for az in range(0, 360, 3)]
    return middle, max(e[0] for e in far), max(e[1] for e in far)


def standing(_pool=None):
    """standing.png and standing-back.png: stood(), with the screen's picture hidden wherever the case is in front of it."""
    v, f, c, lean, _, _ = stood()
    black = np.vstack([np.tile(np.array(INK), (len(f) - 2, 1)), c[-2:]])
    led, (w, h) = lit_screen(), (STAND_SIZE[0] * 2, STAND_SIZE[1] * 2)
    for name, (view, inked) in STANDING.items():
        # the frame is set here, so that the screen's place in the picture is known
        r = turned(*view)
        eye = v @ r.T
        middle, rx, ry = stand_frame(v, view, whole_turn=True)  # (both of them: the pair is then to one scale, and the first is the frame the web page turns it in)
        centre = middle @ r.T
        page = picture(v, f, black if inked else c, STAND_SIZE, view=view, fit=(middle, rx, ry))
        scale = STAND_FILL * min(w / (2 * rx), h / (2 * ry))
        p = np.column_stack([w / 2 + scale * (eye[:, 0] - centre[0]), h / 2 - scale * (eye[:, 1] - centre[1]), scale * eye[:, 2]])
        tl, tr, bl = p[-4, :2], p[-3, :2], p[-2, :2]
        if (tr - tl)[0] * (bl - tl)[1] - (tr - tl)[1] * (bl - tl)[0] > 0:  # the screen's lit side is toward the eye (from behind, its back shows through the opening under the flap: left dark)
            shown = raster(p, f, w, h)[1] >= len(f) - 2  # where the screen is the nearest thing
            back = np.linalg.inv(np.column_stack([(tr - tl) / led.width, (bl - tl) / led.height]))  # a place in the picture -> a place on the screen
            lit = led.transform((w, h), Image.AFFINE, (back[0, 0], back[0, 1], -back[0] @ tl, back[1, 0], back[1, 1], -back[1] @ tl), Image.BICUBIC)
            page.paste(lit.resize(STAND_SIZE, Image.LANCZOS), (0, 0), Image.fromarray((shown * 255).astype(np.uint8), "L").resize(STAND_SIZE, Image.LANCZOS))
        page.save(os.path.join(OUT, name + ".png"))
    return math.degrees(lean)


def check():
    cube_v = np.array([[x, y, z] for x in (0, 1) for y in (0, 1) for z in (0, 1)], dtype=np.float64)
    cube_f = np.array([[0, 1, 3], [0, 3, 2], [4, 6, 7], [4, 7, 5], [0, 4, 5], [0, 5, 1], [2, 3, 7], [2, 7, 6], [0, 2, 6], [0, 6, 4], [1, 5, 7], [1, 7, 3]])
    # the reader: a cube as a .3mf in inches, placed by a component that moves it and a build item that doubles it
    model = ('<model unit="inch"><resources><object id="1" name="cube"><mesh><vertices>%s</vertices><triangles>%s</triangles></mesh></object>'
             '<object id="2" name="held"><components><component objectid="1" transform="1 0 0 0 1 0 0 0 1 10 0 0"/></components></object></resources>'
             '<build><item objectid="2" transform="2 0 0 0 2 0 0 0 2 0 0 1"/></build></model>') % (
        "".join('<vertex x="%g" y="%g" z="%g" />' % tuple(p) for p in cube_v), "".join('<triangle v1="%d" v2="%d" v3="%d" />' % tuple(t) for t in cube_f))
    data = io.BytesIO()
    with zipfile.ZipFile(data, "w") as z:
        z.writestr("3D/3dmodel.model", model)
    (name, v, f), = read_3mf(data.getvalue())
    assert name == "cube" and len(f) == 12 and np.allclose(v.min(0), [20 * 25.4, 0, 25.4]) and np.allclose(v.max(0), [22 * 25.4, 2 * 25.4, 3 * 25.4]), (v.min(0), v.max(0))
    stl = b"\0" * 80 + struct.pack("<I", 12) + b"".join(struct.pack("<12fH", 0, 0, 0, *cube_v[t].ravel(), 0) for t in cube_f)
    assert [(len(b[1]), len(b[2])) for b in read_stl(stl, "c")] == [(8, 12)]
    # the rasteriser: from straight above a cube 40 pixels a side covers 40 x 40 pixels, all at its top's height; from a corner, three faces, six triangles
    p = np.column_stack([12 + 40 * cube_v[:, 0], 12 + 40 * cube_v[:, 1], 40 * cube_v[:, 2]])
    near, which = raster(p, cube_f, 64, 64)
    assert (which >= 0).sum() == 1600 and np.allclose(near[which >= 0], 40) and set(np.unique(which[which >= 0])) == {10, 11}, ((which >= 0).sum(), np.unique(which))
    eye = (cube_v - 0.5) @ turned(-35, 32).T
    _, which = raster(np.column_stack([150 + 120 * eye[:, 0], 150 - 120 * eye[:, 1], 120 * eye[:, 2]]), cube_f, 300, 300)
    assert len(np.unique(which[which >= 0])) == 6 and 0.2 < (which >= 0).mean() < 0.5
    # a wide triangle is cut up and still covers what it covered; the thinning keeps a mesh a mesh
    big = raster(np.array([[5.0, 5, 0], [905, 5, 0], [5, 905, 0]]), np.array([[0, 1, 2]]), 910, 910)[1]
    assert abs((big == 0).sum() - 405000) < 1000 and (big >= 0).sum() == (big == 0).sum()
    grid = np.array([[x, y, 0.0] for x in range(40) for y in range(40)])
    quads = np.array([[x * 40 + y, (x + 1) * 40 + y, x * 40 + y + 1] for x in range(39) for y in range(39)] + [[(x + 1) * 40 + y, (x + 1) * 40 + y + 1, x * 40 + y + 1] for x in range(39) for y in range(39)])
    tv, tf = thinned(grid, quads, 500)
    assert 100 < len(tf) <= 500 and tf.max() == len(tv) - 1 and np.allclose(tv[:, 2], 0)
    assert picture(cube_v, cube_f, np.tile(CLAY, (12, 1)), (80, 60)).size == (80, 60)
    print("render3d.py: all of it passed")


if __name__ == "__main__":
    if "--check" in sys.argv:
        check()
        sys.exit(0)
    steps = [a for a in sys.argv[1:] if a in ("sheet", "heroes", "turn", "web", "standing")] or ["sheet", "heroes", "turn", "web", "standing"]
    os.makedirs(OUT, exist_ok=True)
    if "turn" in steps:
        TURNING.update({name: scene(name) for name in TURNS})
    with multiprocessing.get_context("fork").Pool(max(1, (os.cpu_count() or 4) - 2)) as pool:
        for step in steps:
            began = time.time()
            {"sheet": sheet, "heroes": heroes, "turn": turn, "web": web, "standing": standing}[step](pool)
            print("%s: %.0f s" % (step, time.time() - began), flush=True)
