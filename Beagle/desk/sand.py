#!/usr/bin/env python3
"""Sand: a falling-sand toy that takes the whole 135 x 160 screen (README.md: the apps).

A touch pours grains where the pointer is. They fall, pile and slide, and the colour drifts
through the rainbow as it pours, so a pile comes out in stripes. At the start a little of it
pours by itself across the top: the screen is never empty, and what a touch will do is shown.

    a touch         pours, for as long as it is down, along the way the pointer goes
    the wheel, F3   the colour stepped by hand (the square in the top right corner shows it)
    F1, Return      clears: a rainbow line wipes the picture down
    F2              a shake by hand: everything is thrown into the air
    space           pours a little where the pointer is
    the arrows      turn which way is down (only while no tilt sensor answers)
    Escape, q       leave (and deskd.py's arrow in the top left corner cuts the app off)

The tilt sensor, if the board has one (the file /run/hubba/tilt: "x y z n", which way things
fall in g, and the shakes counted): down is where it says, to the nearest eighth of a turn,
so the piles run to the low side; lying flat nothing moves; a shake throws everything up.
With no sensor down is down the picture.

The screen is LEDs and the panel's supply cannot take a mostly lit one. So the background is
black and there are never more than CAP grains: when one more is poured the oldest goes (it
is mostly at the bottom of a pile, which then sinks a little). What is lit is at the most
CAP grains, the colour's square and the clearing line: LIT_MOST pixels, 15 % of the screen.

It is pure Python on a small board, so only what moves costs: a grain that could not move
sleeps until a cell downhill of it empties or down changes (Sand.active), and only the cells
that changed are drawn, as one PolyPoint request a colour (Points, below).
Measured on the board, 2026-12-13, on a second X screen, the board busy with other work
(load 5 on its four cores): while a touch pours, 250 to 300 grains moving, a step is 2 ms
and its drawing 2.5 ms, and 30 steps a second are held; at the cap with the oldest going,
500 moving, 3.5 and 4.5 ms; all 3000 in the air after a shake, 45 ms at the longest (22 a
second), 20 ms on average over that second.

    python3 sand.py            the toy
    python3 sand.py --time     the same, and a line a second to stderr: steps, ms a step and its drawing, grains moving
    python3 sand.py --check    the pure parts, without an X server
HUBBA_RUN names another folder than /run/hubba for the tilt file.
"""
import colorsys, math, os, random, select, struct, sys, time

TILT = os.environ.get("HUBBA_RUN", "/run/hubba") + "/tilt"
CAP = 3000  # the most grains there ever are. Chosen by speed, not by light: all of them in the air at once is a 45 ms step on the board
HUES = 32  # the rainbow, in so many colours: a frame is at the most this many requests and one for black
STRIPE = 40  # grains poured to one step of the colour: once round the rainbow in 1280
POUR = 7  # grains a step while the touch is down: some 200 a second
STEPS = 30  # steps a second, at the most
FALL = 3  # cells a step a grain falls with nothing under it
REACH = 2  # a touch pours within so many pixels of the pointer
JUMP = 30  # pixels from one place of the pointer to the next that are not poured along: the probe's fit jumps now and then
FLAT = 0.25  # g along the screen under which the panel is lying flat and nothing falls (15 degrees of tilt)
SNAP = 0.09  # of an eighth of a turn (4 degrees): nearer than that to one of the eight ways, down is that way
WIPE = 8  # rows the clearing line takes a step: the whole screen in two thirds of a second
DEMO = 45  # steps the toy pours by itself at the start
SWATCH = 5  # the colour's square, in its own walled 7 x 7 corner
LIT_MOST = CAP + SWATCH * SWATCH + 135  # the grains, the square, the clearing line across the screen

DIRS = [(1, 0), (1, 1), (0, 1), (-1, 1), (-1, 0), (-1, -1), (0, -1), (1, -1)]  # the eight ways down can be: eighths of a turn from "to the right", through "down the picture"
DOWN = 2


def walls(W, H):
    """What the sand cannot be in: deskd.py's arrow has the top left 14 x 14, over this window, and sand
    under it would be sand gone. And the colour's square, top right. (deskd.py's keyboard tab, bottom
    right, is put away while an app has the whole screen: that corner is the sand's.)"""
    return [(0, 0, 14, 14), (W - SWATCH - 2, 0, SWATCH + 2, SWATCH + 2)]


