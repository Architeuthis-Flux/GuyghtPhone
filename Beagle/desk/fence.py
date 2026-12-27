#!/usr/bin/env python3
"""Fence: balls loose in a field, to be fenced in. It takes the whole 135 x 160 screen (README.md: the apps).

Balls bounce about an open field (and fly through one another). A touch starts a fence at the mark: it grows
from there both ways at once, across or up and down, until each end comes to the field's edge or to another
fence. A ball that touches a half while it grows breaks that half and costs a life; the other half goes on.
A finished fence stays, the balls bounce off it, and ground left with no ball in it is fenced in for good.
With three quarters of the field taken (TARGET) the level is done: the next has one more ball (six at the most)
and gives a life (five at the most). Three lives to begin with, one fence at a time; the top row has the rest.

    the pointer     (the wand hovering, the trackball) a small mark follows it, lying the way the next fence
                    will go. It follows through SLACK pixels of play, as bricks.py's paddle does: a wand
                    that trembles moves nothing, and the fence starts where the mark is seen
    a touch, the trackball's press, Return (OK, the A button, the drum's push)
                    a fence from the mark; before a game and after the last life: play
    the wheel (the drum), F3 (Next), space
                    turn the mark: across, up and down
    Escape (Back, the B button), q
                    leave (and deskd.py's arrow in the top left corner cuts the app off)
The buttons are as README.md "## The controls" has them since 2026-12-19 (A a tap of Return, B a tap of
Escape), not as bricks.py's older table (F1 and F2): so B leaves, and cannot turn the fence.

The clicker (../click.h) is felt: a tap when a ball bounces off a fence (never off the field's edge: that would
be a buzz), a double click when a half is finished, a heavy one when a half is broken, three for a level done
(CLICKS). Hubba plays one click at a time, a new one cuts off the one being played, and it takes no tap until
120 ms after a click: so no click goes before the last is through, and a bounce's tap only QUIET after that,
six a second at the most; one that comes sooner is not felt. The game decides, the app only writes the lines.

The screen is LEDs and the panel's supply cannot take a mostly lit one: everything is small and on black. A
fence while it grows is a line a pixel wide; finished, it is its posts, a pixel in each cell of nine; ground
fenced in is black with a dim dot in every fourth cell. So no cell that is taken lights more than one pixel of
its nine, and were every cell a post, with the balls, the top row and the words that would be LIT_MOST pixels,
under 15 % of the screen. check() adds up the frames it plays and the worst it can build.

Only what changed is drawn: a ball where it was and where it is, the cells that are no longer what they were,
the cells the mark has left. NOT TIMED ON THE BOARD YET (written on a Mac with no X, 2026-12-26): --time times it.

    python3 fence.py            the game
    python3 fence.py --time     the same, and a line a second to stderr: frames, ms a frame, the game
    python3 fence.py --check    the pure parts, without an X server
FENCE_BALLS=2 puts so many balls on every level; 0 none, so the first fence takes the field: for trying
how a level ends. HUBBA_RUN is the folder Hubba's `say` file is in (/run/hubba).
"""
import math, os, random, select, sys, time

W, H = 135, 160
CELL, R = 3, 1.5  # a cell of the field, in pixels, and half a ball: a ball is a cell's size, 3 x 3, so the grid the flood goes by and the grid the balls are stopped by are one
COLS, ROWS, N = W // CELL, 48, W // CELL * 48  # the field in cells, and how many they are
TOP = H - ROWS * CELL  # (16) the field's top. Above it: deskd.py's arrow in the corner, the level, the share taken, the lives left
SPEED = 42.0  # pixels a second, every ball on every level: a level is harder by its one more ball
GROW = 16.0  # cells a second each half of a fence grows: from the middle to the field's side in a second and a half
TARGET = 0.75  # the share of the field to take
LIVES, LIVES_MOST, BALLS_MOST = 3, 5, 6
SLACK = 3.0  # pixels the pointer may move before the mark does: the probe's place trembles by 1 to 4 (bricks.py)
WAIT, CLEAR_SHOW = 0.8, 2.0  # seconds after the last life before a touch is a new game (the touch that was playing is not it); seconds a finished level is shown
FRAME = 1 / 50
OPEN, WALL, TAKEN, GROWING, EDGE = 0, 1, 2, 3, 9  # what a cell is: open ground; a finished fence; fenced in; a growing half (3 the first half, 4 the second). EDGE: what blocked() says of the field's edge
BALL, POST, GRASS, HOT, MARK, RED, WHITE = 0xFFFFFF, 0x30E040, 0x207030, 0xFF9010, 0x20D0FF, 0xFF2020, 0xFFFFFF  # (GRASS is the dim dot: raise it if the panel does not show it)
WORDS_Y = (84, 98)  # the rows the words stand on
QUIET = 0.14  # seconds after a click is through before a bounce's tap may go: Hubba takes no tap for 120 ms after a click (click.h: its field is at the sensors) and looks at the file every 20 ms (../desk.h)
CLICKS = {"bounce": ("tap", 0.02), "wall": ("14 30 14", 0.06), "broken": ("45 25 45", 0.12), "level": ("20 40 20 40 40", 0.16)}  # what follows "click" in the `say` file (ms in, out, in), and how long it lasts, in seconds. Guesses, to be tuned by hand
SAY = os.path.join(os.environ.get("HUBBA_RUN", "/run/hubba"), "say")
LIT_MOST = N + BALLS_MOST * 9 + (3 + 4) * 35 + LIVES_MOST * 9 + (9 + 11) * 35  # a pixel a cell, the balls, "L99" and "100%", the lives, the words (a letter is 5 x 7; in play no words stand, and a growing fence and the mark light fewer than they)
READY, PLAY, CLEARED, OVER = "ready", "play", "cleared", "over"  # before the first touch; the balls fly; the level is done; no life is left


