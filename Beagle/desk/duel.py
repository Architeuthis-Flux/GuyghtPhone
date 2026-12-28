#!/usr/bin/env python3
"""Duel: two shooters, one at each end of the whole 135 x 160 screen, and cover between them
that is shot away and grows back (README.md: the apps). A game for two on one screen, the
wand against the drum, as Bricks for two arranges them (bricks.py: this file is made after it,
the game with no X in it, the app that draws only what changed, the clicker's lines).
Kevin, 2026-12-28, asked for a two-player shooting duel of the old kind; this is a game of
that genre and its own: its name, its look and its rules are not any other game's.

    player one      the bottom shooter and the wand. The shooter is under the pointer:
                    hovering is enough (it follows through SLACK pixels of play, so a pointer
                    that trembles moves nothing). A touch fires. On a keyboard: left and
                    right; Return, space or up fires (Return is also the A button)
    player two      the top shooter and the drum: DRUM pixels a click, which the shooter takes
                    DRUM_TAU seconds over two thirds of. The drum's push fires (it comes as
                    the key KP_Enter: the window asks for that, _HUBBA_DRUM_PUSH, so that the
                    push and the wand's touch are two things). On a keyboard: a and d; w fires
    Escape, q       leave (and deskd.py's arrow in the top left corner cuts the app off)

A shot flies straight up or down the field at SHOT pixels a second, and takes CARRY of the
sideways speed its shooter had as it fired (SLANT of SHOT at the most): a shooter on the move
fires at an angle. It bounces off the side walls, so there are bank shots round the cover. One
shot in flight a player, and RELOAD seconds after it has landed or left before the next.

The cover (COVER): three diamonds side by side in the middle of the field, the same turned
over and the same mirrored, so neither end is the easier. A block takes a shot and is gone.
It is thin between the diamonds and at the walls (one block), thick through their middles
(four). It grows back a block at a time, REGROW seconds apart, any missing one, so no hole
is for ever and there is always something to shoot round or through.

A hit on the other shooter is a point. Both then stand still for PAUSE seconds, the one hit
goes up in sparks, the cover is whole again and the next round begins where they stand.
First to WIN_AT wins: "WAND WINS" or "DRUM WINS", and a touch or a push is a new game. The
top row has the two scores, player one's on the left in its shooter's colour, player two's
on the right in the other's.

Two games, said with the drum where no shooter needs it, as Bricks says its own: before a
game's first shot and once the game is over, a click the way that takes a shooter right is
"CPU", the other way "2P" (MODES; the top row's middle shows which, for as long as the drum
can change it). "CPU": the top shooter plays by itself, and the drum and its push are player
one's too. It goes toward a place over player one to shoot from, CPU_SPEED pixels a second
at the most and a little off (CPU_ERR), fires when it is lined up within CPU_LINED
and has waited CPU_WAITS, and steps out of the way of a shot coming at it only once the shot
is CPU_SEES pixels off: late, so it can be hit. It never fires a game's first shot. The
words are then "YOU WIN" or "CPU WINS". DUEL_MODE=CPU starts with it.

The clicker (as Bricks': the Game says them in `events`, the app plays each as a line added
to Hubba's `say` file, never two within CLICK_GAP): a click for a shot, three thumps for a
hit, a pattern when a game is won (CLICKS). None for a block.

The screen is LEDs and the panel's supply cannot take a mostly lit one: everything is small
and on black. The whole cover, both shooters, both shots, the sparks, the scores, the three
letters of the game's name and the words together are LIT_MOST pixels, under 10 % of the
screen (check() adds it up, and counts the lit pixels of whole games drawn).

    python3 duel.py            the game
    python3 duel.py --time     the same, and a line a second to stderr: frames, ms a frame
    python3 duel.py --check    the rules, and the drawing against a window made of
                               nothing but a picture, without an X server

Written on the Mac, 2026-12-28, and tried there only: by check(). Not seen: a real window,
the panel, the wand, the drum, the drum's push arriving as KP_Enter.
ponytail: the numbers (SHOT, RELOAD, REGROW, the CPU's) are set by games played by a script
in check(), not by hands. They are the knobs if it plays too fast or too tame.
ponytail: the cover stands still. If two people find a column and never leave it, let it
drift: a sideways offset added in block_box() and block_at() is all it takes.
"""
import math, os, random, select, sys, time

W, H = 135, 160
TOP = 14  # the field's top. Above it: deskd.py's arrow in the corner, and the scores
SHIP_W, SHIP_H, GUN_W, GUN_H = 9, 3, 3, 2  # a shooter: its body, and the gun that stands on it toward the other
Y1 = 146  # player one's body's top (its gun is the two rows over it)
Y2 = TOP + H - Y1 - SHIP_H  # player two's: player one's turned over in the field (its gun is the two rows under it)
SHOT = 120.0  # pixels a second a shot goes up or down the field: a second from end to end
CARRY, SLANT = 0.5, 0.6  # the share of its shooter's sideways speed a shot takes; of SHOT at the most
VEL_TAU = 0.08  # seconds a shooter's speed is steadied over (what a shot takes of it)
RELOAD = 0.35  # seconds after a shot has landed or left before that player's next
REGROW = 2.0  # seconds from one block grown back to the next
PAUSE = 1.2  # seconds both stand still after a hit
WIN_AT = 5
WAIT = 0.8  # seconds after a game's last hit before a touch is a new game: the shot that won is not it
SLACK, TAU = 3.0, 0.03  # bricks.py's: pixels the pointer may move before the shooter does; seconds it takes over two thirds of a move
DRUM, DRUM_TAU = 8, 0.06  # bricks.py's: pixels a click of the drum; seconds over two thirds of them
KEY_STEP, KEY_SPEED = 6, 110.0  # a keyboard: pixels at once for a key; a second while it is held
FRAME = 1 / 50
SPARKS = 50  # the most sparks at once
WHITE, ONE, TWO = 0xFFFFFF, 0x20D0FF, 0xE040FF  # (the two are bricks.py's paddles' colours)
BLOCK = 0xFFE020  # the cover's colour: neither shooter's
# The cover: a place is CELL_W x CELL_H, the block in it BLOCK_W x BLOCK_H with a dark pixel beside and under it.
COLS, CELL_W, CELL_H, BLOCK_W, BLOCK_H = 15, 9, 5, 7, 4
COVER = ["..#....#....#..",
         ".###..###..###.",
         "##.####.####.##",
         ".###..###..###.",
         "..#....#....#.."]