class Sand:
    """The grains, with no X in them.

    The screen is a list of cells with a wall all round it, so nothing asks where the edge is:
    0 is empty, -1 a wall, anything else the grain there. A grain is a number from 1 to cap, in
    the order they were poured, round and round: pouring number g again first takes the old g
    away, which is how there are never more than cap. A move is an offset in the list; down is
    three of them: straight on, and the two ways an eighth of a turn to either side.
    """

    def __init__(self, W, H, cap, walled=()):
        self.W, self.H, self.S, self.cap = W, H, W + 2, cap
        S = self.S
        self.grid = grid = [0] * (S * (H + 2))
        grid[:S] = grid[-S:] = [-1] * S
        grid[::S] = grid[S - 1::S] = [-1] * (H + 2)
        for x, y, w, h in walled:
            for row in range(y, y + h):
                at = (row + 1) * S + x + 1
                grid[at:at + w] = [-1] * w
        self.pos = [0] * (cap + 1)  # where grain g is (0: there is no g)
        self.hue = [HUES] + [0] * cap  # its colour, of HUES; [0] is the colour of no grain, black: what draws a cell looks up hue[grid[cell]]
        self.next, self.count = 1, 0  # the number the next grain gets; how many there are
        self.active = set()  # the grains that may move at the next step
        self.dirty = set()  # the cells that have changed since they were last drawn
        self.k, self.fall, self.P, self.A, self.B = None, FALL, 0, 0, 0
        self.C, self.part, self.woke = 0, 0.0, 0.0  # down between two of the eight ways (turn()): the far side's offset, how far towards the second, and the way down every grain was last woken for
        self.turn(DOWN)

    def cell(self, x, y):
        return (y + 1) * self.S + x + 1

    def at(self, x, y):  # the grain at a place, 0 for none, -1 for a wall or beyond the screen
        return self.grid[self.cell(x, y)] if 0 <= x < self.W and 0 <= y < self.H else -1

    def turn(self, k, fall=FALL, part=0.0):
        """Down is now DIRS[k] (None: nowhere, the panel lies flat), or `part` of the way from it to
        DIRS[k + 1] (Kevin, 2026-12-20: the sand "just does 90 degree rotation, it should fully
        react"): each grain, each step, takes the second for straight on that often, so the sand runs
        and comes to rest across the way the panel really leans. A grain with nothing under it falls
        `fall` cells a step. A way down that is another by a sixteenth of a quarter turn wakes every
        grain; less only changes how those awake go."""
        self.fall = fall
        if k is None:
            if self.k is not None:
                self.k, self.part = None, 0.0
                self.P = self.A = self.B = self.C = 0
                self.active = set()
            return
        off = [dy * self.S + dx for dx, dy in DIRS]
        self.P, self.A, self.B, self.C = off[k], off[k - 1], off[(k + 1) % 8], off[(k + 2) % 8]
        was, self.k, self.part = self.k, k, part
        if was is None or abs((k + part - self.woke + 4) % 8 - 4) >= 0.25:
            self.woke = k + part
            self.active = {g for g in range(1, self.cap + 1) if self.pos[g]}

    def wake(self, i):  # cell i has emptied: the grains uphill of it may now move
        grid, add = self.grid, self.active.add
        for off in (self.P, self.A, self.B, self.C) if self.part else (self.P, self.A, self.B):
            n = grid[i - off]
            if n > 0 and off:
                add(n)

    def pour(self, x, y, hue):  # a new grain there -> whether there was room for it
        if not (0 <= x < self.W and 0 <= y < self.H):
            return False
        i = (y + 1) * self.S + x + 1
        if self.grid[i]:
            return False
        g = self.next
        self.next = g % self.cap + 1
        if self.pos[g]:
            self.remove(g)  # the oldest goes: there are never more than cap
        self.grid[i], self.pos[g], self.hue[g] = g, i, hue
        self.count += 1
        self.dirty.add(i)
        if self.P:
            self.active.add(g)
        return True

    def remove(self, g):
        i = self.pos[g]
        self.grid[i] = self.pos[g] = 0
        self.count -= 1
        self.active.discard(g)
        self.dirty.add(i)
        self.wake(i)

    def step(self, rnd=random.random):
        """Every grain that may move does, if it can -> how many did. Straight down first, as far as FALL
        cells; else to one side of down or the other, whichever a coin says first. One that cannot
        move sleeps: it is in `active` again when a cell it could move to empties."""
        P, A, B, C, fall, part = self.P, self.A, self.B, self.C, self.fall, self.part
        if not P:
            return 0
        grid, pos, mark = self.grid, self.pos, self.dirty.add
        still = set()
        add = still.add
        moved = 0
        for g in self.active:
            i = pos[g]
            p, a, b, other = P, A, B, C  # straight on and its two sides; `other`: the one way the second set has more (down between two ways: turn())
            coin = None
            if part:
                r = rnd()
                if r < part:  # this grain, this step: the second way is straight on
                    p, a, b, other, coin = B, P, C, A, r < part * 0.5
                else:
                    coin = r - part < (1 - part) * 0.5
            j = i + p
            if grid[j]:
                if coin is None:
                    coin = rnd() < 0.5
                if coin:
                    j = i + a
                    if grid[j]:
                        j = i + b
                else:
                    j = i + b
                    if grid[j]:
                        j = i + a
                if grid[j]:
                    if part and not grid[i + other]:
                        add(g)  # (it could go the other set's way: it stays awake for the step that takes that)
                    continue
            elif fall > 1 and not grid[j + p]:
                j += p
                if fall > 2 and not grid[j + p]:
                    j += p
            grid[i], grid[j], pos[g] = 0, g, j
            mark(i), mark(j), add(g)
            moved += 1
            n = grid[i - P]  # (wake(), written out: this is where the time goes)
            if n > 0:
                add(n)
            n = grid[i - A]
            if n > 0:
                add(n)
            n = grid[i - B]
            if n > 0:
                add(n)
            if part:
                n = grid[i - C]
                if n > 0:
                    add(n)
        self.active = still
        return moved

    def shake(self, rng=random):
        """Everything thrown into the air: each grain to an empty place up to 60 cells uphill of where it
        was and up to 20 to either side (lying flat: 25 any way). They are all awake after it."""
        W, H, S, grid, pos, mark = self.W, self.H, self.S, self.grid, self.pos, self.dirty.add
        dx, dy = DIRS[self.k] if self.k is not None else (0, 0)
        for g in range(1, self.cap + 1):
            i = pos[g]
            if not i:
                continue
            x, y = i % S - 1, i // S - 1
            for _ in range(3):  # (a place that is taken: another, and after three it stays where it is)
                if dx or dy:
                    up, side = rng.randint(8, 60), rng.randint(-20, 20)
                    nx, ny = x - dx * up - dy * side, y - dy * up + dx * side
                else:
                    nx, ny = x + rng.randint(-25, 25), y + rng.randint(-25, 25)
                j = (min(max(ny, 0), H - 1) + 1) * S + min(max(nx, 0), W - 1) + 1
                if not grid[j]:
                    grid[i], grid[j], pos[g] = 0, g, j
                    mark(i), mark(j)
                    break
        if self.P:
            self.active = {g for g in range(1, self.cap + 1) if pos[g]}

    def clear_rows(self, y0, y1):
        """The grains of rows y0 to y1 - 1 gone, with nobody woken: the clearing line takes every row in
        turn while the sand holds still, so nothing is left resting on what it takes. (Not marked
        dirty either: the line's own black is drawn over them.)"""
        grid, pos, S = self.grid, self.pos, self.S
        for at in range((y0 + 1) * S + 1, (y1 + 1) * S + 1, S):
            for i in range(at, at + self.W):
                g = grid[i]
                if g > 0:
                    grid[i] = pos[g] = 0
                    self.count -= 1
                    self.active.discard(g)


