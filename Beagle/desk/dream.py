#!/usr/bin/env python3
"""Dream: what the panel shows when nobody has been at it for a while. Three bodies of different colours
fall round one another under their own gravity on a black screen, each a disc five pixels across trailing a fading tail: the
three-body problem, which settles into no pattern and never does the same thing twice. deskd.py starts it
(`dream_after` seconds with no probe, mouse, key or control; 0: never) over whatever shows, and it goes by
itself the moment the pointer moves or a key or button is pressed: what was there is there again, untouched.

A system begins bound (fresh(): three masses alike but not equal, set round the middle 16 to 30 pixels out,
each with a speed of its own, the whole at rest about the middle of the screen, and the motion's energy a
tenth to three tenths of what binds them, so they first fall inward and then go round and through each
other). It ends, with a fade of a second, when a body has been out of the picture for four seconds (off the
screen, or thrown out by the other two faster than they can call it back), or after four minutes; then a new
one begins in new colours. Any app can be the dream in this one's place (the setting `dream`: deskd.py).

It is a picture for nobody, on LEDs, for hours: black, three discs with tails of 72 places each and sixteen
faint stars, so never 300 pixels lit and most of those dim, and a few percent of one core (twelve frames a
second, eight steps of the bodies in each; only the places that change are drawn again).

The same picture is an app, "3 Body" in the list (apps/3body: --app; Kevin, 2026-12-13). It stays until it is
left (Escape, q: the corner's arrow), runs at twenty-five frames a second, and the probe is a fourth body in it:
it pulls the three and is not pulled, heavier the nearer the glass it is (PROBE_MASS on the glass, nothing
from PROBE_FAR mm up), at the place it points to. It does not show: the desktop puts the probe's light out
while this app has the screen (probe.py: LIGHT_IN; Settings, Light in apps). The bodies answer; that is all
there is to see of it.

The app has settings of its own (Settings' 3 Body page, which is on no list of Settings' own since 2026-12-28: the three bars in its top right corner open that page over
it): how many bodies (2 to 6), what the screen's edges are (open: a body that leaves is gone, and a new system
follows; loop: out at one edge is in at the other, and the pull goes round with it; bounce: walls), when a
new system begins by itself (Reset: when only one body is left on the screen, as soon as one leaves it, or
never), how big a body shows, how fast time goes, whether the tails show, how hard the probe pulls, and "New
system". They are body_... lines of the desktop's settings file, read when it changes; the quiet picture is as
it was whatever they say.

In the app the masses are far apart (MASSES_APP: a third of one to two and a half), a heavier body shows
bigger, and no system ends because its time is up. Along the bottom, dim, is what there is to know: each
body's mass in its own colour, how many are on the screen, how long this system has run, and the probe's
mass while it pulls (Kevin, 2026-12-13: "the masses should also be randomized, and show the data as dim text
in the bottom").

    python3 dream.py           DISPLAY, and HUBBA_RUN for its lock (one of it at a time) and, as the app, the probe
    python3 dream.py --app     the app
    python3 dream.py --check   the bodies' motion, when a system ends, the tails and how little is lit, without a display
"""
import colorsys, fcntl, math, os, random, re, select, sys, time

W, H = 135, 160
RUN = os.environ.get("HUBBA_RUN", "/run/hubba")
SETTINGS = os.environ.get("DESK_SETTINGS") or os.path.expanduser("~/.guyghtos")
AGAIN = RUN + "/3body-new"  # written anew by Settings' "New system": the app begins one
STEP_S = 0.08   # a drawn frame: twelve a second (it is a picture for nobody: it should cost next to nothing)
SUBSTEPS = 8    # steps of the bodies in a frame: so small that none of them moves a whole pixel in one, and a tail has no holes
G = 1300.0      # how hard they pull, with lengths in pixels, time in seconds and masses about 1: two bodies 30 pixels apart go round each other in about 20 s. It is the pace of the picture: more is faster, and more drawing
SOFT = 4.0      # pixels. Nearer than about this the pull grows no further: a close pass turns two bodies sharply instead of throwing them out at any speed (and the steps stay true through it)
# A tail from the body back: (so many places, so bright), the body itself first. Short bright bands and long dim
# ones, so that most of what is lit is dim; nothing under a quarter, which on the LEDs is as good as dark. Only a
# place that passes from one band to the next is drawn again: one for each band at each pixel a body moves.
BANDS = ((1, 1.0), (4, 0.85), (6, 0.68), (8, 0.54), (10, 0.43), (12, 0.35), (14, 0.29), (17, 0.25))
TAIL = sum(n for n, _ in BANDS)  # how many places a tail keeps
LEVEL = tuple(b for b, (n, _) in enumerate(BANDS) for _ in range(n))  # the band of a tail's k-th place, the body's own 0
EDGES = tuple(k for k in range(1, TAIL) if LEVEL[k] != LEVEL[k - 1])  # the first place of each band after the body's
STARS = 16      # faint points that stay where they are, a few of them changing every second
DISC = 2        # a body shows as a disc this many pixels round its place: five across (Kevin, 2026-12-13: "make the 3 bodies a circle a few pixels wide")



def spots(r):  # a disc's places about its middle: r pixels round it (0: the one place)
    return frozenset((dx, dy) for dx in range(-r, r + 1) for dy in range(-r, r + 1) if dx * dx + dy * dy <= r * r + r)