COVER_TOP = (TOP + H - (len(COVER) * CELL_H - CELL_H + BLOCK_H)) // 2  # as far from one end of the field as from the other
WORDS = (104, 128)  # the rows the words stand in: under the cover, over player one
MODES = ("2P", "CPU")  # the games the drum steps through (Game.drum), by what the top row's middle says
# The shooter that plays by itself. Set by games against a script (played(), under the check): of 200 the script won 146, by 879 points to 580,
# a round 7 seconds on average and nine in ten under 14. (A script that steps aside from every shot at it won 83 of 100; from half of them, 50.)
CPU_SPEED = 45.0  # pixels a second it goes at the most
CPU_ERR = 5.0  # how far off player one it means to stand, another way after each of its shots
CPU_LINED = 4.0  # it fires when it is this near over player one
CPU_WAITS = (0.5, 1.1)  # seconds it lets pass between its shots, at the least and the most
CPU_SEES = 14.0  # a shot coming at it is seen this many pixels off, and no sooner: an eighth of a second, in which it gets some three pixels aside. (Sixty games against the script at each: at 14 the script won 42, at 18 32, at 22 five, at 40 none)
LIT_MOST = (sum(line.count("#") for line in COVER) * BLOCK_W * BLOCK_H + 2 * (SHIP_W * SHIP_H + GUN_W * GUN_H) + 2 * 6 + SPARKS
            + 2 * 35 + 3 * 35 + (9 + 11) * 35)  # the cover, two shooters, two shots, sparks, two digits, the game's three letters, the words (a letter is 5 x 7)
# The clicker: what follows "click" in a line of Hubba's `say` file (../click.h: milliseconds in, out, in). Guessed, not felt.
CLICKS = {"shot": "10", "hit": "40 40 40", "won": "15 30 15 30 15"}
CLICK_GAP = 1 / 8
SAY = os.environ.get("HUBBA_RUN", "/run/hubba") + "/say"
PLAY, HIT, OVER = "play", "hit", "over"  # the round is on; someone has just been hit; the game is won


def block_box(block):  # -> x, y of a block's top left
    return block[0] * CELL_W + 1, COVER_TOP + block[1] * CELL_H


def bounced(x):  # where a place past a side wall is once the walls have turned it back, any number of times
    x %= 2 * W
    return 2 * W - x if x > W else x


def click(pattern, say=SAY):  # (bricks.py's: a line added to Hubba's `say` file; no such file or folder: nothing)
    try:
        with open(say, "a") as f:
            f.write("click " + pattern + "\n")
    except OSError:
        pass