# ---- the tilt sensor ----
def tilt(path, now):
    """-> (x, y, z, shakes) of the tilt sensor's file, None with no sensor: no file, one not written
    for half a second, or one caught half written. Never waits (a pipe there would). As paint.py's."""
    try:
        if now - os.stat(path).st_mtime > 0.5:
            return None
        fd = os.open(path, os.O_RDONLY | os.O_NONBLOCK)
        try:
            v = os.read(fd, 80).split()
        finally:
            os.close(fd)
        return float(v[0]), float(v[1]), float(v[2]), int(v[3])
    except (OSError, ValueError, IndexError):
        return None


def shaken(seen, n):
    """Whether a shake is to be answered, the count now reading n. `seen` is [the count that is
    believed, one read once and waiting]: a count is believed when it has been read twice, since
    the file caught half written reads as another number. The first count, and one gone down
    (Hubba begun again), are only taken."""
    if n == seen[0]:
        seen[1] = None
        return False
    if n != seen[1]:
        seen[1] = n
        return False
    more = seen[0] is not None and n > seen[0]
    seen[0], seen[1] = n, None
    return more


def down_of(x, y, k):
    """The tilt along the screen (g to the right, g down the picture) and the down now held -> (the
    eighth of a turn down is at or past, the cells a step to fall, how far past it towards the next
    eighth: Sand.turn's three). Under FLAT g nothing falls, and flat is kept a little past where it
    would be chosen; a shallow tilt falls slowly. Within SNAP of an eighth it is that eighth: a
    panel held upright by a hand is never quite upright, and the sand would creep."""
    m = math.hypot(x, y)
    if m < (FLAT if k is None else FLAT * 0.7):
        return None, FALL, 0.0
    fall = 1 if m < 0.45 else 2 if m < 0.75 else FALL
    a = math.atan2(y, x) / (math.pi / 4) % 8  # in eighths of a turn
    if abs(a - round(a)) < SNAP:
        return round(a) % 8, fall, 0.0
    return int(a), fall, a - int(a)