SPOTS = spots(DISC)  # 21
# The app: its frames (a step of the bodies as long as the dream's), and the probe as a body.
APP_STEP_S, APP_SUBSTEPS = 0.04, 4
PROBE_MASS = 4.0   # the probe's mass on the glass, the bodies' being about 1
PROBE_FAR = 60.0   # mm over the glass from which it weighs nothing; in between, in proportion
PROBE_SOFT = 6.0   # pixels: SOFT for the probe's pull. A body passing under the tip is turned, not shot out
MASSES_APP = (0.3, 2.5)  # the app's bodies' masses, between these (the quiet picture's: 0.7 to 1.3, alike but not equal)
MENU = {(W - 12 + i, 4 + j): 0x8C8C8C for j in (0, 3, 6) for i in range(9)}  # the app's corner: three bars, which open its settings
MENU_PAD = (W - 24, 24)  # ...and a touch from this far right, down to this row, is on them
# How a system begins (fresh, below) and when it has stopped being worth watching (gone, and Dream.tick).
RING = (16.0, 30.0)    # pixels from the middle that each body starts, between these
WARMTH = (0.1, 0.3)    # the energy of their motion as a share of what binds them, between these: under 1 they are bound, at 0.5 in balance, under it they first fall inward
OUT_S = 4.0            # a body out of the picture for longer than this, and a new system begins
FAR = 45.0             # pixels from the other two at which a body going away faster than they can hold counts as out of the picture
LONGEST_S = 240.0      # ...or after so long in any case


def near(dx, dy):  # the way to the nearest of a body's copies, where the screen goes round at its edges
    return (dx + W / 2) % W - W / 2, (dy + H / 2) % H - H / 2


def pull(m, x, y, fourth=None, loop=False):
    """How each body is pulled by the others, by Newton's law with SOFT in it -> ax, ay. `fourth`: a body
    that pulls and is not pulled (x, y, mass: the app's probe), with PROBE_SOFT in its law. `loop`: the screen
    goes round at its edges, and each pull is toward the nearest copy."""
    n = len(m)
    ax, ay = [0.0] * n, [0.0] * n
    for i in range(n):
        for j in range(i + 1, n):
            dx, dy = x[j] - x[i], y[j] - y[i]
            if loop:
                dx, dy = near(dx, dy)
            f = G * (dx * dx + dy * dy + SOFT * SOFT) ** -1.5
            ax[i] += f * m[j] * dx
            ay[i] += f * m[j] * dy
            ax[j] -= f * m[i] * dx
            ay[j] -= f * m[i] * dy
    if fourth and fourth[2] > 0:
        for i in range(n):
            dx, dy = fourth[0] - x[i], fourth[1] - y[i]
            if loop:
                dx, dy = near(dx, dy)
            f = G * fourth[2] * (dx * dx + dy * dy + PROBE_SOFT * PROBE_SOFT) ** -1.5
            ax[i] += f * dx
            ay[i] += f * dy
    return ax, ay


def probe_mass(height):  # mm over the glass -> the probe's mass as a body: PROBE_MASS on the glass, nothing from PROBE_FAR up
    return PROBE_MASS * min(max(1 - height / PROBE_FAR, 0.0), 1.0)


def step(s, dt=STEP_S / SUBSTEPS, fourth=None, edges="open"):
    """The system s = [m, x, y, u, v, ax, ay] (one of each for every body: masses, places, speeds, pulls) a
    time dt on, by velocity Verlet: half the pull's change of speed, the move, the pull anew, the other half.
    It keeps the energy from creeping over hours as a simpler step would not, and the momentum exactly (with
    no fourth body and open edges: those give and take both). `edges`: "open", "loop" (out at one edge is in
    at the other) or "bounce" (a body at an edge, going out, is turned back)."""
    m, x, y, u, v, ax, ay = s
    for i in range(len(m)):
        u[i] += dt / 2 * ax[i]
        v[i] += dt / 2 * ay[i]
        x[i] += dt * u[i]
        y[i] += dt * v[i]
        if edges == "loop":
            x[i], y[i] = (x[i] + W / 2) % W - W / 2, (y[i] + H / 2) % H - H / 2
        elif edges == "bounce":
            if abs(x[i]) > W / 2 - 1 and x[i] * u[i] > 0:
                u[i] = -u[i]
            if abs(y[i]) > H / 2 - 1 and y[i] * v[i] > 0:
                v[i] = -v[i]
    ax[:], ay[:] = pull(m, x, y, fourth, edges == "loop")
    for i in range(len(m)):
        u[i] += dt / 2 * ax[i]
        v[i] += dt / 2 * ay[i]


def energy(s):
    """-> the energy of the bodies' motion, and that of their pull on each other (negative: what binds them).
    The sum stays as it began, as far as the steps are true; under 0, not all three can part for good."""
    m, x, y, u, v = s[:5]
    moving = sum(m[i] * (u[i] * u[i] + v[i] * v[i]) for i in range(len(m))) / 2
    held = -sum(G * m[i] * m[j] / math.sqrt((x[j] - x[i]) ** 2 + (y[j] - y[i]) ** 2 + SOFT * SOFT) for i in range(len(m)) for j in range(i + 1, len(m)))
    return moving, held


def fresh(rng, count=3, masses=(0.7, 1.3)):
    """A new system, never the same twice -> s as step() takes it. Masses alike but not equal (or as far apart as `masses` says); the three set
    round the middle at uneven thirds of a turn, each RING pixels out; each given a speed of its own, any way;
    then the centre of mass put in the middle of the screen and at rest there (no momentum: it stays, and so
    the view is centred on it for good); and last the speeds scaled so that the motion's energy is WARMTH of
    what binds them, which makes the whole energy negative."""
    m = [rng.uniform(*masses) for _ in range(count)]
    turn, x, y = rng.uniform(0, math.tau), [], []
    for n in range(count):
        a, r = turn + (n + rng.uniform(-0.25, 0.25)) * math.tau / count, rng.uniform(*RING)
        x.append(r * math.cos(a)), y.append(r * math.sin(a))
    u, v = [rng.gauss(0, 1) for _ in range(count)], [rng.gauss(0, 1) for _ in range(count)]
    for q in x, y, u, v:
        mid = sum(a * b for a, b in zip(m, q)) / sum(m)
        q[:] = [b - mid for b in q]
    s = [m, x, y, u, v, *pull(m, x, y)]
    moving, held = energy(s)
    k = math.sqrt(rng.uniform(*WARMTH) * -held / moving)
    u[:], v[:] = [k * a for a in u], [k * a for a in v]
    return s


