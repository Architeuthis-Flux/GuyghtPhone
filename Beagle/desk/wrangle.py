#!/usr/bin/env python3
"""Wrangle: 3 Body (dream.py) made a game. The bodies fall round one another under their own gravity on the
whole 135 x 160 screen, and they begin too fast to stay together: left alone, one of them flies away. The
probe is a mass that pulls them and is not pulled, and it is all the player has to keep them in.

    KEEP THEM IN    every body is to stay on the screen. One that goes more than MARGIN pixels past an edge
                    has got away, and the game is over. (Past the edge and not yet that far, a small block on
                    the edge in its colour says where it is: it can still be called back.)
    a level         is LEVEL_S seconds with none lost: the line along the bottom is what is left of it. Then
                    a new system, faster every level, a body more every second level (three, up to six). It
                    stands still for READY_S first, each tail pointing back from the way its body will go.
    the score       the level and the time kept, in the top row; BEST is the longest time of this run.
    two that touch  bounce, and the clicker ticks. (They do not merge: a merged pair is one body fewer to
                    lose, so every meeting would make the level easier, and a level could end as one lump
                    that cannot be lost at all. A bounce keeps what the level asks to be kept, and it keeps
                    the energy and the momentum, which check() can then hold the steps to.)

    the probe       pulls every body toward where it points, harder the nearer the glass it is (dream.py's
                    probe_mass: PULL times its PROBE_MASS on the glass, nothing from its PROBE_FAR mm up),
                    and far harder on a body close to it than on one across the screen. Lifted away, it lets
                    go. Four white dots mark it, wider apart the harder it pulls. A pull slows a body that is
                    leaving and speeds one that is coming back: the skill is where to hold it and when to let go.
    a pointer with no height (a mouse, the trackball, a pretend one), until a probe is seen:
                    the same, with the fixed mass PULL_POINTER, from the moment it first moves
    a touch, Return, space
                    after the game is over: a new game. During play nothing: a wand held on the glass to
                    pull its hardest touches all the time
    Escape, q       leave (and deskd.py's arrow in the top left corner cuts the app off). Nothing is kept.

Where the probe is comes from Hubba's `magnet` file, as in 3 Body (lightsdk's light.probe(): the pixel it
points to and its height in mm; nothing when the file is 0.3 s old, which is how Hubba says no probe is near).
3 Body has no other way: with no probe nothing pulls there. The pointer's part is this game's own.

The motion is dream.py's, imported and not copied: its step() (velocity Verlet, the probe as its `fourth`
body, its G and both its SOFTs in it), its fresh() for a system at rest about the middle of the screen, its
energy(), probe_mass(), spots(), colour() and the 4 x 6 letters. Only the bounce and the rules are here.

THE LIGHT. The screen is LEDs on a weak supply: everything small and on black. Six discs of 21 pixels with
tails of TAIL places, the probe's four dots, a line a pixel high and a few words: under 3 % of the screen in
the worst frame there can be (check() builds it and counts; 15 % is the most that may ever be lit). The desktop's
own light for the probe is asked off (_HUBBA_GLOW 0) and the pointer's arrow hidden: with deskd.py's arrow in
the corner, what is counted is all there is.

THE CLICKER (Hubba's `say` file, added to and never written over: lightsdk's light.click()): a tap when two
bodies meet, three short ones at a level's end, two long ones when a body gets away. Which and when is the
Game's to say (its `events`); the App only plays them. THE CLICKER'S OWN FIELD DISTURBS THE WAND'S SENSORS for
a moment at every click, so it must not click on and on while the player steers: a pair clicks only when it
has not met for AGAIN seconds (two that rattle against each other are silent after the first), no meeting
clicks within CLICK_GAP of the last click, and after a level's pattern nothing moves for READY_S. Pretend
players made it click once in two to ten seconds of play, three times in the busiest second.

Only what changed is drawn: picture() says what the whole screen is to show, changes() what differs from what
it shows, and that is a request a colour. NOT YET RUN ON THE BOARD, nor against a real X server (written
2026-12-26 on a Mac that has neither; the App has only met a pretend Xlib): the frame's time is unmeasured,
--time says it, and nobody has played it. To be tried on the device first: PULL, SPEED, FASTER, LEVEL_S, MARGIN.

    python3 wrangle.py            the game (DISPLAY; HUBBA_RUN for the probe's file and the clicker's)
    python3 wrangle.py --time     the same, and a line a second to stderr: frames, ms a frame
    python3 wrangle.py --check    the pure parts, without an X server
"""
import functools, math, os, random, select, sys, time

from dream import H, PROBE_FAR, PROBE_MASS, W, colour, energy, fresh, letters, probe_mass, spots, step, written  # (no window is made by importing it: that is all in its main())