def under(x, y):  # the cells a ball with its middle there lies over (one, two or four) -> their places in the grid
    c0, c1 = int((x - R) // CELL), int((x + R - 1e-9) // CELL)
    r0, r1 = int((y - TOP - R) // CELL), int((y - TOP + R - 1e-9) // CELL)
    return [r * COLS + c for r in range(r0, r1 + 1) for c in range(c0, c1 + 1)]


def cells_in(x, y, w, h):  # the cells a box of the window's pixels lies over
    return [r * COLS + c for r in range(max((y - TOP) // CELL, 0), min((y + h - 1 - TOP) // CELL, ROWS - 1) + 1)
            for c in range(max(x // CELL, 0), min((x + w - 1) // CELL, COLS - 1) + 1)]


def look(kind, c, r, across=True):
    """What a cell shows -> (colour, x, y, w, h), or None for black. The one place that says it: the app draws these boxes and lit() counts them."""
    x, y = c * CELL, TOP + r * CELL
    if kind == WALL or kind == TAKEN and c % 2 == 0 and r % 2 == 0:  # a post; a dot, in every other cell of every other row
        return (POST if kind == WALL else GRASS), x + 1, y + 1, 1, 1
    if kind >= GROWING:
        return (HOT, x, y + 1, CELL, 1) if across else (HOT, x + 1, y, 1, CELL)
    return None


def mark_box(g):  # the mark: 7 pixels through the middle of its cell, lying the way the next fence will go, kept inside the field; None when no fence can be asked for
    x, y = g.at[0] * CELL + 1, TOP + g.at[1] * CELL + 1
    box = (max(x - 3, 0), y, min(x + 4, W) - max(x - 3, 0), 1) if g.across else (x, max(y - 3, TOP), 1, min(y + 4, H) - max(y - 3, TOP))
    return box if g.state == PLAY else None


def top_row(g):  # the level and the share taken, as they are written
    return f"L{min(g.level, 99)}", f"{100 * g.taken // N}%"


def words(g):  # the lines across the middle -> [(colour, text)]
    return {READY: [(POST, "FENCE"), (WHITE, "TAP TO PLAY")], CLEARED: [(POST, "FENCED IN")],
            OVER: [(RED, "GAME OVER")] + [(WHITE, "TAP TO PLAY")] * (g.since >= WAIT)}.get(g.state, [])


def lit(g):
    """The pixels a frame of the game lights, at the most: every cell's own, the balls, the mark, the lives and
    the letters, a letter counted as all of its 5 x 7 as bricks.py counts it."""
    boxes = [look(k, i % COLS, i // COLS) for i, k in enumerate(g.grid) if k]
    return (sum(b[3] * b[4] for b in boxes if b) + 9 * len(g.balls) + 9 * g.lives + (7 if g.state == PLAY else 0)
            + 35 * sum(len(t) for t in top_row(g)) + 35 * sum(len(t) for _, t in words(g)))


def click(pattern, say=SAY):
    """The clicker, as deskd.py's click(): a line added to Hubba's `say` file, never written over it (a click
    must not cost a line that is waiting there). No file, no folder (the Mac): no click, and no error."""
    try:
        with open(say, "a") as f:
            f.write("click " + pattern + "\n")
    except OSError:
        pass


class Game:
    """The game, with no X in it: step(dt) moves it on. The grid (a byte a cell, row by row), the balls ([x, y, vx, vy]: the middle,
    in the window's pixels), the mark's cell and way, the level, the lives and the state are there to be drawn. `changed` is the
    cells that are no longer what they were and `events` the clicks to play now: whoever draws and plays them empties them."""

    def __init__(self, rng=random, balls=None):
        self.rng, self.fixed = rng, balls  # (balls: so many on every level, for trying; None: one more each level)
        self.px, self.py, self.at, self.across = W / 2, TOP + ROWS * CELL / 2, (COLS // 2, ROWS // 2), True  # where the mark is going (pixels); its cell; the way it lies
        self.events, self.waiting, self.busy = [], [], 0.0  # clicks to play now; clicks waiting their turn; seconds until the last click is through (under 0: how long it has been)
        self.new_game()

    def new_game(self):
        self.lives, self.level = LIVES, 0
        self.next_level()
        self.state = READY

    def next_level(self):  # an empty field, one more ball, a life more
        self.lives = min(self.lives + (self.level > 0), LIVES_MOST)
        self.level += 1
        self.grid, self.changed, self.taken = bytearray(N), set(), 0  # (taken: the cells that are fence or fenced in)
        self.halves, self.along = {}, True  # the growing halves: 0 or 1 -> its cells, its way, its next cell, how much of a cell it is owed; the way the fence lies
        ways = [self.rng.randrange(4) * math.pi / 2 + self.rng.uniform(0.45, 1.12) for _ in range(min(self.level, BALLS_MOST) if self.fixed is None else self.fixed)]  # 26 to 64 degrees off level, any of the four ways: never nearly flat or straight up
        self.balls = [[self.rng.uniform(10, W - 10), self.rng.uniform(TOP + 10, H - 10), SPEED * math.cos(a), SPEED * math.sin(a)] for a in ways]
        self.state, self.since = PLAY, 0.0  # (since: seconds in this state)

    def point(self, x, y):
        """The pointer is there. The mark follows it as if on a short string, both ways: it goes only when the
        pointer is more than SLACK from where it is, so a pointer that trembles moves nothing."""
        self.px, self.py = min(max(self.px, x - SLACK), x + SLACK), min(max(self.py, y - SLACK), y + SLACK)
        self.at = (min(max(int(self.px) // CELL, 0), COLS - 1), min(max(int(self.py - TOP) // CELL, 0), ROWS - 1))

    def turn(self):  # the wheel: the next fence across, or up and down
        self.across = not self.across

    def press(self):
        """A touch, OK. In play: a fence from the mark's cell, if that is open ground with no ball over it (it would only cost
        a life) and no fence is growing. The first half takes that cell and goes left or up, the second starts beside it."""
        if self.state == READY:
            self.state, self.since = PLAY, 0.0
        elif self.state == OVER and self.since >= WAIT:
            self.new_game()
            self.state = PLAY
        elif self.state == PLAY and not self.halves:
            (c, r), (dc, dr) = self.at, (1, 0) if self.across else (0, 1)
            if self.grid[r * COLS + c] == OPEN and not any(r * COLS + c in under(b[0], b[1]) for b in self.balls):
                self.along = self.across
                self.halves = {0: {"cells": [], "way": (-dc, -dr), "next": (c, r), "owed": 1.0},
                               1: {"cells": [], "way": (dc, dr), "next": (c + dc, r + dr), "owed": 0.0}}

    def feel(self, kind):
        """Something happened that wants a click. A bounce is felt only if the last click was through QUIET ago and
        nothing waits; the others wait only until the last is through, each kind once."""
        if kind not in self.waiting and (kind != "bounce" or (self.busy <= -QUIET and not self.waiting)):
            self.waiting.append(kind)

    def step(self, dt):
        self.since, self.busy = self.since + dt, self.busy - dt
        if self.state == PLAY:
            n = int(SPEED * dt) + 1  # in moves of a pixel at the most: a cell is 3, and a ball is not to step over a fence
            for _ in range(n):
                for b in self.balls:
                    self.move(b, dt / n)
            if self.halves:
                self.grow(dt)
        elif self.state == CLEARED and self.since >= CLEAR_SHOW:
            self.next_level()
        if self.waiting and self.busy <= 0:  # one click a step at the most, and none before the last is through
            self.events.append(self.waiting.pop(0))
            self.busy = CLICKS[self.events[-1]][1]

    def blocked(self, x, y):  # what stops a ball with its middle there -> 0 nothing (a growing half does not), EDGE, or WALL: a fence
        if not (R <= x <= W - R and TOP + R <= y <= H - R):
            return EDGE
        return WALL if any(0 < self.grid[i] < GROWING for i in under(x, y)) else 0

    def move(self, b, dt):
        """A ball dt further: across first and then down, each on its own (as bricks.py's), so what it meets says
        which way it turns. It is put back where it was and turned, so it is never in a fence or past the edge."""
        x, y = b[0] + b[2] * dt, b[1]
        met = self.blocked(x, y)
        if met:
            x, b[2] = b[0], -b[2]
        y += b[3] * dt
        met2 = self.blocked(x, y)
        if met2:
            y, b[3] = b[1], -b[3]
        b[0], b[1] = x, y
        if WALL in (met, met2):
            # ponytail: a ball shut in a pen a cell or two wide ticks six times a second for as long as it is there; if that is a buzz, a tick only after a cell or more of flight
            self.feel("bounce")

    def grow(self, dt):
        """The growing halves a step further. Each takes its next cell when it is owed one. Then a ball over any growing cell
        breaks that cell's half: one test, here, after the balls have moved and the fence has grown, which finds the ball that
        flew into the fence and the fence that grew into the ball alike. Only after it is a half finished whose next cell
        was the edge or not open ground: so no ball is ever shut in a fence."""
        done = []
        for k, h in self.halves.items():
            h["owed"] += GROW * dt
            while h["owed"] >= 1 and k not in done:
                h["owed"] -= 1
                c, r = h["next"]
                if 0 <= c < COLS and 0 <= r < ROWS and self.grid[r * COLS + c] == OPEN:
                    self.grid[r * COLS + c] = GROWING + k
                    h["cells"].append(r * COLS + c)
                    self.changed.add(r * COLS + c)
                    h["next"] = (c + h["way"][0], r + h["way"][1])
                else:
                    done.append(k)
        for b in self.balls:
            for i in under(b[0], b[1]):
                if self.grid[i] >= GROWING:
                    self.snap(self.grid[i] - GROWING)
        for k in done:
            if k in self.halves:
                self.finish(k)

    def give(self, k, kind):  # a half's cells become fence, or open ground again -> how many
        cells = self.halves.pop(k)["cells"]
        for i in cells:
            self.grid[i] = kind
        self.changed.update(cells)
        return len(cells)

    def snap(self, k):  # a ball broke a half: its cells are open ground again, a life is gone
        self.give(k, OPEN)
        self.lives -= 1
        self.feel("broken")
        if self.lives <= 0:
            self.end(OVER, "broken")

    def finish(self, k):  # a half came to the edge or a fence: it stays, and may have shut ground in
        n = self.give(k, WALL)
        if n:
            self.taken += n
            self.feel("wall")
            self.enclose()
            if self.taken >= TARGET * N:
                self.end(CLEARED, "level")

    def end(self, state, kind):  # the level done or the last life gone: what still grew is gone, and the one click felt is this one
        for k in list(self.halves):
            self.give(k, OPEN)
        self.state, self.since, self.waiting = state, 0.0, [kind]

    def enclose(self):
        """Ground with no ball in it is fenced in. A flood from under every ball at once, over open ground and
        through a half that still grows (it is not a fence yet), up, down, left and right: what it does not reach has no
        ball. Cells that touch only at a corner are not joined, as no ball passes there.
        ponytail: the whole field is gone over at every finished half; 2160 cells is nothing, a field in single pixels would
        want the flood kept to the two sides of the new fence."""
        grid, seen = self.grid, bytearray(N)
        todo = [i for b in self.balls for i in under(b[0], b[1])]
        while todo:
            i = todo.pop()
            if not 0 <= i < N or seen[i] or 0 < grid[i] < GROWING:
                continue
            seen[i] = 1
            todo += (i - COLS, i + COLS, i - (i % COLS > 0), i + (i % COLS < COLS - 1))  # (at the field's side the cell itself, which is seen)
        got = [i for i in range(N) if grid[i] == OPEN and not seen[i]]
        for i in got:
            grid[i] = TAKEN
        self.changed.update(got)
        self.taken += len(got)


# ---- the app ----
class App:
    def __init__(self, timed=False):
        self.d = d = display.Display()
        screen = d.screen()
        # As bricks.py's window, which says why: no window manager's, the whole screen, raised once; the pointer is heard wherever it is.
        self.win = win = screen.root.create_window(0, 0, W, H, 0, screen.root_depth, X.InputOutput, X.CopyFromParent, background_pixel=0, override_redirect=True,
                                                   event_mask=X.ExposureMask | X.KeyPressMask | X.ButtonPressMask | X.PointerMotionMask | X.FocusChangeMask)
        win.set_wm_name("Fence")
        win.set_wm_class("fence", "Fence")
        win.change_property(d.intern_atom("_HUBBA_NO_DWELL"), Xatom.CARDINAL, 32, [1])  # the wand held still over the field is not a touch: it would start a fence nobody asked for
        self.font, self.gcs = d.open_font("5x7"), {}  # (a gc for each colour, made when it is first drawn with, as bricks.py)
        balls = os.environ.get("FENCE_BALLS", "")
        self.game = Game(balls=min(int(balls), BALLS_MOST) if balls.isdigit() else None)
        self.shown, self.state = None, None  # what the window shows of the game (repaint() makes it): draw() draws what differs; the game's state as it was last drawn
        self.viewable, self.focused, self.asked = False, False, 0.0  # the window has shown; the keys are ours; when they were last asked for
        self.timed, self.clock, self.clicked, self.alive = timed, [0.0, 0, 0.0, 0.0], 0, True  # --time: since when; frames; seconds in them; the longest. The clicks sent
        self.keys = {XK.XK_Escape: "leave", XK.XK_q: "leave", XK.XK_Return: "press", XK.XK_KP_Enter: "press", XK.XK_F3: "turn", XK.XK_space: "turn"}
        win.map()
        win.configure(stack_mode=X.Above)  # (once: deskd.py's arrow raises itself over whatever covers it, and two that do would never rest)

    # -- drawing --
    def gc(self, colour):
        if colour not in self.gcs:
            self.gcs[colour] = self.win.create_gc(foreground=colour, background=0, font=self.font, graphics_exposures=False)
        return self.gcs[colour]

    def rects(self, colour, boxes):  # boxes of one colour: one request
        if boxes:
            self.win.poly_fill_rectangle(self.gc(colour), boxes)

    def cells(self, which, blank=True):
        """Cells drawn again from the grid: made black, then what each shows, a request a colour.
        ponytail: ground just fenced in is made black though it was black; once a fence, and one request."""
        g, by = self.game, {0: [(i % COLS * CELL, TOP + i // COLS * CELL, CELL, CELL) for i in which] if blank else []}
        for i in which:
            box = look(g.grid[i], i % COLS, i // COLS, g.along)
            if box:
                by.setdefault(box[0], []).append(box[1:])
        for colour, boxes in by.items():  # (black first: it was put in first)
            self.rects(colour, boxes)

    def draw(self):
        """What differs between the game and what the window shows of it. A ball lies over open ground only (a post and a dot
        are in cells no ball is over), so where it was is made black; the cells that changed, and those the mark has left, are
        drawn again from the grid; then the mark and all the balls (seven small boxes, two requests): what was bitten is whole."""
        g, s = self.game, self.shown
        if g.state != self.state:
            self.state = g.state
            if g.state in (READY, PLAY):  # a new game, a new level, or only the words to go: from a black screen (the field is empty, or the game has not begun)
                return self.repaint()
        dirty, g.changed = g.changed, set()
        balls, mark = [(round(b[0] - R), round(b[1] - R), 3, 3) for b in g.balls], mark_box(g)
        gone = [was for was, now in zip(s["balls"], balls) if was != now]
        if s["mark"] and mark != s["mark"]:
            dirty.update(cells_in(*s["mark"]))
        self.rects(0, gone)
        if dirty:
            self.cells(dirty)
        if gone or dirty or balls != s["balls"] or mark != s["mark"]:
            self.rects(MARK, [mark] if mark else [])
            self.rects(BALL, balls)
            s["balls"], s["mark"] = balls, mark
        top = top_row(g)
        if top != s["top"]:  # (within a level neither gets shorter, so the new text covers the old)
            s["top"] = top
            self.win.image_text(self.gc(WHITE), 17, 10, top[0])
            self.win.image_text(self.gc(WHITE), 62, 10, top[1])
        if g.lives != s["lives"]:  # the lives left, as dots in the top right corner
            s["lives"] = g.lives
            self.rects(0, [(W - 5 * LIVES_MOST - 1, 4, 5 * LIVES_MOST + 1, 5)])
            self.rects(POST, [(W - 5 * (i + 1), 5, 3, 3) for i in range(g.lives)])
        lines = words(g)
        if lines != s["words"]:  # (the balls are still while words stand, so nothing takes a bite of them)
            s["words"] = lines
            for (colour, text), y in zip(lines, WORDS_Y):
                self.win.image_text(self.gc(colour), (W - 5 * len(text)) // 2, y, text)

    def repaint(self):  # all of the window
        g = self.game
        self.win.clear_area()
        self.shown, self.state, g.changed = {"balls": [], "mark": None, "top": None, "lives": None, "words": []}, g.state, set()
        self.cells([i for i in range(N) if g.grid[i]], blank=False)
        self.draw()

    # -- what is done --
    def keys_to_us(self, now):
        """The keys, asked for: when the window first shows, and when they have gone elsewhere (paint.py says
        why). Twice a second at the most, so that two programs that both want them do not chase each other."""
        if self.viewable and not self.focused and now - self.asked > 0.5:
            self.asked = now
            self.win.set_input_focus(X.RevertToPointerRoot, X.CurrentTime)

    def event(self, e):
        g = self.game
        if e.type == X.MotionNotify:
            g.point(e.event_x, e.event_y)
        elif e.type == X.ButtonPress and e.detail == 1:
            g.point(e.event_x, e.event_y)
            g.press()
        elif e.type == X.ButtonPress and e.detail in (4, 5):
            g.turn()
        elif e.type == X.KeyPress:
            does = self.keys.get(self.d.keycode_to_keysym(e.detail, 0))
            if does == "leave":
                self.alive = False
            elif does:
                getattr(g, does)()
        elif e.type == X.Expose and e.count == 0:
            self.viewable = True
            self.repaint()
        elif e.type in (X.FocusIn, X.FocusOut) and e.detail not in (X.NotifyPointer, X.NotifyPointerRoot, X.NotifyDetailNone):
            self.focused = e.type == X.FocusIn  # (not the ones that only say the pointer is over us while the keys are nobody's)

    def run(self):
        d, g = self.d, self.game
        last = due = time.monotonic()
        while self.alive:
            while d.pending_events():
                self.event(d.next_event())
            now = time.monotonic()
            self.keys_to_us(now)
            if self.viewable and now >= due:
                dt, last, due = min(now - last, 0.05), now, max(due + FRAME, now)  # (a frame that came late is not made up for: the balls do not leap)
                g.step(dt)
                while g.events:
                    click(CLICKS[g.events.pop(0)][0])
                    self.clicked += 1
                self.draw()
                if self.timed:
                    c, t = self.clock, time.monotonic()
                    if c[1] == 0:
                        c[0] = now
                    c[1:] = c[1] + 1, c[2] + t - now, max(c[3], t - now)
                    if t - c[0] >= 1.0:
                        print(f"{c[1] / (t - c[0]):5.1f} frames/s  {1e3 * c[2] / c[1]:5.2f} ms a frame  the longest {1e3 * c[3]:5.2f} ms  {g.state}  level {g.level}  balls {len(g.balls)}  taken {top_row(g)[1]}  lives {g.lives}  growing {len(g.halves)}  clicks {self.clicked}",
                              file=sys.stderr, flush=True)
                        self.clock = [0.0, 0, 0.0, 0.0]
            d.flush()
            if self.alive and not d.pending_events():  # asleep until X says something or the next frame is due; a second at a time while nothing moves by itself
                resting = g.state in (READY, OVER) and g.since > WAIT + 1
                select.select([d], [], [], 1.0 if resting else max(0.0, due - time.monotonic()))


def main():
    global X, XK, Xatom, display
    from Xlib import X, XK, Xatom, display
    from Xlib.error import ConnectionClosedError
    try:
        App("--time" in sys.argv).run()
    except ConnectionClosedError:
        pass  # cut off: how deskd.py's arrow closes an app, and the X server stopping


# ---- the check ----
def check():
    rng, S, worst = random.Random(5), SPEED, [0]

    def game(*balls, each=0):  # a game begun by a touch, with these balls ([x, y, vx, vy]) or with a level's own; its clock and the clicks it asked for (which, when) are kept on it
        g = Game(rng, balls=each)
        assert (g.state, g.lives, g.level, g.taken, g.at) == (READY, 3, 1, 0, (22, 24)) and mark_box(g) is None and words(g)[0][1] == "FENCE"  # it waits, under its name
        g.press()
        g.balls, g.t, g.felt, g.when = [list(b) for b in balls] or g.balls, 0.0, [], []
        assert g.state == PLAY and not g.halves and not words(g) and mark_box(g) == (64, TOP + 73, 7, 1)
        return g

    def aim(g, c, r, across=True):  # the mark brought to a cell (from before it, then from after it: the slack is taken up), lying that way
        x, y = c * CELL + 1.5, TOP + r * CELL + 1.5
        g.point(x - SLACK, y - SLACK), g.point(x + SLACK, y + SLACK)
        g.across = across
        assert g.at == (c, r), (g.at, c, r)

    def run(g, seconds, until=lambda g: False, dt=FRAME):  # stepped that long, or until something is so -> whether it came to be
        for _ in range(int(seconds / dt)):
            g.step(dt)
            g.t += dt
            for b in g.balls:  # a ball never leaves the field, never lies in a fence, and nothing changes its speed
                assert R <= b[0] <= W - R and TOP + R <= b[1] <= H - R and abs(math.hypot(b[2], b[3]) - S) < 1e-9, b
                assert not any(0 < g.grid[i] < GROWING for i in under(b[0], b[1])), b
            assert g.taken == g.grid.count(WALL) + g.grid.count(TAKEN) and (g.state == PLAY or not g.halves)
            for kind in g.events:  # no click before the last is through, and no bounce's tap before QUIET after that
                assert not g.felt or g.t - g.when[-1] >= CLICKS[g.felt[-1]][1] + QUIET * (kind == "bounce") - 1e-9, (g.felt[-1], g.when[-1], g.t, kind)
                g.felt.append(kind), g.when.append(g.t)
            del g.events[:]
            if g.changed:  # (a frame that differs: what it lights)
                g.changed.clear()
                worst[0] = max(worst[0], lit(g))
            if until(g):
                return True
        return False

    def row(g, r, c0=0, c1=COLS):  # a row's cells, or part of it
        return list(g.grid[r * COLS + c0:r * COLS + c1])

    # the field fits the screen under the top row; the ceiling is under 15 %; the patterns are ones the clicker takes, each with its length; no folder is no error
    assert COLS * CELL == W and TOP == 16 and N == 2160 and 2 * R == CELL and LIT_MOST == 2160 + 54 + 245 + 45 + 700 and LIT_MOST / (W * H) < 0.15
    for text, lasts in CLICKS.values():
        ms = [12] if text == "tap" else [int(n) for n in text.split()]  # (the tap is Hubba's own: 12 ms as it starts)
        assert len(ms) <= 6 and all(0 < n <= 60 for n in ms) and lasts >= sum(ms) / 1000 and QUIET >= 0.12 + FRAME
    assert click("tap", os.path.join(os.sep, "no", "such", "folder", "say")) is None

    # the edge: left, right, top and bottom turn a ball back, each its own way, and none of it is felt
    for x, y, vx, vy, turned in ((10, 100, -0.8, -0.6, (True, False)), (W - 10, 100, 0.8, 0.6, (True, False)), (60, TOP + 8, 0.6, -0.8, (False, True)), (60, H - 8, 0.6, 0.8, (False, True))):
        g = game((x, y, vx * S, vy * S))
        run(g, 0.5)
        assert (g.balls[0][2] * vx < 0, g.balls[0][3] * vy < 0) == turned and run(g, 20) is False and g.felt == [] and g.taken == 0

    # a fence: from the mark both ways at once, a cell every sixteenth of a second, to the field's two sides (a touch meanwhile is nothing); then it stays
    g = game((60, 30, 0.8 * S, -0.6 * S))  # (a ball that keeps to the top of the field meanwhile)
    aim(g, 22, 24), g.press(), run(g, 0.5), g.press()
    assert row(g, 24) == [OPEN] * 14 + [GROWING] * 9 + [GROWING + 1] * 8 + [OPEN] * 14 and g.taken == 0 and len(g.halves) == 2
    assert run(g, 2, until=lambda g: not g.halves) and 1.4 < g.t < 1.6 and row(g, 24) == [WALL] * COLS
    # ... and the ground below it, with no ball in it, is fenced in and counted; the ground above, with the ball, is not
    assert all(row(g, r) == [TAKEN] * COLS for r in range(25, ROWS)) and all(row(g, r) == [OPEN] * COLS for r in range(24))
    assert g.taken == 24 * COLS and top_row(g) == ("L1", "50%") and g.state == PLAY and g.felt == ["wall"]
    # a ball bounces off the finished fence, and that is felt
    g.balls[0][:] = 60, TOP + 60, 0.6 * S, 0.8 * S
    assert run(g, 1, until=lambda g: g.balls[0][3] < 0) and TOP + 69 < g.balls[0][1] <= TOP + 72 - R and g.felt == ["wall", "bounce"]
    # a touch on a fence, on ground fenced in, or under a ball is nothing
    for c, r in ((10, 24), (10, 30), (int(g.balls[0][0]) // CELL, int(g.balls[0][1] - TOP) // CELL)):
        aim(g, c, r), g.press()
        assert not g.halves
    # a second fence, up and down, stops at the first; the side of it with no ball is fenced in, 67 % in all, and the level goes on
    g.balls[0][:] = 20, TOP + 30, -0.8 * S, -0.6 * S
    aim(g, 29, 10), g.turn(), g.press()
    assert run(g, 2, until=lambda g: not g.halves) and [g.grid[r * COLS + 29] for r in range(26)] == [WALL] * 25 + [TAKEN]
    assert all(row(g, r) == [OPEN] * 29 + [WALL] + [TAKEN] * 15 for r in range(24)) and g.taken == 24 * COLS + 24 * 16 and top_row(g)[1] == "67%" and g.state == PLAY

    # a ball that touches a growing half breaks that half only and costs a life; it flies on; the other half is finished and stays
    g = game((85.5, TOP + 44, 0, S))  # (straight down onto the row the fence is in, 6 cells right of its start)
    aim(g, 22, 24), g.press()
    assert run(g, 1, until=lambda g: g.lives < 3) and g.lives == 2 and list(g.halves) == [0] and row(g, 24, 23) == [OPEN] * 22 and g.balls[0][3] == S
    assert run(g, 2, until=lambda g: not g.halves) and row(g, 24) == [WALL] * 23 + [OPEN] * 22 and g.taken == 23 and g.state == PLAY
    assert g.felt == ["broken", "wall"] and TAKEN not in g.grid  # (half a fence shuts nothing in)
    # ... three times, and the game is over: what still grew is gone; a touch too soon is nothing; then a touch is a new game, in play at once
    for lives, r in ((1, 30), (0, 36)):
        g.balls[0][:] = 85.5, TOP + r * CELL - 28, 0, S
        aim(g, 22, r), g.press()
        assert run(g, 1, until=lambda g: g.lives == lives) and run(g, 2, until=lambda g: not g.halves)
    assert (g.state, g.lives, g.taken, max(g.grid)) == (OVER, 0, 23 + 23, WALL) and words(g) == [(RED, "GAME OVER")]
    g.press(), run(g, WAIT + 0.1)
    assert g.state == OVER and len(words(g)) == 2 and g.felt[-1] == "broken"
    g.press()
    assert (g.state, g.lives, g.level, g.taken, max(g.grid)) == (PLAY, 3, 1, 0, OPEN)

    # the level ends at the target share: a ball kept in a strip at the left, a fence beside it. One half done: the fence's own cells; both: 82 %
    g = game((5, TOP + 20, 0, S), each=None)
    aim(g, 8, 20, across=False), g.press()
    assert not run(g, 1.5, until=lambda g: g.state != PLAY) and g.taken == 21
    assert run(g, 2, until=lambda g: g.state == CLEARED) and g.taken == 37 * ROWS > TARGET * N and g.felt == ["wall", "level"] and words(g) == [(POST, "FENCED IN")]
    g.press()
    assert g.state == CLEARED and run(g, CLEAR_SHOW + 0.1, until=lambda g: g.state == PLAY)  # (a touch meanwhile is nothing)
    assert (g.level, len(g.balls), g.lives, g.taken, max(g.grid)) == (2, 2, 4, 0, OPEN)  # the next: an empty field, one more ball, a life more
    g.level, g.lives = 40, LIVES_MOST
    g.next_level()
    assert len(g.balls) == BALLS_MOST and g.lives == LIVES_MOST  # (and never more of either)
    g = game()  # with no ball at all (FENCE_BALLS=0) the first fence takes the field
    g.press()
    assert run(g, 3, until=lambda g: g.state == CLEARED) and g.taken == N - 22  # (all but the half that still grew, which is gone)

    # the mark and a pointer that trembles: nothing moves; a pointer that moves: followed, SLACK behind; neither is ever off the field
    g = game()
    g.point(60, 80)
    assert (g.px, g.py, g.at) == (63.0, 83.0, (21, 22))
    for n in range(200):
        g.point(60 + rng.randint(-2, 2), 80 + rng.randint(-2, 2))
        rest = g.at if n <= 99 else rest
        assert g.at == rest
    for far, at, across, box in ((-500, (0, 0), True, (0, TOP + 1, 5, 1)), (-500, (0, 0), False, (1, TOP, 1, 5)), (500, (COLS - 1, ROWS - 1), True, (W - 5, H - 2, 5, 1)), (500, (COLS - 1, ROWS - 1), False, (W - 2, H - 5, 1, 5))):
        g.point(far, far)
        g.across = across
        assert g.at == at and mark_box(g) == box and set(cells_in(*box)) <= set(range(N))

    # the clicks' rate: a ball shut in a pen a cell wide meets a fence at every step, and is felt 6 times a second, never sooner than 160 ms apart
    g = game((40.5, TOP + 34.5, 0.8 * S, 0.6 * S))
    g.grid[10 * COLS:11 * COLS] = g.grid[12 * COLS:13 * COLS] = bytes([WALL]) * COLS
    g.taken = 2 * COLS
    run(g, 4)
    assert set(g.felt) == {"bounce"} and 22 <= len(g.felt) <= 26 and min(b - a for a, b in zip(g.when, g.when[1:])) >= 0.16 - 1e-9, len(g.felt)
    # ... what matters more is felt at once (the tap is through), each kind once and one after the other, and no bounce goes before them; a level's end is felt alone
    n, t = len(g.felt), g.t
    g.feel("wall"), g.feel("broken"), g.feel("wall"), g.feel("bounce")
    assert g.waiting == ["wall", "broken"]
    run(g, 1)
    assert g.felt[n:n + 3] == ["wall", "broken", "bounce"] and g.when[n] - t <= 2 * FRAME and 0.06 - 1e-9 <= g.when[n + 1] - g.when[n] <= 0.08 + 1e-9 and g.when[n + 2] - g.when[n + 1] >= 0.26 - 1e-9
    g.feel("wall"), g.end(CLEARED, "level")
    assert g.waiting == ["level"]

    # ten minutes of play by touches at random: every rule holds at every step (run() asserts them), levels are finished, lives lost, every click felt
    g, most, worst[0] = game(each=None), [1], 0
    def touches(g):
        most[0] = max(most[0], g.level)
        if rng.random() < 0.06:
            g.across = rng.random() < 0.5
            g.point(rng.uniform(0, W), rng.uniform(TOP, H)), g.press()
    run(g, 600, until=touches)
    assert most[0] >= 2 and set(g.felt) == set(CLICKS) and all(b - a >= 1 for a, b in zip(g.when, g.when[8:])) and 0 < worst[0] / (W * H) < 0.15, (most, set(g.felt), worst)  # (and never nine clicks in a second)

    # the light: the worst frames that can be built. A level one cell short of its end, every taken cell a post, six balls, a fence growing
    # right across, five lives, "L99"; then the same with the last life gone and the words up; and a field all fenced in: a dot in every fourth cell
    g = game(*[(4.5 + 6 * n, H - 4.5, 0.6 * S, -0.8 * S) for n in range(BALLS_MOST)])
    g.taken, g.level, g.lives = int(TARGET * N) - 1, 99, LIVES_MOST
    g.grid[:g.taken], g.grid[40 * COLS:41 * COLS] = bytes([WALL]) * g.taken, bytes([GROWING]) * COLS
    in_play = lit(g)
    g.state, g.since = OVER, WAIT
    built = lit(g)
    assert in_play == 1619 + 135 + 54 + 45 + 7 + 6 * 35 and built == in_play - 7 + 20 * 35 and built <= LIT_MOST and built / (W * H) < 0.15
    g.grid[:] = bytes([TAKEN]) * N
    assert lit(g) == built - 1619 - 135 + 23 * 24
    print(f"fence.py: all of it passed (lit at the most: {100 * worst[0] / (W * H):.1f} % of the screen in ten minutes of play, {100 * built / (W * H):.1f} % in the worst frame built, {100 * LIT_MOST / (W * H):.1f} % the ceiling)")


if __name__ == "__main__":
    check() if "--check" in sys.argv else main()