def gone(s, n, held=False):
    """Is body n out of the picture: off the screen, or thrown out by the other two (FAR pixels or more from
    the middle of them, going away, and faster than the three's pull can turn back: it is not coming home)?
    `held`: a fourth body is pulling, and may be what keeps it from the others: only off the screen counts."""
    m, x, y, u, v = s[:5]
    if not (abs(x[n]) < W / 2 and abs(y[n]) < H / 2):
        return True
    if held:
        return False
    rest = [i for i in range(len(m)) if i != n]  # the others, as one body at the middle of them
    pair = sum(m[i] for i in rest)
    dx, dy, du, dv = (q[n] - sum(m[i] * q[i] for i in rest) / pair for q in (x, y, u, v))
    d = math.hypot(dx, dy)
    return d > FAR and dx * du + dy * dv > 0 and (du * du + dv * dv) / 2 > G * (pair + m[n]) / d


# The app's settings: the body_... lines of the desktop's file (Settings' 3 Body page, opened by the app's corner), each one of these or its first.
WISHES = {"count": ("3", "2", "4", "5", "6"), "edges": ("open", "loop", "bounce"), "size": ("2", "0", "1", "3", "4"), "speed": ("1", "0.25", "0.5", "2", "4"),
          "trails": ("on", "off"), "pull": ("1", "0", "0.5", "2"), "reset": ("left", "leaves", "never")}


def wishes(path=None):
    """-> {"count": 2 to 6 bodies, "edges": "open", "loop" or "bounce", "size": a body's disc 0 to 4 pixels
    round its place, "speed": time 0.25 to 4 times as fast, "trails": whether the tails show, "pull": the
    probe's mass 0 to 2 times PROBE_MASS}, from the settings file; what is not there, or not a value there is,
    is as the app was before it had settings."""
    said = {}
    try:
        for line in open(path or SETTINGS):
            name, eq, value = line.strip().partition("=")
            if eq and name.startswith("body_"):
                said[name[5:]] = value
    except OSError:
        pass
    w = {name: said[name] if said.get(name) in values else values[0] for name, values in WISHES.items()}
    return {"count": int(w["count"]), "edges": w["edges"], "size": int(w["size"]), "speed": float(w["speed"]), "trails": w["trails"] == "on", "pull": float(w["pull"]), "reset": w["reset"]}


def letters(path=None):
    """The start-up log's 4 x 6 letters (../boot_font.h: a line a character from ' ' on, six rows, bit 3 the
    left dot) -> {character: its rows}; {} if the file is not there (then nothing is written)."""
    try:
        text = open(path or os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "boot_font.h")).read()
    except OSError:
        return {}
    return {chr(32 + n): [int(v, 16) for v in re.findall(r"0x[0-9A-Fa-f]+", row)] for n, row in enumerate(re.findall(r"^ *\{((?:0x[0-9A-Fa-f]+,? ?){6})\}", text, re.M))}


def written(text, x, y, rgb, font):  # a line of text from its top left, a dot a pixel -> {place: colour}
    return {(x + 4 * k + i, y + j): rgb for k, ch in enumerate(text) for j, row in enumerate(font.get(ch, ())) for i in range(4) if row & 8 >> i}