MARGIN = 10.0  # pixels past the screen's edge a body may go and still be called back
LEVEL_S = 30.0  # seconds every body is to be kept for a level
READY_S = 2.0  # seconds a new system stands still before it goes: time to see it, and for the clicker's field to die away
WAIT = 0.8  # seconds after the game is over before a touch is a new one: the touch that was pulling is not it
BODIES, MOST = 3, 6  # bodies at level 1; never more than so many (one more every second level)
SPEED = 14.0  # pixels a second at level 1: the bodies' speeds, taken together (the root of the mean of their squares). Too fast for three to hold each other, or for a probe that only stands in the middle to hold them
FASTER = 1.05  # every level's speeds are so many times the last's
PULL = 0.5  # the probe's mass on the glass, in dream.py's PROBE_MASS: two bodies' worth. (With all four of that, pretend players did worse when this was written: it throws the bodies it catches)
PULL_POINTER = 1.5  # the mass of a pointer that has no height, the bodies' being about 1: a probe's a little way up
DT = 0.01  # seconds: the longest step of the bodies (dream.py's own: none moves a pixel in one)
TOUCH = 5.0  # pixels between two bodies' middles at which they bounce: their discs are five across
TAIL = 8  # places a body's tail keeps. Short: every place is a pixel drawn and a pixel put out for each pixel a body moves
AGAIN = 2.0  # seconds a pair must not have met for its meeting to click: the clicker's field disturbs the wand's sensors, and two that rattle must not click on and on under the hand that steers
CLICK_GAP = 0.15  # seconds between two clicks at the least (Hubba takes no tap within 0.13 s of the last click anyway: ../click.h)
CLICKS = {"meet": "tap", "level": "15 40 15 40 15", "lost": "60 60 60"}  # what the clicker plays: `tap`, or milliseconds in, out, in (six numbers at the most, 60 the most: ../click.h)
FRAME = 1 / 50
SPOT = spots(2)  # a body: a disc five across, 21 pixels
TEXT, MARK = 0xA0A0A0, 0xFFFFFF  # the words and the line (dream.py: a grey under this the LEDs lose: dim is few pixels, not faint ones); the probe's dots
WORDS_Y = 124  # the top of the two lines of words: under where a system begins
LIT_MOST = MOST * (len(SPOT) + TAIL) + 4 + W + 24 * (9 + 10 + 12 + 11)  # the most that can be lit: bodies and tails, the probe's dots, the line, and every dot of the letters (4 x 6) of "L99 59:59", "BEST 59:59" and the longest two lines of words
READY, PLAY, OVER = "ready", "play", "over"  # a new system stands still; it moves; a body has got away
FONT = letters()  # {} if ../boot_font.h is not there: then nothing is written, and the game is the same