# ---- the app ----
class App:
    def __init__(self, timed=False):
        self.d = d = display.Display()
        screen = d.screen()
        self.W, self.H = W, H = screen.width_in_pixels, screen.height_in_pixels
        self.sand = Sand(W, H, CAP, walls(W, H))
        S = self.sand.S
        self.xyb = [struct.pack("=hh", i % S - 1, i // S - 1) for i in range(len(self.sand.grid))]  # each cell's place as the server reads it
        # As Paint's and Testolomew's windows: no window manager's, the whole screen, raised once. deskd.py takes such a
        # window for an app that has the screen and puts its arrow in the corner. The pointer is heard only while pressed.
        self.win = win = screen.root.create_window(0, 0, W, H, 0, screen.root_depth, X.InputOutput, X.CopyFromParent, background_pixel=0, override_redirect=True,
                                                   event_mask=X.ExposureMask | X.KeyPressMask | X.ButtonPressMask | X.ButtonReleaseMask | X.Button1MotionMask | X.FocusChangeMask)
        win.set_wm_name("Sand")
        win.set_wm_class("sand", "Sand")
        win.change_property(d.intern_atom("_HUBBA_NO_DWELL"), Xatom.CARDINAL, 32, [1])  # the desktop's hold-still-to-click would pour by itself
        win.change_property(d.intern_atom("_HUBBA_NO_TURN"), Xatom.CARDINAL, 32, [1])  # ...and its Auto rotate would turn the picture as the thing is turned over to pour (Kevin, 2026-12-27: "the auto flip shouldn't happen in things like sand")
        rgb = [colorsys.hsv_to_rgb(h / HUES, 1, 1) for h in range(HUES)]
        self.gcs = [win.create_gc(foreground=int(r * 255) << 16 | int(g * 255) << 8 | int(b * 255), graphics_exposures=False) for r, g, b in rgb]
        self.gcs.append(win.create_gc(foreground=0, graphics_exposures=False))  # [HUES]: black, the colour of no grain
        self.base, self.poured = 0, 0  # the colour is `base` and a step for every STRIPE grains poured
        self.pouring, self.at, self.last = False, (W // 2, H // 2), None  # the touch is down; where the pointer is; where it was at the last step it poured
        self.demo, self.wipe, self.sensor = DEMO, None, False  # steps of pouring by itself still to come; the clearing line's next row; a tilt sensor answers
        self.seen, self.tilt_due, self.due = [None, None], 0.0, 0.0  # shaken()'s; when the tilt file is next looked at; when the next step is
        self.viewable, self.focused, self.asked = False, False, 0.0  # the window has shown; the keys are ours; when they were last asked for
        self.timed, self.clock = timed, [0.0, 0, 0.0, 0.0, 0, 0.0]  # --time: since when; steps; seconds stepping; seconds drawing; the most grains moving; the longest step and its drawing
        self.alive = True
        self.keys = {XK.XK_Escape: "leave", XK.XK_q: "leave", XK.XK_Return: "clear", XK.XK_F1: "clear", XK.XK_F2: "shake", XK.XK_F3: "hue",
                     XK.XK_space: "pour", XK.XK_Right: 0, XK.XK_Down: 2, XK.XK_Left: 4, XK.XK_Up: 6}
        win.map()
        win.configure(stack_mode=X.Above)  # (once: deskd.py's arrow raises itself over whatever covers it, and two that do would never rest)

    def hue(self):
        return (self.base + self.poured // STRIPE) % HUES

    # -- drawing --
    def draw(self):
        """The cells that changed, as they now are: a PolyPoint for each colour among them, black one of
        them. What a cell holds at the end is what is drawn, however often it changed."""
        sand = self.sand
        if not sand.dirty:
            return
        grid, hue, xyb = sand.grid, sand.hue, self.xyb
        lots = [[] for _ in range(HUES + 1)]
        for i in sand.dirty:
            lots[hue[grid[i]]].append(xyb[i])
        sand.dirty = set()
        for c, lot in enumerate(lots):
            if lot:
                Points(display=self.d.display, mode=X.CoordModeOrigin, drawable=self.win.id, gc=self.gcs[c].id, points=b"".join(lot))

    def swatch(self):  # the colour that pours next
        self.win.fill_rectangle(self.gcs[self.hue()], self.W - SWATCH - 1, 1, SWATCH, SWATCH)

    def repaint(self):  # all of the window
        self.win.clear_area()
        self.sand.dirty = {i for i in self.sand.pos if i}
        self.draw()
        self.swatch()

    # -- what is done --
    def pour_at(self, x, y, hue, n=POUR):
        """n grains about a place, or along the way from where the last ones went if that is near."""
        was = self.last if self.last and math.hypot(x - self.last[0], y - self.last[1]) <= JUMP else (x, y)
        before = self.hue()
        for _ in range(n):
            t = random.random()
            if self.sand.pour(round(was[0] + (x - was[0]) * t) + random.randint(-REACH, REACH), round(was[1] + (y - was[1]) * t) + random.randint(-REACH, REACH), hue):
                self.poured += 1
        self.last = (x, y)
        if self.hue() != before:
            self.swatch()

    def step_hue(self, by):  # by hand: an eighth of the rainbow on, or back
        self.base = (self.base + by * HUES // 8) % HUES
        self.swatch()

    def wipe_step(self):
        """The clearing line WIPE rows further down: what it has passed is gone and black."""
        W, H, y0 = self.W, self.H, self.wipe
        y1 = min(y0 + WIPE, H)
        self.sand.clear_rows(y0, y1)
        self.win.fill_rectangle(self.gcs[HUES], 0, y0, W, y1 - y0)  # (and the line as it was drawn at y0)
        self.swatch()
        if y1 == H:
            self.wipe = None
            return
        for n in range(8):  # the line: the rainbow across
            self.win.fill_rectangle(self.gcs[n * HUES // 8], n * W // 8, y1, W // 8 + 1, 1)
        self.wipe = y1

    def look_at_tilt(self, now):
        """Down from the tilt sensor, and its shakes: a stat and 80 bytes, ten times a second (twice, with no sensor)."""
        t = tilt(TILT, time.time())
        self.tilt_due = now + (0.1 if t else 0.5)
        if t is None:
            if self.sensor:  # it has stopped answering: down is down the picture again
                self.sand.turn(DOWN)
            self.sensor, self.seen = False, [None, None]
            return
        self.sensor = True
        self.sand.turn(*down_of(t[0], t[1], self.sand.k))
        if shaken(self.seen, t[3]):
            self.sand.shake()

    def keys_to_us(self, now):
        """The keys, asked for: when the window first shows, and when they have gone elsewhere (paint.py says
        why). Twice a second at the most, so that two programs that both want them do not chase each other."""
        if self.viewable and not self.focused and now - self.asked > 0.5:
            self.asked = now
            self.win.set_input_focus(X.RevertToPointerRoot, X.CurrentTime)

    def event(self, e):
        if e.type == X.MotionNotify:
            self.at = (e.event_x, e.event_y)
        elif e.type == X.ButtonPress:
            if e.detail == 1:
                self.pouring, self.at, self.last, self.demo = True, (e.event_x, e.event_y), None, 0
            elif e.detail in (4, 5):
                self.step_hue(1 if e.detail == 5 else -1)
        elif e.type == X.ButtonRelease:
            if e.detail == 1:
                self.pouring = False
        elif e.type == X.KeyPress:
            does = self.keys.get(self.d.keycode_to_keysym(e.detail, 0))
            if does == "leave":
                self.alive = False
            elif does == "clear":
                self.wipe, self.demo = 0, 0
            elif does == "shake":
                self.sand.shake()
            elif does == "hue":
                self.step_hue(1)
            elif does == "pour":
                self.last = None
                self.pour_at(e.event_x, e.event_y, self.hue(), 3 * POUR)
            elif does is not None and not self.sensor:  # an arrow: down by hand
                self.sand.turn(does)
        elif e.type == X.Expose:
            if e.count == 0:
                self.viewable = True
                self.repaint()
        elif e.type in (X.FocusIn, X.FocusOut) and e.detail not in (X.NotifyPointer, X.NotifyPointerRoot, X.NotifyDetailNone):
            self.focused = e.type == X.FocusIn  # (not the ones that only say the pointer is over us while the keys are nobody's)

    def frame(self):  # one step of everything, and what it changed drawn
        sand, t0 = self.sand, time.monotonic()
        if self.demo:  # by itself at the start: once across the top, once through the rainbow
            share = 1 - self.demo / DEMO
            self.pour_at(15 + share * (self.W - 30), 18, int(share * HUES) % HUES, 3 * POUR)
            self.demo -= 1
        if self.pouring:
            self.pour_at(*self.at, self.hue())
        moving = len(sand.active)
        if self.wipe is None:
            sand.step()
        else:  # (the sand holds still while the line passes: with down turned to a side, grains slid up behind the line and were left)
            self.wipe_step()
        t1 = time.monotonic()
        self.draw()
        if self.timed:
            c, t2 = self.clock, time.monotonic()
            if c[1] == 0:
                c[0] = t0  # (the second counts from the first step after a line: not the time it lay still)
            c[1:] = c[1] + 1, c[2] + t1 - t0, c[3] + t2 - t1, max(c[4], moving), max(c[5], t2 - t0)
            if t2 - c[0] >= 1.0:
                print(f"{c[1] / (t2 - c[0]):5.1f} steps/s  step {1e3 * c[2] / c[1]:5.1f} ms  draw {1e3 * c[3] / c[1]:5.1f} ms  the longest {1e3 * c[5]:5.1f} ms  moving {c[4]:4d} at the most  grains {sand.count}", file=sys.stderr, flush=True)
                self.clock = [t2, 0, 0.0, 0.0, 0, 0.0]

    def run(self):
        d = self.d
        while self.alive:
            while d.pending_events():
                self.event(d.next_event())
            now = time.monotonic()
            if now >= self.tilt_due:
                self.look_at_tilt(now)
            self.keys_to_us(now)
            busy = self.viewable and (self.pouring or self.demo or self.sand.active or self.wipe is not None)
            if busy and now >= self.due:
                self.due = max(self.due + 1 / STEPS, now)  # (a step that took too long is not made up for)
                self.frame()
            self.draw()  # (what an event changed with no step: a shake, a pour by the space bar)
            d.flush()
            if self.alive and not d.pending_events():  # asleep until X says something, or the clock has something to do
                select.select([d], [], [], max(0.0, min(self.due if busy else self.tilt_due, self.tilt_due) - time.monotonic()))


def main():
    global X, XK, Xatom, display, Points
    from Xlib import X, XK, Xatom, display
    from Xlib.error import ConnectionClosedError
    from Xlib.protocol import rq

    class Points(rq.Request):
        """PolyPoint with its points already the server's bytes, four a point. python-xlib's own
        poly_point packs each point by itself: 27 ms a thousand on the board, against 2 here."""
        _request = rq.Struct(rq.Opcode(64), rq.Card8("mode"), rq.RequestLength(), rq.Drawable("drawable"), rq.GC("gc"), rq.Binary("points"))

    try:
        App("--time" in sys.argv).run()
    except ConnectionClosedError:
        pass  # cut off: how deskd.py's arrow closes an app, and the X server stopping


# ---- the check ----
def check():
    rng = random.Random(1)  # (the coin that says which side a grain slides to: the same every time here)

    def settle(s, most=2000):  # stepped until nothing moves -> how many steps
        for n in range(most):
            if not s.step(rng.random) and not s.active:
                return n
        raise AssertionError("it never came to rest")

    def grains(s):  # {(x, y)} of every grain, from the grid
        return {(i % s.S - 1, i // s.S - 1) for i, g in enumerate(s.grid) if g > 0}

    # a grain falls: FALL cells a step, to the floor, and then sleeps
    s = Sand(9, 9, 50)
    assert s.pour(4, 0, 3) and s.at(4, 0) == 1 and s.active == {1} and s.count == 1
    assert s.step() == 1 and s.at(4, 0) == 0 and s.at(4, FALL) == 1
    settle(s)
    assert grains(s) == {(4, 8)} and not s.active and s.step() == 0
    assert s.dirty >= {s.cell(4, 0), s.cell(4, 8)}  # (where it was and where it is are both to be drawn)
    # it slides off a peak: the next one down the same column comes to rest beside the first, not on it
    s.pour(4, 0, 3)
    settle(s)
    assert grains(s) in ({(4, 8), (3, 8)}, {(4, 8), (5, 8)}), grains(s)
    # it piles: with both sides taken one stays on top
    for _ in range(2):
        s.pour(4, 0, 3)
        settle(s)
    assert grains(s) == {(3, 8), (4, 8), (5, 8), (4, 7)}, grains(s)
    assert not s.pour(4, 7, 0) and not s.pour(-1, 3, 0) and not s.pour(4, 9, 0) and s.count == 4  # (no room where one is, nor off the screen)
    # asleep costs nothing, and a cell emptied wakes what rests on it
    before = list(s.grid)
    assert s.step() == 0 and s.grid == before
    s.remove(s.at(4, 8))
    assert s.active and s.count == 3
    settle(s)
    assert grains(s) == {(3, 8), (4, 8), (5, 8)}
    # down turned: to the right they run to the right-hand wall; flat, nothing moves; down again, to the floor
    s.turn(0)
    assert len(s.active) == 3
    settle(s)
    assert grains(s) == {(8, 8), (8, 7), (7, 8)} or grains(s) == {(8, 8), (8, 7), (8, 6)}, grains(s)
    s.turn(None)
    s.pour(2, 2, 1)
    assert s.step() == 0 and not s.active and s.at(2, 2) > 0
    s.turn(1)  # down and to the right: into that corner
    settle(s)
    assert (8, 8) in grains(s) and all(x + y >= 13 for x, y in grains(s)), grains(s)
    s.turn(6)  # up
    settle(s)
    assert all(y == 0 for _, y in grains(s)) or grains(s) <= {(x, y) for x in range(9) for y in (0, 1)}, grains(s)
    # a wall is not gone into, and the sand lies against it
    s = Sand(9, 9, 50, [(0, 6, 9, 3)])
    assert not s.pour(4, 7, 0) and s.pour(4, 0, 0)
    settle(s)
    assert grains(s) == {(4, 5)}
    # the cap holds: never more than cap, whatever is poured, and the oldest are the ones that went
    s = Sand(20, 20, 50)
    for n in range(600):
        s.pour(rng.randrange(20), rng.randrange(6), n % HUES)
        s.step(rng.random)
        assert s.count <= 50 and s.count == len(grains(s)) == sum(1 for p in s.pos if p)
    assert s.count == 50
    settle(s)
    assert all(s.grid[s.pos[g]] == g for g in range(1, 51))  # (every grain is where the list says)
    # a shake: nothing is lost, most of it has moved up, all of it is awake, and it comes to rest again
    low = sum(y for _, y in grains(s))
    s.shake(rng)
    assert s.count == len(grains(s)) == 50 and len(s.active) == 50 and sum(y for _, y in grains(s)) < low - 100
    settle(s)
    assert s.count == 50
    # clearing: rows at a time, then all of it
    s.clear_rows(0, 19)
    assert all(y == 19 for _, y in grains(s)) and s.count == len(grains(s))
    s.clear_rows(19, 20)
    assert s.count == 0 and not grains(s) and not any(s.pos) and not s.active
    # the whole screen: the sand keeps out of the corners that are not its own, and what is lit is bounded
    W, H = 135, 160
    s = Sand(W, H, CAP, walls(W, H))
    assert not s.pour(5, 5, 0) and not s.pour(W - 2, 2, 0) and s.pour(20, 5, 0) and s.pour(W - 3, H - 3, 0)
    for n in range(2 * CAP + 500):
        s.pour(rng.randrange(W), rng.randrange(H), n % HUES)
    assert s.count == len(grains(s)) == CAP
    assert LIT_MOST == CAP + 25 + W and LIT_MOST / (W * H) < 0.15 and LIT_MOST < W * H / 3  # the light rule (the docstring)
    began = time.perf_counter()
    steps = 0
    while s.active and steps < 400:
        moved = s.step(rng.random)
        steps += 1
        if steps == 1:
            first, took = moved, time.perf_counter() - began
    assert not s.active and s.count == CAP, "the full screen never came to rest"
    assert all(s.at(x, y) <= 0 for x in range(14) for y in range(14))  # (nothing under the arrow)
    s.turn(4)
    s.turn(None)
    s.shake(rng)
    assert s.count == CAP and not s.active
    # down from the tilt: the eighths, flat, and what is held is kept a little longer
    assert down_of(0, 1, None) == (2, FALL, 0.0) and down_of(1, 0, None)[0] == 0 and down_of(-1, 0, 2)[0] == 4 and down_of(0, -1, 2)[0] == 6
    assert down_of(0.7, 0.7, None)[::2] == (1, 0.0) and down_of(-0.7, -0.7, None)[0] == 5
    assert down_of(0, 0, 2)[0] is None and down_of(0.02, 0.1, 2)[0] is None and down_of(0.1, 0.2, None)[0] is None  # flat
    assert down_of(0, 0.2, 2)[0] == 2 and down_of(0, 0.2, None)[0] is None  # (0.2 g: held if it was held, not begun)
    assert down_of(0, 0.3, None)[:2] == (2, 1) and down_of(0, 0.6, None)[:2] == (2, 2)  # a shallow tilt falls slowly
    lean = (math.cos(math.radians(62)), math.sin(math.radians(62)))  # 28 degrees from straight down, towards the right: between two of the eight ways
    k, _, part = down_of(*lean, 2)
    assert k == 1 and abs(part - 62 / 45 + 1) < 1e-9 and down_of(*lean, None) == down_of(*lean, 2)
    assert down_of(math.sin(math.radians(3)), math.cos(math.radians(3)), None)[::2] == (2, 0.0) and down_of(-math.sin(math.radians(3)), math.cos(math.radians(3)), None)[::2] == (2, 0.0)  # 3 degrees off upright: upright
    assert down_of(math.cos(math.radians(-10)), math.sin(math.radians(-10)), None)[0] == 7  # (just short of "to the right": the eighth before it, most of the way)
    # down between two ways: the heap comes to rest leaning as the panel does. Poured in the middle of a floor, with
    # down straight down the heap is as far left of the middle as right; a third of the way to down-and-left, left.
    def heap(part):
        rng2 = random.Random(5)
        h = Sand(61, 40, 400)
        h.turn(2, FALL, part)
        for n in range(400):
            h.pour(30, 0, 1)
            for _ in range(6):
                h.step(rng2.random)
        for _ in range(3000):
            if not h.step(rng2.random):
                break
        xs = [h.pos[g] % h.S - 1 for g in range(1, 401) if h.pos[g]]
        return sum(xs) / len(xs)
    upright, leaning = heap(0.0), heap(0.33)
    assert abs(upright - 30) < 1.5 and leaning < upright - 4, (upright, leaning)
    # the tilt sensor's file, and the shakes
    import tempfile
    with tempfile.TemporaryDirectory() as t:
        path, now = t + "/tilt", time.time()
        assert tilt(path, now) is None
        open(path, "w").write("0.02 0.98 -0.11 7\n")
        assert tilt(path, time.time()) == (0.02, 0.98, -0.11, 7) and tilt(path, time.time() + 0.6) is None  # (not written for 0.6 s: no sensor)
        for text in ("", "0.1 0.2\n", "a b c d\n"):
            open(path, "w").write(text)
            assert tilt(path, time.time()) is None, text
        os.mkfifo(t + "/pipe")
        began = time.time()
        assert tilt(t + "/pipe", time.time()) is None and time.time() - began < 0.5  # (a pipe with no writer: it does not wait)
    seen = [None, None]
    assert [shaken(seen, n) for n in (3, 3, 3, 4, 4, 4, 9, 4, 5, 5, 1, 1, 2, 2)] == [False] * 4 + [True] + [False] * 4 + [True] + [False] * 3 + [True]
    print(f"sand.py: all of it passed ({first} grains moving: {1e3 * took:.1f} ms a step here)")


if __name__ == "__main__":
    check() if "--check" in sys.argv else main()