def figures(d, font, probe=0.0):
    """What the app says along the bottom, dim -> {place: colour}: each body's mass in its own colour (greyed
    while it is off the screen), then how many are on the screen, how long this system has run, and the
    probe's mass while it pulls."""
    out, on = {}, getattr(d, "on", [True] * len(d.tail))
    for n, m in enumerate(d.s[0]):
        out.update(written("%.1f" % m, 2 + 16 * n, H - 13, d.ink[n][2] if on[n] else 0x707070, font))
    t = int(d.age * d.step_s)
    out.update(written("%d/%d in  %d:%02d%s" % (sum(on), len(on), t // 60, t % 60, "  pull %.1f" % probe if probe > 0 else ""), 2, H - 6, 0xA0A0A0, font))  # (dim, and not so dim that the LEDs lose it: 0x80 was)
    return out


def colour(hue, grey, share):
    """-> 0xRRGGBB of a hue (a turn of the wheel is 1), `grey` the full colour's share of it (0: white), at
    `share` of full brightness. (No curve on the brightness: on the LEDs anything under a quarter is as good as dark.)"""
    r, g, b = colorsys.hsv_to_rgb(hue % 1.0, grey, share)
    return round(r * 255) << 16 | round(g * 255) << 8 | round(b * 255)


def star(k, epoch):  # star k in the epoch-th second: where it is and its colour (a few move on each second). Colours, half bright: a grey that dim does not show on the LEDs
    seed = (k * 7919 + (epoch // (3 + k % 5)) * 104729) % 2147483647
    return seed % W, (seed // W) % H, colour((seed % 360) / 360, 0.6, 0.45 + (seed % 7) / 20)


class Dream:
    """The picture, with no X in it: the system, the three tails, the stars, and which pixels are lit in what
    colour. tick() is one drawn frame and says what to draw."""

    def __init__(self, rng, step_s=STEP_S, substeps=SUBSTEPS, count=3, edges="open"):
        self.step_s, self.substeps = step_s, substeps  # a frame's time, and the steps of the bodies in it (the app's are other than the dream's)
        self.count, self.edges = count, edges  # how many bodies; what the screen's edges are (step())
        self.size, self.by_mass, self.masses = DISC, False, (0.7, 1.3)  # a body's disc, pixels round its place; whether a heavier one shows bigger (the app's); the masses' range
        self.trails, self.fixed = True, {}  # whether the tails show; what is always there, under everything {place: colour} (the app's corner and its figures)
        self.reset, self.longest = "gone", LONGEST_S  # when a new system begins by itself (tick()); after how long in any case (None: never)
        self.redo = True  # every place is to be looked at again (the first frame; the app, when a setting changed)
        self.rng, self.frames = rng, rng.randrange(100000)  # (frames: the stars' clock, which starts anywhere)
        self.sky, self.lit, self.touched = {}, {}, set()  # the stars {place: colour}; the screen as it was last drawn {place: colour}, dark places not in it; the places to look at again
        self.begin()

    def begin(self):
        """A new system in new colours, a third of the wheel between the bodies, and its tails empty."""
        n = self.count
        self.s, hue = fresh(self.rng, n, self.masses), self.rng.random()
        self.sizes()
        self.ink = [[colour(hue + k / n, 1.0 if b else 0.45, share) for b, (_, share) in enumerate(BANDS)] for k in range(n)]  # [body][band] (the body itself whiter than its tail)
        self.tail = [[] for _ in range(n)]   # each body's last TAIL places, the newest first
        self.last = [{} for _ in range(n)]   # {place: the count of its moves when the body was last there}, for the places in its tail
        self.moves = [0] * n
        self.age, self.away, self.dim = 0, [0] * n, 0  # frames it has lived; frames each body has been out of the picture; bands dimmer than it should be (the fade at its end)

    def sizes(self):  # each body's disc: `size` pixels round its place, or by its mass that of a body of mass 1
        self.disc = [spots(max(0, round(self.size * math.sqrt(m))) if self.by_mass else self.size) for m in self.s[0]]

    def fix(self, places):  # what is always there is now this
        self.touched.update(self.fixed), self.touched.update(places)
        self.fixed = places

    def come(self, n, p):
        """Body n has come to place p: its tail a place longer at the head and, once full, a place shorter at
        the end. The places whose look that changes are touched: the new one, the one that left, and the
        first of each band, which was the last of the band before."""
        tail, last = self.tail[n], self.last[n]
        self.moves[n] += 1
        tail.insert(0, p)
        last[p] = self.moves[n]
        if len(tail) > TAIL:
            old = tail.pop()
            if last[old] == self.moves[n] - TAIL:  # (the body has not been there again since: else the place stays in the tail, as its later visit)
                del last[old]
            self.touched.add(old)
        self.touched.add(p)
        self.touched.update(tail[k] for k in EDGES if k < len(tail))

    def shows(self, p):
        """-> the colour place p should have: that of the brightest body or tail on it (a body's disc in its own
        brightest; a tail's latest visit, where it crosses itself; the brighter, where two cross), else a
        star's, else 0 for dark."""
        best, rgb = len(BANDS), self.sky.get(p) or self.fixed.get(p, 0)
        for n in range(len(self.tail)):
            when, b = self.last[n].get(p), len(BANDS)
            if self.tail[n] and (p[0] - self.tail[n][0][0], p[1] - self.tail[n][0][1]) in self.disc[n]:
                b = self.dim
            elif when is not None and self.trails:
                b = LEVEL[self.moves[n] - when] + self.dim
            if b < best:
                best, rgb = b, self.ink[n][b]
        return rgb

    def tick(self, fourth=None):
        """One frame: the bodies their steps on and their tails after them; the stars of this second; the
        fade and the new system when this one has had its time. `fourth`: the app's probe as a body, (x, y,
        mass) from the middle of the screen. -> {colour: [places]}: all there is to draw for the screen to
        show it, 0 being dark."""
        if self.dim >= len(BANDS):  # (faded out, and drawn so: nothing of it is left on the screen)
            self.begin()
        s, held, bodies = self.s, bool(fourth and fourth[2] > 0), range(len(self.tail))
        were = [tail[0] if tail else None for tail in self.tail]
        for _ in range(self.substeps):
            step(s, fourth=fourth, edges=self.edges)
            for n in bodies:
                p = math.floor(W / 2 + s[1][n]), math.floor(H / 2 + s[2][n])
                if not self.tail[n] or self.tail[n][0] != p:
                    self.come(n, p)
        self.age += 1
        # When a new system begins by itself (`reset`). "gone", the quiet picture's: a body out of the picture
        # (gone(), above). The app's: "left", only one body is left on the screen (two still make a system:
        # Kevin, 2026-12-13, "if we have 2 left it shouldnt reset"); "leaves", as soon as one is off the screen;
        # "never". Each for OUT_S on end; with the edges closed none can leave.
        self.on = [abs(s[1][n]) < W / 2 and abs(s[2][n]) < H / 2 for n in bodies]
        if self.reset == "left":
            self.away = [self.away[0] + 1 if sum(self.on) < 2 else 0] * len(self.on)
        else:
            self.away = [self.away[n] + 1 if self.edges == "open" and (gone(s, n, held) if self.reset == "gone" else self.reset == "leaves" and not self.on[n]) else 0 for n in bodies]
        if self.dim or max(self.away) * self.step_s > OUT_S or (self.longest and self.age * self.step_s > self.longest):
            self.dim += self.age % 2  # a band dimmer every other frame, still moving: a second and a bit until all of it is dark
            self.touched.update(*self.last)
        if self.redo:
            self.touched.update(*self.last), self.touched.update(self.fixed), self.touched.update(self.sky)
        for n in bodies:  # the discs: where each body was a frame ago and where it is (all of them while it fades)
            for mid in (were[n], self.tail[n][0]) if self.dim or self.redo or were[n] != self.tail[n][0] else ():
                if mid:
                    self.touched.update((mid[0] + dx, mid[1] + dy) for dx, dy in self.disc[n])
        self.redo = False
        second = round(1 / self.step_s)  # frames in about a second
        if self.frames % second == 0:
            self.touched.update(self.sky)
            self.sky = {(x, y): rgb for x, y, rgb in (star(k, self.frames // second) for k in range(STARS))}
            self.touched.update(self.sky)
        self.frames += 1
        draw = {}
        for p in self.touched:
            if 0 <= p[0] < W and 0 <= p[1] < H:  # (a tail goes on off the screen, undrawn, so that what is left on it still runs out)
                rgb = self.shows(p)
                if self.lit.get(p, 0) != rgb:
                    draw.setdefault(rgb, []).append(p)
                    self.lit[p] = rgb
                    if not rgb:
                        del self.lit[p]
        self.touched.clear()
        return draw


def check():
    rng = random.Random(1)
    # the bodies: bound from the start; the middle of them stays in the middle of the screen and the energy is
    # kept through 20 s of each of a dozen systems; none moves a pixel in a step
    for _ in range(12):
        s = fresh(rng)
        m, x, y, u, v = s[:5]
        began, fastest = sum(energy(s)), 0.0
        assert began < 0 and 0.7 <= min(m) < max(m) <= 1.3, "a system is not bound, or its masses are not as said"
        assert all(RING[0] * 0.3 < math.hypot(x[i], y[i]) < RING[1] * 1.7 for i in range(3))
        for _ in range(2000):
            step(s)
            fastest = max(fastest, max(map(abs, u + v)))
        assert fastest * STEP_S / SUBSTEPS < 1, "a body moves a pixel in a step: its tail would have holes"
        assert all(abs(sum(m[i] * q[i] for i in range(3))) < 1e-9 for q in (x, y, u, v)), "the centre of mass has moved"
        assert abs(sum(energy(s)) - began) < 0.01 * -began, "the energy is not kept to a hundredth"
    # a pair that has thrown the third out: it counts as gone while still on the screen, a slow one that far out
    # does not; the fade begins OUT_S later and not before, and a new system follows it with nothing of the old left
    d = Dream(random.Random(2))
    old = d.s = [[1.0, 1.0, 1.0], [-25.0, -25.0, 50.0], [-2.0, 2.0, 0.0], [3.6, -11.6, 8.0], [0.0, 0.0, 0.0]]
    old += pull(*old[:3])
    assert sum(energy(old)) < 0 and gone(old, 2) and not gone(old, 0) and not gone(old, 1)
    assert not gone([*old[:3], [0.0, 0.0, 3.0], old[4]], 2) and gone([old[0], [0.0, 0.0, 70.0], *old[2:]], 2)  # (slow: it will be back. Off the screen: gone, whatever its speed)
    ticks = 0
    while not d.dim:
        d.tick()
        ticks += 1
    assert ticks == int(OUT_S / STEP_S) + 1, ticks
    while d.s is old:
        d.tick()
        ticks += 1
    assert ticks <= int(OUT_S / STEP_S) + 2 * len(BANDS) + 3 and d.age == 1 and d.dim == 0 and max(map(len, d.tail)) <= SUBSTEPS
    assert len(d.lit) <= STARS + 3 * (SUBSTEPS + len(SPOTS)) and sum(energy(d.s)) < 0
    d.age = int(LONGEST_S / STEP_S)  # ...and one that has had its time ends the same way
    d.tick(), d.tick()
    assert d.dim == 1
    # the picture: what tick() says to draw, drawn, is at every moment each tail in its bands (the brightest
    # where they cross), the stars and nothing else, through more than a system's whole life and its end;
    # never more than the three tails and the stars lit, most of that dim
    d, screen, most, systems = Dream(random.Random(3)), {}, 0, set()
    for f in range(int(LONGEST_S / STEP_S) + 600):
        for rgb, places in d.tick().items():
            assert len(places) == len(set(places)) and all(0 <= x < W and 0 <= y < H for x, y in places)
            for p in places:
                assert screen.get(p, 0) != rgb  # (nothing drawn that was so already)
                screen[p] = rgb
                if not rgb:
                    del screen[p]
        most = max(most, len(screen))
        systems.add(id(d.s))
        if f % 5 == 0 or d.dim or d.age < 3:
            want = dict(d.sky)
            discs = [(d.dim, n, (d.tail[n][0][0] + dx, d.tail[n][0][1] + dy)) for n in range(3) if d.tail[n] for dx, dy in SPOTS]  # each body's disc, in its brightest
            for b, n, p in sorted([(LEVEL[k] + d.dim, n, p) for n in range(3) for k, p in enumerate(d.tail[n])] + discs, reverse=True):
                if b < len(BANDS):
                    want[p] = d.ink[n][b]
            assert screen == {p: rgb for p, rgb in want.items() if 0 <= p[0] < W and 0 <= p[1] < H}, "the screen is not the picture"
    assert len(systems) > 1 and 150 < most <= 3 * (TAIL + len(SPOTS)) + STARS < 300, most
    assert most / (W * H) < 0.014, "more than a seventieth of the panel is lit"
    assert len(SPOTS) == 21 and (DISC, 0) in SPOTS and (DISC, DISC) not in SPOTS  # a disc five across, its corners off
    assert BANDS[0] == (1, 1.0) and min(share for _, share in BANDS) >= 0.25 and sum(n for n, share in BANDS if share < 0.5) > TAIL / 2
    assert len(LEVEL) == TAIL and LEVEL[0] == 0 and LEVEL[1] == 1 and LEVEL[-1] == len(BANDS) - 1 and len(EDGES) == len(BANDS) - 1
    for k in range(200):  # a body a pixel on: so few places to look at again, however long its tail
        d.come(0, (k % 90, 3 + k // 90))
        assert len(d.touched) <= len(BANDS) + 1
        d.touched.clear()
    assert len(d.tail[0]) == TAIL == len(d.last[0])
    assert colour(0, 1, 1) == 0xFF0000 and colour(0, 1, 0) == 0 and colour(1 / 3, 1, 1) == 0x00FF00 and colour(0, 0, 1) == 0xFFFFFF
    assert len({d.ink[n][b] for n in range(3) for b in range(len(BANDS))}) == 3 * len(BANDS)  # every body its own colours, every band its own
    assert all(0 <= x < W and 0 <= y < H and 0x202020 < v <= 0xFFFFFF and max(v >> 16, v >> 8 & 255, v & 255) >= 110 for x, y, v in (star(k, e) for k in range(STARS) for e in range(50)))
    assert sum(star(k, 10) != star(k, 11) for k in range(STARS)) < STARS  # not all of them at once
    # the app's probe as a fourth body: heavier the nearer the glass, nothing from PROBE_FAR up; a body at rest
    # beside it falls toward it; with no mass it changes nothing; under it at its heaviest no body moves a
    # pixel in a step; and a body it holds away from the other two does not count as thrown out
    assert probe_mass(0) == PROBE_MASS and probe_mass(PROBE_FAR / 2) == PROBE_MASS / 2 and probe_mass(PROBE_FAR) == 0 == probe_mass(300) and probe_mass(-3) == PROBE_MASS
    m, x, y = [1.0, 1.0, 1.0], [0.0, 40.0, -40.0], [0.0, 30.0, 30.0]
    assert pull(m, x, y, (10.0, 0.0, 0.0)) == pull(m, x, y) and pull(m, x, y, (10.0, -20.0, PROBE_MASS))[0][0] > pull(m, x, y)[0][0] and pull(m, x, y, (10.0, -20.0, PROBE_MASS))[1][0] < pull(m, x, y)[1][0]
    for seed in range(6):
        d, fastest = Dream(random.Random(seed), APP_STEP_S, APP_SUBSTEPS), 0.0
        for f in range(750):  # half a minute of the app, the probe on the glass going round the middle
            d.tick((30 * math.cos(f / 20), 30 * math.sin(f / 20), PROBE_MASS))
            fastest = max(fastest, max(map(abs, d.s[3] + d.s[4])))
        assert fastest * APP_STEP_S / APP_SUBSTEPS < 1, fastest
    assert APP_STEP_S / APP_SUBSTEPS == STEP_S / SUBSTEPS  # a step of the bodies as long as the dream's
    # the app's settings: any number of bodies from two to six, bound and at rest about the middle; the edges
    # closed either way, and no body is ever off the screen, however the probe throws them; round the edges the
    # pull goes the short way; the discs' sizes; what the settings' file says, and what it does not
    for count in (2, 5, 6):
        s = fresh(rng, count)
        assert len(s[0]) == count == len(s[5]) and sum(energy(s)) < 0 and all(abs(sum(a * b for a, b in zip(s[0], q))) < 1e-9 for q in s[1:5])
    assert near(W - 2.0, 0.0) == (-2.0, 0.0) and near(3.0, -(H - 1.0)) == (3.0, 1.0)
    two = ([1.0, 1.0], [-60.0, 60.0], [0.0, 0.0])  # 120 apart across the screen, 15 round its edge
    assert pull(*two)[0][0] > 0 > pull(*two, loop=True)[0][0] and abs(pull(*two, loop=True)[0][0]) > 20 * pull(*two)[0][0]
    for edges in ("loop", "bounce"):
        d = Dream(random.Random(4), APP_STEP_S, 4 * APP_SUBSTEPS, 5, edges)  # five bodies at four times the speed, the probe at its heaviest going round
        d.fixed, screen = MENU, {}
        for f in range(600):
            for rgb, places in d.tick((40 * math.cos(f / 9), 40 * math.sin(f / 9), 2 * PROBE_MASS)).items():
                for p in places:
                    screen[p] = rgb
            assert all(abs(x) <= W / 2 + 1 and abs(y) <= H / 2 + 1 for x, y in zip(d.s[1], d.s[2])), edges
            assert max(d.away) == 0 and (d.dim or d.age == f + 1)  # none is ever out; it ends only when its time is up
        assert len(d.tail) == 5 == len(d.ink) and len({ink[0] for ink in d.ink}) == 5 and all(screen.get(p) for p in MENU)  # five colours; the corner's bars are there
    assert [len(spots(r)) for r in range(5)] == [1, 9, 21, 37, 69] and spots(DISC) == SPOTS and len(MENU) == 27 and all(x >= MENU_PAD[0] and y < MENU_PAD[1] for x, y in MENU)
    d = Dream(random.Random(5))
    d.size, d.trails = 4, False  # big bodies and no tails: three discs and the stars, nothing else
    d.sizes()
    for f in range(100):
        d.tick()
    assert len(d.lit) <= 3 * 69 + STARS and len(d.lit) > 100
    # the app's bodies: masses far apart, a heavier one bigger; and when a new system begins by itself: with
    # "left" not while two are on the screen, with "leaves" once one is off it, with "never" not at all, and
    # in none of them because its time is up
    d = Dream(random.Random(6), APP_STEP_S, APP_SUBSTEPS, 6)
    d.masses, d.by_mass, d.longest = MASSES_APP, True, None
    seen = []
    for _ in range(40):
        d.begin()
        seen += d.s[0]
        assert all(MASSES_APP[0] <= m <= MASSES_APP[1] for m in d.s[0]) and [len(a) for a in d.disc] == [len(spots(round(DISC * math.sqrt(m)))) for m in d.s[0]]
    assert min(seen) < 0.6 and max(seen) > 2.0 and len({len(spots(round(DISC * math.sqrt(m)))) for m in seen}) >= 3  # light ones and heavy ones, three sizes of disc at the least
    def run(reset, xs, frames=int(2 * OUT_S / APP_STEP_S)):  # three bodies standing at these places across the screen (no pull to speak of: far apart, and little time), so many frames -> whether a new system began
        d = Dream(random.Random(7), APP_STEP_S, APP_SUBSTEPS)
        d.reset, d.longest = reset, None
        d.s = [[1e-9] * 3, list(xs), [-60.0, 0.0, 60.0], [0.0] * 3, [0.0] * 3, [0.0] * 3, [0.0] * 3]
        was = d.s
        for _ in range(frames):
            d.tick()
        return d.s is not was
    far = W  # (off the screen to the right)
    assert not run("left", (0.0, 0.0, far)) and run("left", (0.0, far, far)) and run("leaves", (0.0, 0.0, far)) and not run("leaves", (0.0, 0.0, 0.0))
    assert not run("never", (far, far, far)) and not run("left", (0.0, 0.0, 0.0), int((LONGEST_S + 5) / APP_STEP_S) // 8)
    d = Dream(random.Random(8), APP_STEP_S, APP_SUBSTEPS)
    d.longest = None
    d.age = int(2 * LONGEST_S / APP_STEP_S)  # (twice the quiet picture's time gone: the app's goes on)
    d.tick(), d.tick()
    assert d.dim == 0
    # what the app writes along the bottom: the letters read from the start-up log's file, a line of them as dots,
    # each body's mass in its own colour and a line of figures under them, inside the screen
    font = letters()
    assert len(font) == 95 and font["!"] == [4, 4, 4, 0, 4, 0] and font[" "] == [0] * 6 and letters("/nonexistent") == {} and written("x", 0, 0, 5, {}) == {}
    assert written("!!", 10, 20, 7, font) == {(11 + 4 * k, 20 + j): 7 for k in (0, 1) for j in (0, 1, 2, 4)}
    d = Dream(random.Random(9), APP_STEP_S, APP_SUBSTEPS, 6)
    d.tick()
    said = figures(d, font, 2.25)
    assert said and all(0 <= x < W and H - 13 <= y < H for x, y in said) and {d.ink[n][2] for n in range(6)} <= set(said.values()) and 0xA0A0A0 in said.values()
    assert len(figures(d, font)) < len(said)  # (the probe's mass is said only while it pulls)
    d.fix(said)
    d.tick()
    assert all(d.lit.get(p) for p in said if not any((p[0] - t[0][0], p[1] - t[0][1]) in disc for t, disc in zip(d.tail, d.disc)))  # ...and it is on the screen, under the bodies
    import tempfile
    with tempfile.NamedTemporaryFile("w", suffix=".desk") as f:
        assert wishes(f.name) == {"count": 3, "edges": "open", "size": 2, "speed": 1.0, "trails": True, "pull": 1.0, "reset": "left"} == wishes("/nonexistent/file")
        f.write("level=4096\nbody_count=5\nbody_edges=loop\nbody_size=4\nbody_speed=0.25\nbody_trails=off\nbody_pull=0\nbody_reset=never\n"), f.flush()
        assert wishes(f.name) == {"count": 5, "edges": "loop", "size": 4, "speed": 0.25, "trails": False, "pull": 0.0, "reset": "never"}
        f.write("body_count=99\nbody_edges=walls\nbody_speed=fast\nbody_reset=now\n"), f.flush()  # nonsense: as if not there
        assert wishes(f.name) == {"count": 3, "edges": "open", "size": 4, "speed": 1.0, "trails": False, "pull": 0.0, "reset": "left"}
    out = [[1.0, 1.0, 1.0], [-25.0, -25.0, 50.0], [-2.0, 2.0, 0.0], [3.6, -11.6, 8.0], [0.0, 0.0, 0.0]]  # (the pair that has thrown the third out, as above)
    assert gone(out, 2) and not gone(out, 2, True) and gone([out[0], [0.0, 0.0, 70.0], *out[2:]], 2, True)
    print("dream.py: all of it passed")


def main(app=False):
    from Xlib import X, display

    os.makedirs(RUN, exist_ok=True) if not os.path.isdir(RUN) else None
    lock = open(os.path.join(RUN if os.access(RUN, os.W_OK) else "/tmp", "dream.lock"), "w")
    try:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except OSError:
        return  # one is dreaming already
    d = display.Display()
    screen = d.screen()
    root = screen.root
    win = root.create_window(0, 0, W, H, 0, screen.root_depth, X.InputOutput, X.CopyFromParent, background_pixel=0, override_redirect=True,
                             event_mask=X.ExposureMask | X.ButtonPressMask | X.KeyPressMask | (0 if app else X.PointerMotionMask))  # (the app has no use for the pointer's moves: the probe's place is Hubba's file)
    win.set_wm_name("3 Body" if app else "Dream")  # (deskd.py knows the quiet picture by its name: that one is no app, and goes by itself)
    win.change_property(d.intern_atom("_HUBBA_NO_DWELL"), d.intern_atom("CARDINAL"), 32, [1])  # (a probe held still over it clicks nothing)
    if app:
        from lightsdk import light  # (its probe(): Hubba's `magnet` file, read)
    nothing = win.create_pixmap(1, 1, 1)  # the pointer's arrow is not part of the picture: over this window it is a cursor with nothing in it
    nothing.fill_rectangle(nothing.create_gc(foreground=0), 0, 0, 1, 1)
    win.change_attributes(cursor=nothing.create_cursor(nothing, (0, 0, 0), (0, 0, 0), 0, 0))
    win.map()
    # Every key while it shows is this program's (and wakes it), without the keys being taken from the app
    # underneath for good: the grab ends with the connection. (The app: the keys are its own, as any app's.)
    if app:
        win.set_input_focus(X.RevertToPointerRoot, X.CurrentTime)
    else:
        root.grab_key(X.AnyKey, X.AnyModifier, True, X.GrabModeAsync, X.GrabModeAsync)
    d.sync()
    was = root.query_pointer()
    began = time.monotonic()
    frame_s = APP_STEP_S if app else STEP_S
    dream = Dream(random.Random(), frame_s, APP_SUBSTEPS if app else SUBSTEPS)  # (seeded by the system here, after warm.py's copy was made: no two alike)
    wish, seen, menu = {}, None, 0  # the app's settings as last read; their file's time then, and "New system"'s; the Settings page it has opened (its process; 0: none)

    def look():  # the app's settings, when they have changed or a new system is asked for: taken up, and all of the picture drawn again
        nonlocal wish, seen
        now = tuple(os.stat(f).st_mtime_ns if os.path.exists(f) else 0 for f in (SETTINGS, AGAIN))
        if now == seen:
            return
        new = wishes()
        again = (seen is not None and now[1] != seen[1]) or (dream.count, dream.edges) != (new["count"], new["edges"])
        wish, seen = new, now
        dream.count, dream.edges, dream.size, dream.trails, dream.reset = new["count"], new["edges"], new["size"], new["trails"], new["reset"]
        dream.substeps = max(1, round(APP_SUBSTEPS * new["speed"]))
        if again:
            dream.begin()
        dream.sizes()
        win.clear_area()
        dream.lit.clear()
        dream.redo = True

    def page():  # the app's settings' page, over it (probe.py: settings_page)
        nonlocal menu
        import probe
        menu = probe.settings_page("body", (d.fileno(), lock.fileno()))

    if app:
        dream.masses, dream.by_mass, dream.longest = MASSES_APP, True, None
        font = letters()
        look()
        dream.begin()  # (with the app's masses)
        dream.fix({**MENU, **figures(dream, font)})
    pens = {}  # {colour: a graphics context that draws in it}: asking for a point is then one request, not two (a request is 0.13 ms of the board's time, and they are most of what this costs)

    def paint(draw):  # {colour: [places]} on the window, a request a colour
        if len(pens) > 64:  # (the colours of systems and stars gone by)
            for pen in pens.values():
                pen.free()
            pens.clear()
        for rgb, places in draw.items():
            if rgb not in pens:
                pens[rgb] = win.create_gc(foreground=rgb)
            win.poly_point(pens[rgb], X.CoordModeOrigin, places)

    while True:
        now = time.monotonic()
        t = now - began
        at = light.probe() if app else None  # where the probe points, and how high over the glass it is
        if app and int(t) != int(t - frame_s):  # once a second
            look()
            dream.fix({**MENU, **figures(dream, font, probe_mass(at["height"]) * wish["pull"] if at else 0.0)})
            if menu and os.waitpid(menu, os.WNOHANG)[0]:  # its settings' page has gone
                menu = None
                if os.environ.get("DESK_SKIN") != "light":  # the Mac skin's menu bar came up with the page, and stayed: this window on top again (the Light skin has none, and its arrow is to stay over this)
                    win.configure(stack_mode=X.Above)
        paint(dream.tick((at["x"] - W / 2, at["y"] - H / 2, probe_mass(at["height"]) * wish["pull"]) if at else None))
        d.flush()
        # The frame's time is waited out whatever comes meanwhile. (Until 2026-12-13 14:10 an event ended the
        # wait and the next frame began at once: nothing to the quiet picture, which any event ends, but in the
        # app every press, and every move of a wand, was a frame more, and the bodies ran faster under a hand.)
        while True:
            select.select([d.fileno()], [], [], max(0.0, now + frame_s - time.monotonic()))
            while d.pending_events():
                e = d.next_event()
                if app and e.type == X.KeyPress and d.keycode_to_keysym(e.detail, 0) in (0xFF1B, ord("q")):
                    return  # Escape, q: the app is left
                if app and e.type == X.KeyPress and d.keycode_to_keysym(e.detail, 0) in (0xFF0D, 0xFFC0, 0xFF09, 0xFFBE, 0xFFBF) and not menu:
                    page()  # OK, Next (F3), A, B: its settings, as the corner's bars
                if app and e.type == X.ButtonPress and e.detail == 1 and e.event_x >= MENU_PAD[0] and e.event_y < MENU_PAD[1] and not menu:
                    page()  # the corner's bars: its settings, over it
                if not app and e.type in (X.KeyPress, X.ButtonPress, X.MotionNotify):
                    return  # someone is there
                if e.type == X.Expose and e.count == 0:  # (something covered it and went: all of it again)
                    win.clear_area()
                    draw = {}
                    for p, rgb in dream.lit.items():
                        draw.setdefault(rgb, []).append(p)
                    paint(draw)
            if time.monotonic() >= now + frame_s:
                break
        if not app and int(t * 4) != int((t - STEP_S) * 4):  # four times a second: the pointer moved over a window that is not this one (deskd.py's arrow, its keyboard)
            p = root.query_pointer()
            if (p.root_x, p.root_y) != (was.root_x, was.root_y):
                return


if __name__ == "__main__":
    if "--check" in sys.argv:
        check()
    else:
        try:
            main("--app" in sys.argv)
        except Exception as gone_away:  # the X server stopped under it (the desktop begun afresh): that is the end of the dream, and nothing to say
            if type(gone_away).__name__ != "ConnectionClosedError":
                raise