class Game:
    """The game, with no X in it: step(dt) moves it on. There to be drawn: the system s (dream.py's: masses,
    places from the middle of the screen, speeds, pulls), each body's tail (pixels, its own place first) and
    colours, the probe as it pulls (x, y, mass) or None, the level, the time kept, what is left of the level,
    the best time, the state. `events`: what the clicker is to play, for the App to take and empty."""

    def __init__(self, rng=random):
        self.rng, self.best, self.probe, self.events = rng, 0.0, None, []
        self.clock, self.clicked = 0.0, -CLICK_GAP  # seconds this game has run in any state; when it last clicked
        self.new_game()

    def new_game(self):
        self.level, self.time = 0, 0.0
        self.next_level()

    def next_level(self):
        """A new system for the next level: dream.py's fresh() (set round the middle, the whole at rest there,
        each body going its own way), its speeds then made SPEED, and FASTER for every level before this one.
        Each tail begins as TAIL places straight behind its body: while the system stands still they say
        which way each is about to go."""
        self.level += 1
        n = min(BODIES + (self.level - 1) // 2, MOST)
        self.s = s = fresh(self.rng, n)
        k = SPEED * FASTER ** (self.level - 1) / math.sqrt(sum(a * a + b * b for a, b in zip(s[3], s[4])) / n)
        s[3][:], s[4][:] = [k * a for a in s[3]], [k * a for a in s[4]]
        self.ink = [(colour(i / n, 0.45, 1.0), colour(i / n, 1.0, 0.45)) for i in range(n)]  # each body's colour and its tail's (dream.py's way: the body whiter, the tail the full colour and dimmer)
        back = [(a / math.hypot(a, b), b / math.hypot(a, b)) for a, b in zip(s[3], s[4])]  # one pixel against the way each goes
        self.tail = [list(dict.fromkeys((math.floor(W / 2 + s[1][i] - d * a), math.floor(H / 2 + s[2][i] - d * b)) for d in range(TAIL + 1))) for i, (a, b) in enumerate(back)]
        self.met = {}  # {(i, j): when that pair last met}
        self.left = LEVEL_S
        self.state, self.since = READY, 0.0  # (since: seconds in this state)

    def place(self, i):  # the pixel body i's middle is in
        return math.floor(W / 2 + self.s[1][i]), math.floor(H / 2 + self.s[2][i])

    def point(self, x, y, height=None):
        """The probe points at pixel x, y from `height` mm over the glass; None: a pointer that has no height."""
        self.probe = (x - W / 2, y - H / 2, PULL_POINTER if height is None else PULL * probe_mass(height))

    def lift(self):  # no probe is near: nothing pulls
        self.probe = None

    def press(self):  # a touch, OK, the space bar: a new game once this one has been over for WAIT, else nothing
        if self.state == OVER and self.since >= WAIT:
            self.new_game()

    def click(self, what):  # the clicker is to play `what`: a meeting only if CLICK_GAP has passed since the last click; a level's end and a body lost always, and in place of anything still waiting (Hubba plays one at a time)
        if what != "meet":
            self.events[:] = [what]
        elif self.clock - self.clicked >= CLICK_GAP:
            self.events.append(what)
        else:
            return
        self.clicked = self.clock

    def step(self, dt):
        self.since += dt
        self.clock += dt
        if self.state == READY and self.since >= READY_S:
            self.state, self.since = PLAY, 0.0
        elif self.state == PLAY:
            n = max(1, math.ceil(dt / DT - 1e-9))  # in steps of DT at the most
            for _ in range(n):
                self.move(dt / n)
                if self.state != PLAY:
                    break

    def move(self, h):
        """The bodies a time h on (dream.py's step, the probe its fourth body), then the bounces, the tails, and
        whether one has got away or the level's time is up."""
        m, x, y, u, v = self.s[:5]
        step(self.s, h, self.probe)
        self.time += h
        self.left -= h
        # Two whose discs touch, and are still closing, bounce as hard balls do: the speed along the line between
        # them is handed over by their masses, which keeps both the momentum and the energy. (Only while closing:
        # two that overlap and are parting already are left to part.)
        for i in range(len(m)):
            for j in range(i + 1, len(m)):
                dx, dy = x[j] - x[i], y[j] - y[i]
                d2 = dx * dx + dy * dy
                closing = (u[j] - u[i]) * dx + (v[j] - v[i]) * dy
                if 0 < d2 < TOUCH * TOUCH and closing < 0:
                    k = 2 * closing / (d2 * (m[i] + m[j]))
                    u[i], v[i], u[j], v[j] = u[i] + k * m[j] * dx, v[i] + k * m[j] * dy, u[j] - k * m[i] * dx, v[j] - k * m[i] * dy
                    if self.clock - self.met.get((i, j), -AGAIN) >= AGAIN:
                        self.click("meet")
                    self.met[i, j] = self.clock  # (every meeting counts as the last: a pair that rattles stays silent)
        for i, tail in enumerate(self.tail):
            p = self.place(i)
            if tail[0] != p:
                tail.insert(0, p)
                del tail[TAIL + 1:]
        if any(abs(x[i]) > W / 2 + MARGIN or abs(y[i]) > H / 2 + MARGIN for i in range(len(m))):
            self.state, self.since, self.best = OVER, 0.0, max(self.best, self.time)
            self.click("lost")
        elif self.left <= 1e-9:
            self.click("level")
            self.next_level()


# ---- the picture ----
def mmss(t):
    return "%d:%02d" % (t // 60, t % 60)


@functools.lru_cache(maxsize=4)  # (it changes a few times a second, and is asked for fifty times)
def still(line, top, best, lines):
    """What of the picture stands still -> {place: colour}: so many pixels of the level's line along the bottom,
    the top row's two texts (from 17: the corner is deskd.py's arrow's), the lines of words across the middle."""
    pic = {(x, H - 1): TEXT for x in range(line)}
    for text, x, y in [(top, 17, 4), (best, W - 4 * len(best), 4)] + [(text, (W - 4 * len(text)) // 2, WORDS_Y + 9 * k) for k, text in enumerate(lines)]:
        pic.update(written(text, x, y, TEXT, FONT))
    return pic


def picture(g):
    """All that the screen is to show of the game -> {place: colour}; a place not in it is dark. From the
    bottom up, so that what matters most is on top: the level's line and the words, the probe's dots, the
    tails, the bodies."""
    # ponytail: what moves is made anew at every frame, a hundred or two places. If a frame's time on the board says
    # so: only the places a body's move touches need looking at, as dream.py's Dream.come() does.
    lines ={READY: ("LEVEL %d" % g.level, "KEEP THEM IN"), OVER: ("ONE GOT AWAY", "TAP TO PLAY" if g.since >= WAIT else "")}.get(g.state, ())
    pic = dict(still(round(W * max(g.left, 0.0) / LEVEL_S), "L%d %s" % (g.level, mmss(g.time)), "BEST " + mmss(g.best) if g.best else "", lines))
    moves = {}
    if g.probe and g.state != OVER:  # four dots round where it points, wider apart the harder it pulls (not once the game is over: nothing pulls then)
        x, y, r = math.floor(W / 2 + g.probe[0]), math.floor(H / 2 + g.probe[1]), 1 + round(2 * g.probe[2])
        moves.update({(x - r, y): MARK, (x + r, y): MARK, (x, y - r): MARK, (x, y + r): MARK})
    for (_, ink), tail in zip(g.ink, g.tail):
        moves.update((p, ink) for p in tail[1:])
    for (ink, _), tail in zip(g.ink, g.tail):
        x, y = tail[0]
        if 0 <= x < W and 0 <= y < H:
            moves.update(((x + dx, y + dy), ink) for dx, dy in SPOT)
        else:  # past an edge: a block on the edge where it went out, so that it can be gone after
            x, y = min(max(x, 1), W - 2), min(max(y, 1), H - 2)
            moves.update(((x + dx, y + dy), ink) for dx in (-1, 0, 1) for dy in (-1, 0, 1))
    pic.update((p, rgb) for p, rgb in moves.items() if 0 <= p[0] < W and 0 <= p[1] < H)
    return pic


def changes(lit, want):  # -> {colour: [places]}: what is to be drawn for a screen that shows `lit` to show `want`, 0 being dark
    draw = {}
    for p in {p for p, _ in lit.items() ^ want.items()}:  # (the two are compared at C's speed: only the places that differ are looked at here)
        draw.setdefault(want.get(p, 0), []).append(p)
    return draw


# ---- the app ----
class App:
    def __init__(self, timed=False):
        from lightsdk import light  # (its probe(): Hubba's `magnet` file, read; its click(): a line added to Hubba's `say`)
        self.light = light
        self.d = d = display.Display()
        screen = d.screen()
        # As Bricks' window: no window manager's, the whole screen, raised once. deskd.py takes such a window for an app that has the screen and puts its arrow in the corner.
        self.win = win = screen.root.create_window(0, 0, W, H, 0, screen.root_depth, X.InputOutput, X.CopyFromParent, background_pixel=0, override_redirect=True,
                                                   event_mask=X.ExposureMask | X.KeyPressMask | X.ButtonPressMask | X.PointerMotionMask | X.FocusChangeMask)
        win.set_wm_name("Wrangle")
        win.set_wm_class("wrangle", "Wrangle")
        win.change_property(d.intern_atom("_HUBBA_NO_DWELL"), Xatom.CARDINAL, 32, [1])  # a probe held still to pull is not a click
        win.change_property(d.intern_atom("_HUBBA_GLOW"), Xatom.CARDINAL, 32, [0])  # the desktop's light for the probe off: the four dots are its mark here, and the light that check() counted is then all there is (Settings, LEDs, In apps can say otherwise)
        nothing = win.create_pixmap(1, 1, 1)  # ...and no pointer's arrow, as in dream.py: a cursor with nothing in it
        nothing.fill_rectangle(nothing.create_gc(foreground=0), 0, 0, 1, 1)
        win.change_attributes(cursor=nothing.create_cursor(nothing, (0, 0, 0), (0, 0, 0), 0, 0))
        self.game, self.lit, self.gcs = Game(), {}, {}  # the screen as it was last drawn {place: colour}; a gc for each colour, made when it is first drawn with
        self.pointer, self.wand = None, False  # where the pointer last moved to; a probe has been seen in this run
        self.viewable, self.focused, self.asked = False, False, 0.0  # the window has shown; the keys are ours; when they were last asked for
        self.timed, self.count, self.alive = timed, [0.0, 0, 0.0, 0.0], True  # --time: since when; frames; seconds in them; the longest
        self.keys = {XK.XK_Escape: "leave", XK.XK_q: "leave", XK.XK_Return: "press", XK.XK_KP_Enter: "press", XK.XK_space: "press"}
        win.map()
        win.configure(stack_mode=X.Above)  # (once: deskd.py's arrow raises itself over whatever covers it, and two that do would never rest)

    def draw(self):  # what differs between the game's picture and what the window shows: a request a colour
        want = picture(self.game)
        for rgb, places in changes(self.lit, want).items():
            if rgb not in self.gcs:
                self.gcs[rgb] = self.win.create_gc(foreground=rgb, graphics_exposures=False)
            self.win.poly_point(self.gcs[rgb], X.CoordModeOrigin, places)
        self.lit = want

    def pull(self):
        """Where the pull is, said to the game. The probe, when Hubba has one: its place and its height. Else the
        pointer, once it has moved (one left where the app's name was touched pulls nothing), with no height."""
        # ponytail: once a probe has been seen the pointer never pulls again in this run, so that a wand lifted away
        # lets go though the pointer stays where it was; the trackball then pulls nothing either. If that is
        # missed: let the pointer pull again when it moves while the `magnet` file is old.
        g, at = self.game, self.light.probe()
        if at:
            self.wand = True
            g.point(at["x"], at["y"], at["height"])
        elif self.wand or self.pointer is None:
            g.lift()
        else:
            g.point(*self.pointer)

    def keys_to_us(self, now):  # the keys, asked for when the window first shows and when they have gone elsewhere, twice a second at the most (bricks.py)
        if self.viewable and not self.focused and now - self.asked > 0.5:
            self.asked = now
            self.win.set_input_focus(X.RevertToPointerRoot, X.CurrentTime)

    def event(self, e):
        if e.type == X.MotionNotify:
            self.pointer = (e.event_x, e.event_y)
        elif e.type == X.ButtonPress and e.detail == 1:
            self.game.press()
        elif e.type == X.KeyPress:
            does = self.keys.get(self.d.keycode_to_keysym(e.detail, 0))
            if does == "leave":
                self.alive = False
            elif does == "press":
                self.game.press()
        elif e.type == X.Expose and e.count == 0:  # (it has just shown, or something covered it and went: all of it again)
            self.viewable = True
            self.win.clear_area()
            self.lit = {}
            self.draw()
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
                dt, last, due = min(now - last, 0.05), now, max(due + FRAME, now)  # (a frame that came late is not made up for: the bodies do not leap)
                self.pull()
                g.step(dt)
                for what in g.events:  # (one at the most: Game.click)
                    self.light.click(CLICKS[what])
                g.events.clear()
                self.draw()
                if self.timed:
                    c, t = self.count, time.monotonic()
                    if c[1] == 0:
                        c[0] = now
                    c[1:] = c[1] + 1, c[2] + t - now, max(c[3], t - now)
                    if t - c[0] >= 1.0:
                        print(f"{c[1] / (t - c[0]):5.1f} frames/s  {1e3 * c[2] / c[1]:5.2f} ms a frame  the longest {1e3 * c[3]:5.2f} ms  {g.state}  level {g.level}  bodies {len(g.tail)}  lit {len(self.lit)}  time {g.time:.1f}  probe {g.probe}",
                              file=sys.stderr, flush=True)
                        self.count = [0.0, 0, 0.0, 0.0]
            d.flush()
            if self.alive and not d.pending_events():  # asleep until X says something or the next frame is due; with the game over and its words up, half a second at a time
                resting = g.state == OVER and g.since > WAIT + 1
                select.select([d], [], [], 0.5 if resting else max(0.0, due - time.monotonic()))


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
    import lightsdk, tempfile
    rng = random.Random(4)
    over = lambda g: g.state == OVER

    def put(g, xs, ys, us=None, vs=None, m=None):
        """Bodies put at those places (from the middle of the screen) with those speeds, playing; so light,
        unless m says, that they pull nothing: what they then do is the probe's and the rules' alone."""
        n = len(xs)
        g.s = [list(m or [1e-9] * n), list(xs), list(ys), list(us or [0.0] * n), list(vs or [0.0] * n), [0.0] * n, [0.0] * n]
        g.tail, g.ink, g.met, g.state, g.left = [[g.place(i)] for i in range(n)], [(i + 1, i + 51) for i in range(n)], {}, PLAY, LEVEL_S
        step(g.s, 0.0)  # (no time: only their pulls on each other, worked out)
        return g

    def at_level(seed, level):  # a game that begins at that level
        g = Game(random.Random(seed))
        g.level = level - 1
        g.next_level()
        return g

    def run(g, seconds, until=lambda g: False):  # stepped a frame at a time for so long, or until something is so -> whether it came to be
        for _ in range(round(seconds / FRAME)):
            g.step(FRAME)
            if until(g):
                return True
        return False

    rms = lambda g: math.sqrt(sum(a * a + b * b for a, b in zip(g.s[3], g.s[4])) / len(g.s[0]))  # the bodies' speeds, taken together

    # a new game: level 1, three bodies at SPEED with no momentum between them, each tail behind its body; it stands
    # still for READY_S, whatever the probe and a touch do, and then goes; a touch during play is nothing
    assert (W, H) == (135, 160) and len(SPOT) == 21 and len(FONT) == 95, "dream.py is not what this was written against, or ../boot_font.h is not there"
    g = Game(rng)
    m, x, y, u, v = g.s[:5]
    assert (g.state, g.level, g.time, g.left, g.best, g.events, len(m)) == (READY, 1, 0.0, LEVEL_S, 0.0, [], BODIES)
    assert abs(rms(g) - SPEED) < 1e-9 and all(abs(sum(a * b for a, b in zip(m, q))) < 1e-9 for q in (x, y, u, v))
    assert all(len(t) > TAIL / 2 and (t[-1][0] - t[0][0]) * u[i] + (t[-1][1] - t[0][1]) * v[i] < 0 for i, t in enumerate(g.tail))
    was = list(x)
    g.point(W / 2, H / 2, 0.0), g.press()
    assert not run(g, READY_S - 0.1, lambda g: g.state != READY) and x == was and g.time == 0.0
    assert run(g, 0.2, lambda g: g.state == PLAY) and run(g, 0.1, lambda g: g.time > 0) and x != was
    g.press()
    assert (g.state, g.level) == (PLAY, 1)

    # the steps, with no probe, through four seconds (400 steps) of systems of three to six bodies as the levels begin
    # them, and of three at rest that fall together and bounce on and on: no momentum comes or goes, the energy is
    # kept to a hundredth of what binds them, and no body moves a pixel in a step
    cold = put(Game(rng), [-12.0, 12.0, 0.0], [-8.0, -8.0, 12.0], m=[1.0, 1.2, 0.8])
    for g in [at_level(seed, level) for seed, level in ((1, 1), (2, 1), (3, 3), (4, 5), (5, 7), (6, 7))] + [cold]:
        m, x, y, u, v = g.s[:5]
        began, fastest = energy(g.s), 0.0
        for _ in range(400):
            g.move(DT)
            fastest = max(fastest, max(map(abs, u + v)))
        assert all(abs(sum(a * b for a, b in zip(m, q))) < 1e-9 for q in (u, v)), "the bodies' momentum has changed"
        assert abs(sum(energy(g.s)) - sum(began)) < 0.01 * -began[1], (sum(energy(g.s)), began)
        assert fastest * DT < 1, fastest
    assert len(cold.met) == 3 and cold.events and set(cold.events) == {"meet"}  # (every pair of the three has met)

    # the probe: a body at rest beside it falls toward it, the far ones too and far less; harder the nearer the glass,
    # not at all from PROBE_FAR up or with no probe; a pointer with no height has PULL_POINTER
    def pulled(height="away"):  # the speed a body at rest gets in a fifth of a second from a probe ten pixels to its right, at that height
        g = put(Game(rng), [0.0, 40.0, -40.0], [0.0, 30.0, 30.0])
        g.lift() if height == "away" else g.point(W / 2 + 10, H / 2, height)
        run(g, 0.2)
        return g
    g = pulled(0.0)
    m, x, y, u, v = g.s[:5]
    assert g.probe == (10.0, 0.0, PULL * PROBE_MASS) and x[0] > 0.1 and u[0] > 1 and abs(y[0]) < 1e-6 and g.state == PLAY
    assert x[1] < 40 and y[1] < 30 and x[2] > -40 and y[2] < 30 and u[0] > 5 * math.hypot(u[1], v[1]) > 0
    speeds = [pulled(h).s[3][0] for h in (-5.0, 0.0, PROBE_FAR / 2, PROBE_FAR - 1, PROBE_FAR, "away")]
    assert speeds[0] == speeds[1] > speeds[2] > speeds[3] > 1e-3 > abs(speeds[4]) and abs(speeds[5]) < 1e-6, speeds
    assert pulled(None).probe[2] == PULL_POINTER and pulled(None).s[3][0] > 1 and pulled().probe is None

    # a body past an edge: within the margin it is still in the game, and shows as a block on the edge where it went
    # out; MARGIN past it, at any of the four edges, the game is over: the clicker's long pattern, the best time kept,
    # nothing moves, and a touch is a new game only after WAIT
    for ex, ey in ((1, 0), (-1, 0), (0, 1), (0, -1)):
        g = put(Game(rng), [ex * (W / 2 + MARGIN - 1) or 0.5, 0.5, 20.5], [ey * (H / 2 + MARGIN - 1) or 0.5, 30.5, -30.5], us=[10.0 * ex, 0.0, 0.0], vs=[10.0 * ey, 0.0, 0.0])
        edge = (W - 2 if ex > 0 else 1 if ex else 68, H - 2 if ey > 0 else 1 if ey else 80)  # (the block's middle: a pixel in from the edge, at the row or column the body left by)
        assert not run(g, 0.06, over) and g.events == [] and sorted(p for p, rgb in picture(g).items() if rgb == 1) == [(edge[0] + i, edge[1] + j) for i in (-1, 0, 1) for j in (-1, 0, 1)]
        assert run(g, 0.1, over) and g.events == ["lost"] and 0.09 < g.time == g.best < 0.14
    kept, was = g.time, list(g.s[2])
    g.press()
    assert not run(g, WAIT - 0.1, lambda g: g.state != OVER) and (g.time, g.s[2], g.events) == (kept, was, ["lost"])
    g.press()
    tap = written("TAP TO PLAY", (W - 44) // 2, WORDS_Y + 9, TEXT, FONT).keys()
    assert g.state == OVER and not tap <= picture(g).keys() and not run(g, 0.2, lambda g: g.state != OVER) and tap <= picture(g).keys()  # (too soon; the words that say a touch will do come up when it will)
    g.press()
    assert (g.state, g.level, g.time, g.best, len(g.s[0])) == (READY, 1, 0.0, kept, BODIES)

    # a level: LEVEL_S with none lost, and the next begins, standing still: the clicker's three short ones, the time
    # going on, the line along the bottom full again; a body more every second level up to six, and FASTER each level
    g = put(Game(rng), [0.0, 40.0, -40.0], [0.0, 30.0, 30.0])
    line = lambda g: sum(1 for p in picture(g) if p[1] == H - 1)
    assert line(g) == W and not run(g, LEVEL_S - 0.1, lambda g: g.state != PLAY or g.events) and g.level == 1 and abs(g.time - LEVEL_S + 0.1) < 1e-6 and line(g) <= 1
    assert run(g, 0.2, lambda g: g.level == 2) and (g.state, g.events, g.left, len(g.s[0])) == (READY, ["level"], LEVEL_S, 3) and abs(g.time - LEVEL_S) < 1e-6
    assert abs(rms(g) - SPEED * FASTER) < 1e-9 and line(g) == W and run(g, READY_S + 0.1, lambda g: g.state == PLAY) and g.time > LEVEL_S
    assert [(len(a.s[0]), round(rms(a) / SPEED, 6)) for a in (at_level(7, n) for n in range(1, 10))] == [(min(3 + n // 2, 6), round(FASTER ** n, 6)) for n in range(9)]

    # two that touch bounce: equal ones head on change speeds, a heavier one gives as its mass says, and whatever the
    # angle the momentum and the energy of the two are as they were; they never come nearer than TOUCH less a step
    g, gaps = put(Game(rng), [-10.0, 10.0, 0.0], [0.0, 0.0, 60.0], us=[20.0, -20.0, 0.0]), []
    assert run(g, 1.0, lambda g: gaps.append(g.s[1][1] - g.s[1][0]) or g.s[3][0] < 0) and TOUCH - 0.5 < min(gaps) < TOUCH
    assert max(abs(a - b) for a, b in zip(g.s[3] + g.s[4], [-20.0, 20.0, 0.0, 0.0, 0.0, 0.0])) < 1e-6 and g.events == ["meet"]
    g = put(Game(rng), [-10.0, 10.0, 0.0], [0.0, 0.0, 60.0], us=[20.0, -20.0, 0.0], m=[1e-9, 3e-9, 1e-9])
    assert run(g, 1.0, lambda g: g.s[3][0] < 0) and abs(g.s[3][0] + 40) < 1e-6 and abs(g.s[3][1]) < 1e-6  # (the light one thrown back at twice its speed, the heavy one stopped)
    g = put(Game(rng), [-10.0, 10.0, 0.0], [0.0, 3.0, 60.0], us=[20.0, -15.0, 0.0], vs=[1.0, -2.0, 0.0], m=[2e-9, 5e-9, 1e-9])
    sums = lambda g: [1e9 * sum(m * q for m, q in zip(g.s[0], qs)) for qs in (g.s[3], g.s[4], [a * a + b * b for a, b in zip(g.s[3], g.s[4])])]
    before = sums(g)
    assert run(g, 1.0, lambda g: g.events) and g.s[4][0] != 1.0 and max(abs(a - b) for a, b in zip(sums(g), before)) < 1e-4

    # the clicker. A pair that rattles (two of mass 1 at rest eight pixels apart fall together about once a second)
    # clicks at its first meeting and not again; apart for longer than AGAIN, its next meeting clicks; two pairs
    # that meet in one moment are one click
    g = put(Game(rng), [-4.0, 4.0, 0.0], [0.0, 0.0, 70.0], m=[1.0, 1.0, 1e-9])
    run(g, 10.0)
    assert g.events == ["meet"] and g.met[0, 1] > g.clock - AGAIN / 2 and abs(g.s[1][1] - g.s[1][0]) < 9
    g.s[1][:2], g.s[3][:2] = [-30.0, 30.0], [5.0, -5.0]
    assert run(g, 8.0, lambda g: len(g.events) == 2) and g.clock - 10.0 > AGAIN
    g = put(Game(rng), [-10.0, 10.0, -10.0, 10.0], [-30.0, -30.0, 30.0, 30.0], us=[20.0, -20.0, 20.0, -20.0])
    assert run(g, 1.0, lambda g: g.s[3][0] < 0) and g.s[3][2] < 0 and g.events == ["meet"]
    # ...and through two minutes of six bodies under a probe going round on the glass, game after game: never two
    # events in a frame, no meeting within CLICK_GAP of the click before it, never eight clicks in a second, and
    # under one a second on the whole (one in three seconds, as this was written); every pattern is one Hubba plays
    g, felt = at_level(8, 7), []
    for f in range(round(120 / FRAME)):
        if g.state == OVER:
            g.level = 6
            g.next_level()
        g.point(W / 2 + 30 * math.cos(f / 40), H / 2 + 30 * math.sin(f / 40), 0.0)
        g.step(FRAME)
        assert len(g.events) <= 1
        felt += [(g.clock, what) for what in g.events]
        g.events.clear()
    times = [when for when, _ in felt]
    assert all(b[0] - a[0] >= CLICK_GAP - 1e-9 for a, b in zip(felt, felt[1:]) if b[1] == "meet") and {what for _, what in felt} == {"meet", "lost"}
    assert 20 < len(felt) < 120 and max(sum(a <= b < a + 1 for b in times) for a in times) <= 8, len(felt)
    assert set(CLICKS) == {"meet", "level", "lost"} and all(c == "tap" or (len(c.split()) <= 6 and all(1 <= int(n) <= 60 for n in c.split())) for c in CLICKS.values())
    assert 0.132 <= CLICK_GAP and READY_S >= 1  # (Hubba refuses no tap for coming too soon after the last click; a level's pattern is long over before anything moves)
    # ...and lightsdk's click() is what was asked for: added to the `say` file, a line that waits there kept; no folder, no error
    with tempfile.TemporaryDirectory() as folder:
        real, lightsdk.RUN = lightsdk.RUN, folder
        with open(folder + "/say", "w") as f:
            f.write("level 4096\n")
        lightsdk.light.click(CLICKS["meet"]), lightsdk.light.click(CLICKS["lost"])
        assert open(folder + "/say").read() == "level 4096\nclick tap\nclick 60 60 60\n"
        lightsdk.RUN = folder + "/none"
        lightsdk.light.click(CLICKS["level"])
        assert os.listdir(folder) == ["say"]
        lightsdk.RUN = real

    # THE LIGHT. The worst frame there can be, built: six bodies apart, each with a whole tail clear of its disc, the
    # longest top row, the line whole, the probe's dots, and the words of either state. Under 15 % of the screen,
    # with all the room in the world; and every dot of it is a colour the LEDs show
    g = put(Game(rng), [-50.0 + 20 * i for i in range(MOST)], [-20.0] * MOST)
    g.tail = [[t[0]] + [(t[0][0] - 4 + k, t[0][1] + 4) for k in range(TAIL)] for t in g.tail]
    g.ink = at_level(9, 7).ink
    g.level, g.time, g.best, g.since = 99, 3599.0, 3599.0, WAIT
    g.point(100, 100, 0.0)
    frames = [picture(g) for g.state in (READY, OVER)]  # (the game put into each state in turn)
    worst = max(map(len, frames))
    assert 500 < worst <= LIT_MOST and LIT_MOST <= 0.15 * W * H and all(0 <= x < W and 0 <= y < H and max(rgb >> 16, rgb >> 8 & 255, rgb & 255) >= 0x70 for f in frames for (x, y), rgb in f.items()), worst

    # only what changed is drawn: through a game played by a probe going round, what changes() says, drawn, is the
    # picture at every frame; a frame in which nothing moved is nothing drawn; and a frame of play is a few dozen places
    g, screen, drawn = Game(random.Random(12)), {}, []
    for f in range(round(20 / FRAME)):
        g.point(W / 2 + 30 * math.cos(f / 40), H / 2 + 30 * math.sin(f / 40), 20.0)
        g.step(FRAME)
        want = picture(g)
        draw = changes(screen, want)
        assert sum(map(len, draw.values())) == len({p for places in draw.values() for p in places})
        screen.update((p, rgb) for rgb, places in draw.items() for p in places)
        screen = {p: rgb for p, rgb in screen.items() if rgb}
        assert screen == want and changes(screen, want) == {} and len(want) <= worst
        drawn.append(sum(map(len, draw.values())))
    assert drawn[0] > 300 and max(drawn[1:]) < 200 and sum(drawn[1:]) / len(drawn[1:]) < 40, (drawn[0], max(drawn[1:]), sum(drawn[1:]) / len(drawn[1:]))

    # THE GAME ITSELF, by three pretend players through level 1 from sixteen beginnings (no proof that it plays well:
    # only that there is something to do, and that doing it helps). Left alone a body gets away, nearly always; a
    # probe that only stands in the middle on the glass loses most; one that goes after whichever body is leaving
    # soonest, a third of a second late and trembling, mostly wins
    def chase(g, at):
        m, x, y, u, v = g.s[:5]
        def soon(i):  # how soon body i is past the margin, going as it goes (0: it is near the middle, or coming back)
            r = math.hypot(x[i], y[i])
            out = (x[i] * u[i] + y[i] * v[i]) / (r or 1.0)
            return out / max(min(W / 2 + MARGIN - abs(x[i]), H / 2 + MARGIN - abs(y[i])), 1.0) if r > 30 and out > 0 else 0.0
        i = max(range(len(m)), key=soon)
        if not soon(i):
            return g.lift()  # none is leaving: let go
        fast = math.hypot(u[i], v[i])
        at[:] = [a + 0.07 * (goal - a) for a, goal in zip(at, (W / 2 + x[i] - 10 * u[i] / fast, H / 2 + y[i] - 10 * v[i] / fast))]  # behind it, ten pixels: the pull is against the way it goes
        g.point(at[0] + rng.uniform(-3, 3), at[1] + rng.uniform(-3, 3), 0.0)

    def won(seed, play):  # whether level 1 from that beginning is got through, played so
        g, at = Game(random.Random(seed)), [W / 2, H / 2]
        while g.level == 1 and g.state != OVER:
            play(g, at)
            g.step(FRAME)
        return g.level == 2
    alone, stood, chased = (sum(won(seed, play) for seed in range(16)) for play in (lambda g, at: g.lift(), lambda g, at: g.point(W / 2, H / 2, 0.0), chase))
    assert alone <= 2 and stood <= 8 and chased >= 10 and chased >= stood + 4, (alone, stood, chased)
    print(f"wrangle.py: all of it passed (the worst frame: {worst} pixels lit, {100 * worst / (W * H):.1f} % of the screen; at the very most {LIT_MOST}, {100 * LIT_MOST / (W * H):.1f} %. "
          f"Level 1 from 16 beginnings: left alone {alone} got through, a probe standing in the middle {stood}, one that goes after the leaver {chased})")


if __name__ == "__main__":
    check() if "--check" in sys.argv else main()