class Game:
    """The game, with no X in it: step(dt) moves it on. Everything a player has is a list of three, [nothing, player
    one's, player two's]: `at` (the shooter's middle), `goal` (where it is going), `vel` (its steadied speed), `shot`
    ([x, y, vx, vy] or None), `ready` (when it may fire again, by `clock`), `score`. `blocks` is the cover that
    stands, {(column, row)}. `events` is what the clicker is to say, for whoever steps the game to play and empty."""

    def __init__(self, rng=random, mode=1):
        self.rng = rng
        self.at, self.goal = [None, W / 2, W / 2], [None, W / 2, W / 2]
        self.want = mode  # the game the next one is to be, from 1: MODES[want - 1] is its name
        self.events, self.clock, self.felt = [], 0.0, -CLICK_GAP
        self.new_game()

    def new_game(self):
        self.mode = self.want
        self.cpu = self.mode == 2  # player two plays by itself
        self.score = [None, 0, 0]
        self.fresh = True  # no shot of this game has been fired yet
        self.aim, self.thinks = 0.0, 0.0  # the shooter that plays by itself: how far off player one it means to stand; when it may next fire
        self.round()

    def round(self):  # the cover whole, nothing in flight
        self.blocks = {(c, r) for r, line in enumerate(COVER) for c, mark in enumerate(line) if mark == "#"}
        self.shot, self.ready, self.vel = [None, None, None], [None, 0.0, 0.0], [None, 0.0, 0.0]
        self.state, self.since, self.grown, self.loser = PLAY, 0.0, self.clock, 0

    def winner(self):  # of a game that is over: 1 or 2
        return 1 if self.score[1] > self.score[2] else 2

    def feel(self, what):  # something for the clicker, unless the last was less than CLICK_GAP ago
        if self.clock - self.felt >= CLICK_GAP:
            self.events.append(what)
            self.felt = self.clock

    def point(self, x):  # the pointer is at x: player one's shooter follows as on a short string (bricks.py: point)
        self.goal[1] = min(max(self.goal[1], x - SLACK), x + SLACK)

    def nudge(self, who, dx):  # the keys: by so much, with no slack
        self.goal[who] += dx

    def drum(self, way):
        """A click of the drum: 1 (the way that takes a shooter right) or -1. Before a game's first shot, and once
        the game is over and WAIT has passed, it says which game: 1 "CPU", -1 "2P" (before the first shot the game
        is laid again at once). Otherwise it is player two's shooter, DRUM pixels; against the shooter that plays
        by itself, player one's."""
        if self.fresh or (self.state == OVER and self.since >= WAIT):
            self.want = min(max(self.want + (1 if way > 0 else -1), 1), len(MODES))
            if self.fresh and self.want != self.mode:
                self.new_game()
        else:
            self.goal[1 if self.cpu else 2] += way * DRUM

    def fire(self, who):
        """Player `who` fires: a touch or OK (1), the drum's push (push(), below). With the game over, a new game."""
        if self.state == OVER:
            if self.since >= WAIT:
                self.new_game()
            return
        if self.state != PLAY or self.shot[who] or self.clock < self.ready[who]:
            return
        self.fresh = False
        up = who == 1
        self.shot[who] = [self.at[who], Y1 - GUN_H - 2.0 if up else Y2 + SHIP_H + GUN_H + 1.0,
                          max(-SLANT * SHOT, min(SLANT * SHOT, CARRY * self.vel[who])), -SHOT if up else SHOT]
        self.feel("shot")

    def push(self):  # the drum's push: player two's shot; against the shooter that plays by itself, player one's
        self.fire(1 if self.cpu else 2)

    def block_at(self, x, y):  # the block a shot with its middle there touches, or None (a shot is 2 x 3: 1 and 1.5 either way, the same going up as coming down)
        for r in {math.floor((y - 1.5 - COVER_TOP) / CELL_H), math.floor((y + 1.5 - COVER_TOP) / CELL_H)}:
            for c in {int(x - 1) // CELL_W, int(x + 1) // CELL_W}:
                if (c, r) in self.blocks:
                    bx, by = block_box((c, r))
                    if bx - 1 <= x <= bx + BLOCK_W + 1 and by - 1.5 <= y <= by + BLOCK_H + 1.5:
                        return c, r
        return None

    def gone(self, who):  # that player's shot has landed or left
        self.shot[who], self.ready[who] = None, self.clock + RELOAD

    def move(self, who, dt):
        """Player `who`'s shot dt further: off a side wall, into a block (both gone), into the other shooter (a point),
        or out of the field's end."""
        s, other = self.shot[who], 3 - who
        s[0], s[1] = s[0] + s[2] * dt, s[1] + s[3] * dt
        if not 1 <= s[0] <= W - 1:
            s[0], s[2] = min(max(s[0], 1), W - 1), -s[2]
        block = self.block_at(s[0], s[1])
        top = Y1 - GUN_H if other == 1 else Y2  # the other shooter, gun and all, and a pixel round it
        if block:
            self.blocks.discard(block)
            self.gone(who)
        elif abs(s[0] - self.at[other]) <= SHIP_W / 2 + 1 and top - 1 <= s[1] <= top + SHIP_H + GUN_H:
            self.score[who] += 1
            self.shot, self.loser = [None, None, None], other
            self.state, self.since = (OVER if self.score[who] >= WIN_AT else HIT), 0.0
            self.events.append("won" if self.state == OVER else "hit")  # (always said: it is the point of the game)
            self.felt = self.clock
        elif not TOP + 1 <= s[1] <= H:
            self.gone(who)

    def think(self, dt):
        """The shooter that plays by itself: toward a place over player one, a little off; out of the way of a
        shot that is coming at it, once it is near enough to be seen; a shot when it is lined up and has waited."""
        me, face = self.at[2], Y2 + SHIP_H + GUN_H
        target = min(max(self.at[1] + self.aim, SHIP_W / 2), W - SHIP_W / 2)
        s = self.shot[1]
        if s and s[1] - face < CPU_SEES:
            lands = bounced(s[0] + s[2] * (s[1] - face) / SHOT)
            if abs(lands - me) < SHIP_W / 2 + 3:  # away from where it will land, and not into a wall
                away = 1 if me >= lands else -1
                target = me + away * 2 * SHIP_W if SHIP_W <= me + away * 2 * SHIP_W <= W - SHIP_W else me - away * 2 * SHIP_W
        self.goal[2] += max(-CPU_SPEED * dt, min(CPU_SPEED * dt, target - self.goal[2]))
        if not self.fresh and self.clock >= self.thinks and abs(me - self.at[1]) <= CPU_LINED and not self.shot[2] and self.clock >= self.ready[2]:
            self.fire(2)
            self.aim, self.thinks = self.rng.uniform(-CPU_ERR, CPU_ERR), self.clock + self.rng.uniform(*CPU_WAITS)

    def step(self, dt):
        self.since += dt
        self.clock += dt
        if self.state == HIT:
            if self.since >= PAUSE:
                self.round()
            return
        if self.state == OVER:
            return
        if self.cpu:
            self.think(dt)
        for who, tau in ((1, TAU), (2, DRUM_TAU)):
            self.goal[who] = min(max(self.goal[who], SHIP_W / 2), W - SHIP_W / 2)
            was, gap = self.at[who], self.goal[who] - self.at[who]
            self.at[who] = self.goal[who] if abs(gap) < 0.05 else was + gap * (1 - math.exp(-dt / tau))
            self.vel[who] += ((self.at[who] - was) / dt - self.vel[who]) * min(1.0, dt / VEL_TAU)
        for who in (1, 2):
            n = int(SHOT * dt) + 1  # in moves of a pixel or so: a block is 4 high, and a shot is not to step over one
            for _ in range(n):
                if self.state == PLAY and self.shot[who]:
                    self.move(who, dt / n)
        if self.state == PLAY and self.clock - self.grown >= REGROW:  # the cover grows back: any missing block that no shot is at
            self.grown = self.clock
            missing = sorted(b for b in ((c, r) for r, line in enumerate(COVER) for c, mark in enumerate(line) if mark == "#") if b not in self.blocks
                             and not any(s and abs(s[0] - block_box(b)[0] - BLOCK_W / 2) < BLOCK_W and abs(s[1] - block_box(b)[1] - BLOCK_H / 2) < 2 * CELL_H for s in self.shot))
            if missing:
                self.blocks.add(self.rng.choice(missing))


# ---- the app ----
def ship_rects(who, x):  # a shooter with its middle at x: its body, and its gun toward the other
    return ((x - SHIP_W // 2, Y1 if who == 1 else Y2, SHIP_W, SHIP_H), (x - GUN_W // 2, Y1 - GUN_H if who == 1 else Y2 + SHIP_H, GUN_W, GUN_H))


class App:
    def __init__(self, timed=False):
        self.d = d = display.Display()
        screen = d.screen()
        # (bricks.py's window: no window manager's, the whole screen, raised once; deskd.py puts its arrow in the corner)
        self.win = win = screen.root.create_window(0, 0, W, H, 0, screen.root_depth, X.InputOutput, X.CopyFromParent, background_pixel=0, override_redirect=True,
                                                   event_mask=X.ExposureMask | X.KeyPressMask | X.KeyReleaseMask | X.ButtonPressMask | X.PointerMotionMask | X.FocusChangeMask)
        win.set_wm_name("Duel")
        win.set_wm_class("duel", "Duel")
        for name in ("_HUBBA_NO_DWELL", "_HUBBA_BOTH_HANDS", "_HUBBA_DRUM_PUSH"):  # a shooter held still is no click; the drum does not take the pointer from the wand; the drum's push comes as KP_Enter and not as the A button (deskd.py)
            win.change_property(d.intern_atom(name), Xatom.CARDINAL, 32, [1])
        nothing = win.create_pixmap(1, 1, 1)  # the pointer's arrow is not shown over the game: the shooter is where the pointer is, as Bricks' paddle (Kevin, 2026-12-28: "hide the mouse pointer when we use the trackball for pong"). A cursor with nothing in it, as 3 Body's
        nothing.fill_rectangle(nothing.create_gc(foreground=0), 0, 0, 1, 1)
        win.change_attributes(cursor=nothing.create_cursor(nothing, (0, 0, 0), (0, 0, 0), 0, 0))
        self.font, self.gcs = d.open_font("5x7"), {}
        self.game = Game(mode=2 if os.environ.get("DUEL_MODE") == "CPU" else 1)
        self.begin(timed)
        self.keys = {XK.XK_Escape: "leave", XK.XK_q: "leave", XK.XK_Return: "fire", XK.XK_space: "fire", XK.XK_Up: "fire", XK.XK_KP_Enter: "push", XK.XK_w: "push",
                     XK.XK_Left: (1, -1), XK.XK_Right: (1, 1), XK.XK_a: (2, -1), XK.XK_d: (2, 1)}
        win.map()
        win.configure(stack_mode=X.Above)

    def begin(self, timed=False):  # what the app keeps beside its window and its game
        self.shown = self.nothing()  # what the window shows of the game: draw() draws what differs
        self.state, self.mode = self.game.state, self.game.mode  # the game's state and which game, as last drawn
        self.sparks, self.spark_px = [], []
        self.held, self.let_go = {}, None  # the shooters' keys that are down: key code -> (who, way); the (key, time) of the last one let go
        self.viewable, self.focused, self.asked = False, False, 0.0
        self.timed, self.clock = timed, [0.0, 0, 0.0, 0.0]
        self.alive = True

    @staticmethod
    def nothing():
        return {"blocks": set(), "ship": [None, None, None], "shot": [None, None, None], "score": [None, None, None], "mode": None, "words": (False, False)}

    # -- drawing --
    def gc(self, colour):
        if colour not in self.gcs:
            self.gcs[colour] = self.win.create_gc(foreground=colour, background=0, font=self.font, graphics_exposures=False)
        return self.gcs[colour]

    def rect(self, colour, x, y, w, h):
        self.win.fill_rectangle(self.gc(colour), x, y, w, h)

    def words(self, colour, y, text):  # across the middle
        self.win.image_text(self.gc(colour), (W - 5 * len(text)) // 2, y, text)

    def stands(self, x, y):  # whether something that stays is at a pixel (no spark is drawn there): the top row, the shooters' rows, a block, the words
        g = self.game
        if not (0 <= x < W and TOP <= y < H) or Y1 - GUN_H <= y < Y1 + SHIP_H or Y2 <= y < Y2 + SHIP_H + GUN_H:
            return True
        if g.state == OVER and WORDS[0] <= y < WORDS[1]:
            return True
        return (x // CELL_W, (y - COVER_TOP) // CELL_H) in g.blocks

    def draw_sparks(self, dt):  # (bricks.py's)
        if self.spark_px:
            self.win.poly_point(self.gc(0), X.CoordModeOrigin, self.spark_px)
        lit, by_colour = [], {}
        for s in self.sparks:
            s[0], s[1], s[3], s[5] = s[0] + s[2] * dt, s[1] + s[3] * dt, s[3] + 90 * dt, s[5] - dt
            at = (int(s[0]), int(s[1]))
            if s[5] > 0 and not self.stands(*at):
                by_colour.setdefault(s[4], []).append(at)
                lit.append(at)
        self.sparks = [s for s in self.sparks if s[5] > 0 and -20 < s[1] < H]
        for colour, pts in by_colour.items():
            self.win.poly_point(self.gc(colour), X.CoordModeOrigin, pts)
        self.spark_px = lit

    def draw(self, dt=0.0):
        """What differs between the game and what the window shows of it."""
        g, s = self.game, self.shown
        if g.mode != self.mode or (g.state == PLAY and self.state != PLAY):  # another game, a new game or a new round: from a black screen
            self.mode, self.state, self.sparks = g.mode, g.state, []
            return self.repaint()
        if g.state != self.state:  # someone has just been hit: that shooter goes up in sparks, toward the middle of the field
            self.state = g.state
            for _ in range(SPARKS):
                a, v = random.uniform(0, 2 * math.pi), random.uniform(15, 55)
                self.sparks.append([g.at[g.loser] + random.uniform(-4, 4), (Y1 if g.loser == 1 else Y2 + SHIP_H), v * math.cos(a), v * math.sin(a) - (40 if g.loser == 1 else -10),
                                    random.choice((ONE if g.loser == 1 else TWO, WHITE)), random.uniform(0.4, PAUSE - 0.3)])
        for block in s["blocks"] - g.blocks:
            self.rect(0, *block_box(block), BLOCK_W, BLOCK_H)
        for block in g.blocks - s["blocks"]:
            self.rect(BLOCK, *block_box(block), BLOCK_W, BLOCK_H)
        s["blocks"] = set(g.blocks)
        sparks = bool(self.sparks or self.spark_px)
        if sparks:
            self.draw_sparks(dt)
        bitten = set()  # the shooters a shot taken away may have taken a bit of: one that goes by, a pixel from it, is no hit
        for who in (1, 2):
            shot = (round(g.shot[who][0]) - 1, round(g.shot[who][1]) - 1) if g.shot[who] else None
            if shot != s["shot"][who] and s["shot"][who]:
                self.rect(0, *s["shot"][who], 2, 3)
                if s["shot"][who][1] + 3 > Y1 - GUN_H:
                    bitten.add(1)
                if s["shot"][who][1] < Y2 + SHIP_H + GUN_H:
                    bitten.add(2)
            s["shot"][who] = shot
        for who, colour in ((1, ONE), (2, TWO)):
            at = None if g.loser == who else round(g.at[who])  # (the one hit is not there until the next round)
            if at != s["ship"][who] or who in bitten:
                for was in ship_rects(who, s["ship"][who]) if s["ship"][who] is not None else ():
                    self.rect(0, *was)
                for now in ship_rects(who, at) if at is not None else ():
                    self.rect(colour, *now)
                s["ship"][who] = at
        for who, colour in ((1, ONE), (2, TWO)):
            if s["shot"][who]:
                self.rect(WHITE, *s["shot"][who], 2, 3)
            if g.score[who] != s["score"][who]:  # the top row: player one's score right of the arrow, player two's in the corner
                s["score"][who] = g.score[who]
                self.win.image_text(self.gc(colour), 17 if who == 1 else W - 8, 10, str(g.score[who]))
        mode = MODES[g.want - 1].center(3) if g.fresh or g.state == OVER else "   "  # which game, while the drum can still say (Game.drum)
        if mode != s["mode"]:
            s["mode"] = mode
            self.words(WHITE, 10, mode)
        words = (g.state == OVER, g.state == OVER and g.since >= WAIT)
        if words != s["words"]:
            s["words"] = words
            if words[0]:
                colour, text = (ONE, "YOU WIN" if g.cpu else "WAND WINS") if g.winner() == 1 else (TWO, "CPU WINS" if g.cpu else "DRUM WINS")
                self.words(colour, WORDS[0] + 8, text)
            if words[1]:
                self.words(WHITE, WORDS[0] + 20, "TAP TO PLAY")

    def repaint(self):  # all of the window
        self.win.clear_area()
        self.shown, self.spark_px = self.nothing(), []
        self.draw()

    # -- what is done --
    def keys_to_us(self, now):  # (bricks.py's: the keys asked for when the window first shows and when they have gone elsewhere, twice a second at the most)
        if self.viewable and not self.focused and now - self.asked > 0.5:
            self.asked = now
            self.win.set_input_focus(X.RevertToPointerRoot, X.CurrentTime)

    def event(self, e):
        g = self.game
        if e.type == X.MotionNotify:
            g.point(e.event_x)
        elif e.type == X.ButtonPress:
            if e.detail == 1:
                g.point(e.event_x)
                g.fire(1)
            elif e.detail in (4, 5):
                g.drum(1 if e.detail == 5 else -1)
        elif e.type == X.KeyPress:
            does = self.keys.get(self.d.keycode_to_keysym(e.detail, 0))
            if does == "leave":
                self.alive = False
            elif does == "fire":
                g.fire(1)
            elif does == "push":
                g.push()
            elif does is not None:
                if (e.detail, e.time) != self.let_go:  # (not the server repeating a held key)
                    g.nudge(does[0], does[1] * KEY_STEP)
                self.held[e.detail] = does
        elif e.type == X.KeyRelease:
            if self.held.pop(e.detail, None) is not None:
                self.let_go = (e.detail, e.time)
        elif e.type == X.Expose:
            if e.count == 0:
                self.viewable = True
                self.repaint()
        elif e.type in (X.FocusIn, X.FocusOut) and e.detail not in (X.NotifyPointer, X.NotifyPointerRoot, X.NotifyDetailNone):
            self.focused = e.type == X.FocusIn
            if not self.focused:
                self.held = {}

    def run(self):
        d, g = self.d, self.game
        last = due = time.monotonic()
        while self.alive:
            while d.pending_events():
                self.event(d.next_event())
            now = time.monotonic()
            self.keys_to_us(now)
            if self.viewable and now >= due:
                dt, last, due = min(now - last, 0.05), now, max(due + FRAME, now)  # (a frame that came late is not made up for)
                for who, way in self.held.values():
                    g.nudge(who, way * KEY_SPEED * dt)
                g.step(dt)
                for what in g.events:
                    click(CLICKS[what])
                del g.events[:]
                self.draw(dt)
                if self.timed:
                    c, t = self.clock, time.monotonic()
                    if c[1] == 0:
                        c[0] = now
                    c[1:] = c[1] + 1, c[2] + t - now, max(c[3], t - now)
                    if t - c[0] >= 1.0:
                        print(f"{c[1] / (t - c[0]):5.1f} frames/s  {1e3 * c[2] / c[1]:5.2f} ms a frame  the longest {1e3 * c[3]:5.2f} ms  {g.state}  {MODES[g.mode - 1]}  score {g.score[1]}-{g.score[2]}  blocks {len(g.blocks)}",
                              file=sys.stderr, flush=True)
                        self.clock = [0.0, 0, 0.0, 0.0]
            d.flush()
            if self.alive and not d.pending_events():  # asleep until X says something or the next frame is due; with the game over and the sparks out, a second at a time
                resting = g.state == OVER and g.since > WAIT + 1 and not self.sparks and not self.spark_px and self.shown["mode"] == MODES[g.want - 1].center(3)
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
NOTICES = 0.75  # the share of the shots coming at it that the script of played() steps aside from


def played(games, seed, mode=2):
    """So many games of a script against the shooter that plays by itself (what its numbers are set by) -> (games the
    script won, the points of each side, the seconds of every round). The script is a plain player: it goes to stand
    under the other, fires when it is lined up, and steps aside from a shot that is about to hit it."""
    rng = random.Random(seed)
    won, points, rounds = 0, [0, 0], []
    for _ in range(games):
        g = Game(rng, mode)
        began, seen = 0.0, {}  # (seen: whether it has noticed each shot that came at it: three in four, as a person looking at their own shot)
        while g.state != OVER and g.clock < 600:
            s = g.shot[2]
            dodge = s and Y1 - s[1] < 45 and abs(bounced(s[0] + s[2] * (Y1 - s[1]) / SHOT) - g.at[1]) < SHIP_W / 2 + 3 and seen.setdefault(id(s), rng.random() < NOTICES)
            g.point(g.at[1] + (25 if g.at[1] < W / 2 else -25) if dodge else g.at[2] + 2 * math.sin(g.clock))
            if abs(g.at[1] - g.at[2]) < 5:
                g.fire(1)
            was = g.state
            g.step(FRAME)
            if was == PLAY and g.state != PLAY:
                rounds.append(g.clock - began)
            elif was == HIT and g.state == PLAY:
                began = g.clock
        won += g.state == OVER and g.winner() == 1
        points[0], points[1] = points[0] + g.score[1], points[1] + g.score[2]
    return won, points, rounds


class Picture:
    """A window made of nothing but its picture: what the app's drawing is checked against, with no X. Every pixel
    is a colour (0: dark); a letter is its whole 5 x 7 cell, lit or (a space) dark; anything else asked of it is
    done by doing nothing."""

    def __init__(self):
        self.px = [0] * (W * H)

    def create_gc(self, foreground=0, **more):
        return foreground

    def fill_rectangle(self, colour, x, y, w, h):
        for yy in range(max(0, y), min(H, y + h)):
            for xx in range(max(0, x), min(W, x + w)):
                self.px[yy * W + xx] = colour

    def poly_point(self, colour, mode, points):
        for x, y in points:
            self.px[y * W + x] = colour

    def image_text(self, colour, x, y, text):
        for n, letter in enumerate(text):
            self.fill_rectangle(0 if letter == " " else colour, x + 5 * n, y - 7, 5, 7)

    def clear_area(self):
        self.px = [0] * (W * H)

    def __getattr__(self, name):
        return lambda *a, **more: None


def check():
    global X
    rng = random.Random(4)

    def run(g, seconds, until=lambda g: False):  # stepped that long, or until something is so -> whether it came to be
        for _ in range(int(seconds / FRAME)):
            g.step(FRAME)
            assert all(not s or (1 <= s[0] <= W - 1 and TOP <= s[1] <= H + 1) for s in g.shot), g.shot  # a shot never leaves the field but past its ends
            if until(g):
                return True
        return False

    # the field turned over is itself, and mirrored is itself: the shooters as far from its ends, the cover in its middle
    whole = {(c, r) for r, line in enumerate(COVER) for c, mark in enumerate(line) if mark == "#"}
    assert Y2 - TOP == H - (Y1 + SHIP_H) and COVER_TOP - TOP == H - (COVER_TOP + (len(COVER) - 1) * CELL_H + BLOCK_H) and COLS * CELL_W == W
    assert COVER == COVER[::-1] and all(line == line[::-1] and len(line) == COLS for line in COVER) and len(whole) == 36
    assert sorted(sum(line[c] == "#" for line in COVER) for c in range(COLS)) == [1] * 6 + [3] * 6 + [4] * 3  # one block between the diamonds and at the walls, four through their middles
    assert COVER_TOP + len(COVER) * CELL_H <= WORDS[0] and WORDS[1] < Y1 - GUN_H and Y2 + SHIP_H + GUN_H < COVER_TOP
    # the light: under a tenth of the screen
    assert LIT_MOST == 36 * 28 + 66 + 12 + 50 + 70 + 105 + 700 and LIT_MOST / (W * H) < 0.10
    assert bounced(10) == 10 and bounced(-10) == 10 and bounced(W + 10) == W - 10 and bounced(2 * W + 10) == 10

    # a shot straight up an open field hits the other shooter: a point, both stand still, then the next round with the cover whole
    g = Game(rng)
    g.blocks = set()
    g.fire(1)
    assert g.shot[1][2:] == [0.0, -SHOT] and not g.fresh and g.events == ["shot"]
    g.fire(1)  # one shot in flight a player
    assert g.events == ["shot"]
    assert run(g, 2, until=lambda g: g.state == HIT) and g.score == [None, 1, 0] and g.loser == 2 and g.shot == [None, None, None] and g.events == ["shot", "hit"]
    g.point(20), g.fire(1), g.fire(2)
    assert not run(g, PAUSE - 0.1, until=lambda g: g.state != HIT) and g.at[1] == W / 2 and g.shot == [None, None, None]  # (nobody moves, nobody fires)
    assert run(g, 0.2, until=lambda g: g.state == PLAY) and g.blocks == whole and g.loser == 0
    # ...and down it, player two's the same
    g.blocks, g.at[1], g.goal[1] = set(), W / 2, W / 2
    g.fire(2)
    assert g.shot[2][3] == SHOT and run(g, 2, until=lambda g: g.state == HIT) and g.score == [None, 1, 1] and g.loser == 1

    # a block takes a shot and is gone, and so is the shot; the next shot waits RELOAD; the block grows back
    g = Game(rng)
    g.fire(1)
    assert run(g, 1, until=lambda g: not g.shot[1]) and whole - g.blocks == {(7, 4)} and g.state == PLAY and g.score == [None, 0, 0]
    g.fire(1)
    assert not g.shot[1]
    run(g, RELOAD + 0.05)
    g.fire(1)
    assert g.shot[1] and run(g, 1, until=lambda g: not g.shot[1]) and whole - g.blocks == {(7, 4), (7, 3)}
    assert run(g, 2 * REGROW + 0.1, until=lambda g: g.blocks == whole)
    # the thin places: one shot between two diamonds opens a way, and the next goes through to the other end
    g = Game(rng)
    g.at[1] = g.goal[1] = g.at[2] = g.goal[2] = 4.5 * CELL_W
    g.fire(1)
    assert run(g, 1, until=lambda g: not g.shot[1]) and whole - g.blocks == {(4, 2)}
    run(g, RELOAD + 0.05)
    g.fire(1)
    assert run(g, 1, until=lambda g: g.state == HIT) and g.score[1] == 1

    # a shooter on the move fires at an angle (a share of its speed, never more than SLANT of SHOT), and the shot bounces off a side wall
    g = Game(rng)
    g.blocks = set()
    g.at[1] = g.goal[1] = 20.0
    g.point(120)
    run(g, 0.06)
    assert g.vel[1] > 300
    g.fire(1)
    assert g.shot[1][2] == SLANT * SHOT
    g.at[2] = g.goal[2] = 20.0
    assert run(g, 2, until=lambda g: g.shot[1] and g.shot[1][2] < 0) and g.shot[1][0] > W - 3  # (off the right wall, and still flying)
    g = Game(rng)
    g.vel[1] = 60.0
    g.fire(1)
    assert g.shot[1][2] == CARRY * 60

    # first to WIN_AT: the game is over, the words are the winner's; a touch too soon is nothing, then it is a new game
    g = Game(rng)
    for n in range(WIN_AT):
        g.blocks = set()
        g.at[1] = g.goal[1] = g.at[2] = g.goal[2] = 60.0
        g.fire(1)
        assert run(g, 2, until=lambda g: g.state != PLAY) and g.score[1] == n + 1
        run(g, PAUSE + 0.1)
    assert g.state == OVER and g.winner() == 1 and g.events[-1] == "won" and g.events.count("hit") == WIN_AT - 1
    g.since = 0.0
    g.fire(1), g.drum(1)
    assert g.state == OVER and g.want == 1  # (too soon: the hand that was playing)
    run(g, WAIT + 0.1)
    g.drum(1)
    assert (g.want, g.mode, g.state) == (2, 1, OVER)  # (what is on the screen stays: only the letters change)
    g.push()
    assert (g.mode, g.cpu, g.state, g.score, g.fresh, g.blocks == whole) == (2, True, PLAY, [None, 0, 0], True, True)

    # which game: the drum says it before a game's first shot and no further than the last or the first; after that shot it is player two's shooter
    g = Game(rng)
    g.drum(1), g.drum(1)
    assert (g.mode, g.cpu, MODES[g.mode - 1]) == (2, True, "CPU")
    g.drum(-1), g.drum(-1)
    assert (g.mode, g.cpu, g.goal[2]) == (1, False, W / 2)
    g.push()
    assert g.shot[2] and not g.shot[1] and not g.fresh  # (the drum's push: player two's shot)
    g.drum(1), g.drum(1), run(g, 0.5)
    assert g.mode == 1 and abs(g.at[2] - (W / 2 + 2 * DRUM)) < 0.1 and g.at[1] == W / 2
    g.nudge(2, -500), g.nudge(1, 500), run(g, 0.5)
    assert (g.at[2], g.at[1]) == (SHIP_W / 2, W - SHIP_W / 2)  # (the walls are reached, and not passed)

    # the shooter that plays by itself: it never fires a game's first shot; the drum and its push are player one's;
    # it comes over player one and fires back; a shot it sees late it does not get out of the way of
    g = Game(rng, mode=2)
    run(g, 3)
    assert g.fresh and not g.shot[2] and g.events == []
    g.at[1] = g.goal[1] = 30.0
    g.push()
    assert g.shot[1] and not g.shot[2]
    g.drum(1)
    assert g.goal[1] == 30.0 + DRUM and g.mode == 2
    assert run(g, 4, until=lambda g: g.shot[2]) and abs(g.at[2] - g.at[1]) <= CPU_LINED + 1
    g = Game(rng, mode=2)
    g.blocks, g.fresh = set(), False
    g.at[1] = g.goal[1] = 60.0
    g.at[2] = g.goal[2] = 66.0
    g.vel[1], g.thinks = 0.0, 99.0
    g.shot[1] = [66.0, Y2 + SHIP_H + GUN_H + CPU_SEES - 1, 0.0, -SHOT]  # (a shot it has only just seen)
    assert run(g, 1, until=lambda g: g.state == HIT) and g.loser == 2
    # ...and games of it against a script: both sides score, the script wins more games than it loses, a round is seconds and not minutes
    won, points, rounds = played(30, 1)
    assert 15 <= won <= 28 and points[1] > 30 and 2 < sum(rounds) / len(rounds) < 30, (won, points, sum(rounds) / len(rounds))

    # the drawing, against a window that is nothing but its picture: no line of it raises through whole games of both
    # kinds; never more lit than LIT_MOST; the words are the winner's; and whenever no spark is in the air, the picture
    # drawn bit by bit is the picture a repaint from nothing makes
    X = Picture()  # (the module's X: only its names are asked for)
    random.seed(7)
    for mode, script in ((1, True), (1, False), (2, True), (2, False)):
        g = Game(random.Random(mode), mode)
        app = App.__new__(App)
        app.game, app.win, app.d, app.gcs, app.font = g, Picture(), Picture(), {}, None
        app.begin()
        said, most = set(), 0
        words = app.words
        app.words = lambda colour, y, text: (said.add(text), words(colour, y, text))
        app.repaint()
        g.drum(1), app.draw(FRAME), g.drum(-1), app.draw(FRAME)
        if g.mode != mode:
            g.drum(1 if mode == 2 else -1), app.draw(FRAME)
        while g.clock < 900 and not (g.state == OVER and g.since > WAIT + 1.5):
            if g.state == OVER:
                pass  # (nobody touches it: a touch now would be the next game)
            elif script:  # player one wins: under the other, firing (the one that plays by itself is kept from firing: it would win some)
                g.point(g.at[2])
                g.fire(1)
                g.thinks = 1e9
            else:  # player two does: over the other, firing (the one that plays by itself needs a first shot from somebody)
                g.goal[2] = g.at[1]
                g.fire(2) if mode == 1 else g.fire(1) if g.fresh else None
            g.step(FRAME), app.draw(FRAME)
            if int(g.clock / FRAME) % 5 == 0:
                most = max(most, sum(1 for p in app.win.px if p))
            if not app.sparks and not app.spark_px and int(g.clock / FRAME) % 25 == 0:
                bit_by_bit, app.win = app.win.px, Picture()
                app.repaint()
                assert app.win.px == bit_by_bit, (mode, script, g.clock)
        want = ("YOU WIN" if mode == 2 else "WAND WINS") if script else ("CPU WINS" if mode == 2 else "DRUM WINS")
        assert g.state == OVER and (g.winner() == 1) == script and want in said and "TAP TO PLAY" in said and MODES[mode - 1].center(3) in said, (mode, script, g.score, sorted(said))
        assert 0 < most <= LIT_MOST, (most, LIT_MOST)
    # a shot that goes by a pixel from a shooter is no hit, and taking it away takes nothing of the shooter with it
    g = Game(random.Random(1))
    app = App.__new__(App)
    app.game, app.win, app.d, app.gcs, app.font = g, Picture(), Picture(), {}, None
    app.begin()
    app.repaint()
    g.blocks, g.grown = set(), 99.0
    g.at[2] = g.goal[2] = 60.6
    g.at[1] = g.goal[1] = 66.2
    g.fire(1)
    for _ in range(80):
        g.step(FRAME), app.draw(FRAME)
        bit_by_bit, app.win = app.win.px, Picture()
        app.repaint()
        assert app.win.px == bit_by_bit
    assert g.score == [None, 0, 0] and not g.shot[1]
    print("duel.py: all of it passed")


if __name__ == "__main__":
    check() if "--check" in sys.argv else main()
