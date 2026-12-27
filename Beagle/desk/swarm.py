#!/usr/bin/env python3
"""Swarm: a fixed shooter that takes the whole 135 x 160 screen (README.md: the apps).

A formation of small attackers stands at the top; the ship is near the bottom and fires straight
up by itself, about twice a second: nothing is held. Attackers peel off, two at once at first and
more later, and dive at where the ship was when they left, each kind on its own run:

    darts (orange)  weave from side to side all the way down, go out by the bottom and come
                    back in at the top, down to their place
    kites (green)   fly a figure of eight whose lowest point is in the ship's row, where the
                    ship was, and climb back to their place
    rings (violet)  plunge, turning towards the ship only late, and come back as the darts do

A diver may drop one bomb. A diver or a bomb that meets the ship takes it: three ships, the next
one 1.5 s later, blinking and safe for as long again. An attacker shot in the formation scores
10, 20 or 30 by its kind, a diver twice that. When none is left the next wave comes: another of
the five formations, the dives sooner, faster, more at once and with more bombs, each up to a
ceiling. The score and the ships left are in the top row.

    the pointer     the ship is under it: hovering is enough, nothing is pressed. It follows
                    through SLACK pixels of play, so a pointer that trembles moves nothing
    the wheel       (the drum) the ship a few pixels a click
    a touch, Return, space, up
                    starts the game, and a new one after the last ship is lost. Return is OK,
                    the A button and the drum's push
    Escape, q       leave: Back and the B button (deskd.py's corner arrow cuts the app off)
bricks.py has A and B as F1 and F2; README.md, "The controls", is the later word (2026-12-19: A
is a tap of Return, B a tap of Escape) and is what is followed here.

The clicker says what happened (CLICKS: lines added to Hubba's `say` file): a tap for a diver
shot, two thumps for the ship hit, three short ones at a wave's end; never two within CLICK_GAP.

The screen is LEDs and the panel's supply cannot take a mostly lit one: everything is small and
on black. If every one of the 36 places had the largest attacker (no formation has more than
24), that with the ship, the shots, the bombs, the pops, the top row and the words would be
LIT_MOST pixels, 7.7 % of the screen; check() adds it up and holds it under 15 %.

Only what changed is drawn: what moved is blacked out where it was (one request for all of it),
what stood under those boxes is put again, and what is new is put as rectangles, one request a
colour. NOT YET RUN ON THE BOARD OR ON ANY X SERVER (2026-12-26): no frame time is known; --time
tells them. On a pretend X on the Mac a frame of play is 2 to 5 requests, 9 at the most (a wave
begins), as many as Bricks' there, with 17 rectangles in them where Bricks' have 3; a game over sleeps.

    python3 swarm.py            the game
    python3 swarm.py --time     the same, and a line a second to stderr: frames, ms a frame
    python3 swarm.py --check    the pure parts, without an X server
SWARM_ROWS=1 keeps only so many rows of every formation: for trying how a wave ends.
"""
import math, os, random, select, sys, time

W, H = 135, 160
TOP = 14  # the field's top. Above it: deskd.py's arrow in the corner, the score, the ships left
COLS, ROWS = 9, 4  # the places of the formation
CELL_W, CELL_H, FX, FY = 13, 9, 12, 20  # a place; the formation's left and top. An attacker is 7 x 5, at its place's top left
SHIP_W, SHIP_H, SHIP_Y = 9, 6, 146  # (its top: eight rows from the bottom, so a diver that gets by is seen to go)
LIVES = 3
SHOT_H, SHOT_SPEED, FIRE_EVERY, SHOTS = 4, 130.0, 0.45, 3  # the ship's shots: pixels long, pixels a second, seconds apart, the most in flight
BOMB_H, BOMB_SPEED, BOMB_Y, BOMBS = 3, 70.0, 66, 4  # the divers' bombs: the same, the row a diver drops its one at, the most in flight
EIGHT_T, EIGHT_R = 3.4, 26.0  # a kite's figure of eight: seconds for all of it, pixels to either side
WEAVE_T, HOME = 0.9, 45.0  # seconds for a weave there and back; pixels a second from the top back to its place
FIRST_DIVE, DIVE_EVERY, SOONER, DIVE_LEAST = 1.5, 2.2, 0.88, 0.7  # seconds before a wave's first dive; between dives in wave 1; times so much each wave; never under
DIVERS, DIVERS_MOST = 2, 4  # out at once in wave 1, one more every second wave; never more
FASTER, FASTEST = 1.07, 1.6  # the divers so much faster each wave; never more than so many times wave 1's
BOMBING = 0.5  # the chance that a diver drops its bomb in wave 1; a tenth more each wave
RESPAWN, SHIELD = 1.5, 1.5  # seconds without a ship after a hit; seconds the next one blinks and cannot be hit
POP, POPS = 0.2, 6  # seconds a pop shows where something was hit; the most at once
SLACK, TAU = 3.0, 0.03  # as Bricks' paddle: pixels the pointer may move before the ship does (the probe's place trembles); seconds the ship takes over two thirds of a move
WAIT = 0.8  # seconds after the last ship before a touch is a new game: the touch that was playing is not it
CLEAR_SHOW = 1.5  # seconds between a wave's end and the next
WHEEL = 6  # pixels a click of the wheel
FRAME = 1 / 50
CLICK_GAP = 0.13  # seconds between two clicks at the least
CLICKS = {"shot": "tap", "hit": "50 40 50", "wave": "15 45 15 45 15"}  # what Hubba's clicker plays: its tap; else ms in, out, in (../click.h). Guesses: no relay has played them. (Hubba takes no tap within 120 ms of a click's end: such a one goes unfelt)
SAY = os.environ.get("HUBBA_RUN", "/run/hubba") + "/say"
WHITE, SHIP, ORANGE, GREEN, VIOLET, RED, YELLOW = 0xFFFFFF, 0x20D0FF, 0xFF9010, 0x30E040, 0xE040FF, 0xFF2020, 0xFFE020
WORDS = (84, 108)  # the rows the two lines of words stand in
READY, PLAY, CLEARED, OVER = "ready", "play", "cleared", "over"  # before the first touch; a wave; between two; no ship is left


def shape(colour, *rows):
    """A picture as rectangles (colour, x, y, w, 1), one for each run along a row: '#' in its colour, 'o' in white."""
    out = []
    for y, row in enumerate(rows):
        x = 0
        while x < len(row):
            n = len(row) - x - len(row[x:].lstrip(row[x]))
            if row[x] != ".":
                out.append((WHITE if row[x] == "o" else colour, x, y, n, 1))
            x += n
    return out


SHAPES = {"ship": shape(SHIP, "....o....", "....o....", "...###...", ".#.###.#.", "#########", "##.###.##"),
          "dart": shape(ORANGE, "#.....#", "##...##", ".##.##.", "..###..", "...#..."),
          "kite": shape(GREEN, "...#...", "..###..", "###.###", "..###..", "...#..."),
          "ring": shape(VIOLET, ".#####.", "#.....#", "#..#..#", "#.....#", ".#####."),
          "pop": shape(YELLOW, ".#...#.", "...#...", "#.#.#.#", "...#...", ".#...#."),
          "shot": [(WHITE, 0, 0, 1, SHOT_H)], "bomb": [(RED, 0, 0, 1, BOMB_H)]}
SIZE = {name: (max(x + w for _, x, _, w, _ in s), max(y + h for _, _, y, _, h in s)) for name, s in SHAPES.items()}
LIT = {name: sum(w * h for _, _, _, w, h in s) for name, s in SHAPES.items()}  # the pixels each lights
# A mark in a formation: its shape, its score there (twice that diving), pixels a second down, pixels of weave, how late it turns to the ship (a kite: none, the eight)
KINDS = {"D": ("dart", 10, 62.0, 13.0, 1), "K": ("kite", 20, 0.0, 0.0, 0), "R": ("ring", 30, 96.0, 0.0, 3)}
WAVES = [["D.......D", "KD.....DK", ".KD...DK.", "..KDRDK.."],  # a wedge
         ["DDD...DDD", "DKD...DKD", "DDD...DDD", ".R.....R."],  # two flocks
         ["D.K.R.K.D", ".D.K.K.D.", "D.K.R.K.D", ".D.K.K.D."],  # a net
         ["KDDDDDDDK", "D...R...D", "D...R...D", "KDDDDDDDK"],  # a frame
         ["....R....", "..KKRKK..", "DDKKRKKDD", "..DD.DD.."]]  # an arrowhead
# every place with the largest attacker, the ship, shots, bombs, pops, six digits, the ships left (11 each), the words (a letter is 5 x 7)
LIT_MOST = COLS * ROWS * max(LIT[k[0]] for k in KINDS.values()) + LIT["ship"] + SHOTS * SHOT_H + BOMBS * BOMB_H + POPS * LIT["pop"] + 6 * 35 + LIVES * 11 + (9 + 11) * 35


def cell_at(cell):  # -> x, y of a place's top left
    return FX + cell[0] * CELL_W, FY + cell[1] * CELL_H


def click(pattern, say=None):
    """The clicker, as deskd.py's click(): a line added to Hubba's `say` file, never written over it. No folder, as on the Mac: no click, no error."""
    try:
        with open(say or SAY, "a") as f:
            f.write("click " + pattern + "\n")
    except OSError:
        pass


class Diver:
    """An attacker out of the formation: its place there and its kind, where its left edge is to be in the ship's
    row (aim), the side it swings to first, the seconds flown; x, y its top left."""

    def __init__(self, cell, kind, aim, side):
        self.cell, self.kind, self.aim, self.side = cell, kind, aim, side
        self.t, self.home, self.dropped = 0.0, False, False  # (home: it is coming back in from the top; dropped: its bomb's row is passed)
        self.x, self.y = cell_at(cell)


class Game:
    """The game, with no X in it: step(dt) moves it on, and the formation (cells: place -> mark), what flies
    (things()), the words, the score, the lives, the state and the clicks to play (events) are there to be shown."""

    def __init__(self, rng=random, rows=ROWS):
        self.rng, self.rows = rng, rows
        self.ship = self.goal = W / 2  # the ship's middle, and where it is going
        self.clock, self.clicked, self.owed, self.events = 0.0, -1.0, None, []  # seconds stepped in all; when the last click was; one that waits its turn; the clicks, for the App to play and take away
        self.new_game()
        self.state = READY

    def new_game(self):
        self.score, self.lives, self.wave = 0, LIVES, 0
        self.next_wave()

    def next_wave(self):
        self.wave += 1
        n = self.wave - 1
        layout = WAVES[n % len(WAVES)][:self.rows]  # ponytail: a wave stands in its places at once and stands still. Flown in or swaying, every attacker would be drawn again a step: one copy_area of the formation's rows is the way, if it is wanted
        self.cells = {(c, r): mark for r, line in enumerate(layout) for c, mark in enumerate(line) if mark != "."}
        self.pace, self.every = min(FASTER ** n, FASTEST), max(DIVE_EVERY * SOONER ** n, DIVE_LEAST)  # what gets harder: the divers' speed, the seconds between dives,
        self.most, self.bombing = min(DIVERS + n // 2, DIVERS_MOST), min(BOMBING + 0.1 * n, 1.0)  # how many are out at once, how likely a bomb
        self.divers, self.shots, self.bombs, self.pops = [], [], [], []  # Divers; [x, y] of a shot's and a bomb's top; [x, y, seconds left]
        self.dive_in, self.fire_in, self.away, self.shield = FIRST_DIVE, FIRE_EVERY, 0.0, 0.0  # seconds to the next dive and shot; without a ship; of blinking left
        self.state, self.since = PLAY, 0.0  # (since: seconds in this state)

    def press(self):  # a touch, OK, the space bar
        if self.state == READY:
            self.state, self.since = PLAY, 0.0
        elif self.state == OVER and self.since >= WAIT:
            self.new_game()

    def point(self, x):
        """The pointer is at x. The ship follows it as if on a short string, as Bricks' paddle does: only when
        the pointer is more than SLACK from where it is going, so a pointer that trembles moves nothing."""
        self.goal = min(max(self.goal, x - SLACK), x + SLACK)

    def nudge(self, dx):  # the wheel and the keys: by so much, with no slack
        self.goal += dx

    def click(self, kind):
        """Something to be felt. Never two within CLICK_GAP (a new click cuts off the one being played, and a
        buzz says nothing): inside the gap a diver shot goes unfelt, the ship's hit and the wave's end wait
        until it is over, the hit before the wave's end."""
        if self.clock - self.clicked >= CLICK_GAP:
            self.events.append(kind)
            self.clicked, self.owed = self.clock, None
        elif kind != "shot" and self.owed != "hit":
            self.owed = kind  # ponytail: one click waits, not a queue: a hit and a wave's end inside one gap, and the wave's end is not felt

    def words(self):  # the two lines across the middle
        over = "GAME OVER", "TAP TO PLAY" if self.since >= WAIT else ""
        return {READY: ("SWARM", "TAP TO PLAY"), CLEARED: ("WAVE %d" % (self.wave + 1), ""), OVER: over}.get(self.state, ("", ""))

    def things(self):
        """What is to be seen besides the formation, as (shape, x, y), whole pixels of its top left. The ship's
        mast is the column its shots leave from; while it is shielded it shows every other tenth of a second."""
        out = [("pop", x, y) for x, y, _ in self.pops] + [(KINDS[d.kind][0], round(d.x), round(d.y)) for d in self.divers]
        out += [("shot", x, round(y)) for x, y in self.shots] + [("bomb", x, round(y)) for x, y in self.bombs]
        if self.state != OVER and self.away <= 0 and int(self.shield * 10) % 2 == 0:
            out.append(("ship", int(self.ship) - SHIP_W // 2, SHIP_Y))
        return out

    def step(self, dt):
        self.since += dt
        self.clock += dt
        self.goal = min(max(self.goal, SHIP_W / 2), W - SHIP_W / 2)
        gap = self.goal - self.ship
        self.ship = self.goal if abs(gap) < 0.05 else self.ship + gap * (1 - math.exp(-dt / TAU))
        self.pops = [[x, y, left - dt] for x, y, left in self.pops if left > dt]
        if self.owed and self.clock - self.clicked >= CLICK_GAP:
            self.click(self.owed)
        if self.state == CLEARED and self.since >= CLEAR_SHOW:
            self.next_wave()
        elif self.state == PLAY:
            self.play(dt)
        del self.pops[:-POPS]  # (never more than POPS: the oldest go)

    def play(self, dt):
        if self.away > 0:  # no ship: the next comes after RESPAWN, shielded; until then nothing is fired and nobody leaves the formation
            self.away -= dt
            if self.away <= 0:
                self.shield = SHIELD
        else:
            self.shield = max(0.0, self.shield - dt)
            self.fire_in -= dt
            if self.fire_in <= 0 and len(self.shots) < SHOTS:
                self.fire_in = FIRE_EVERY
                self.shots.append([int(self.ship), float(SHIP_Y - SHOT_H)])
            self.dive_in -= dt
            if self.dive_in <= 0 and self.cells and len(self.divers) < self.most:
                self.dive_in = self.every
                self.peel(self.rng.choice(sorted(self.cells)))
        for shot in self.shots[:]:  # up. All the rows passed since the last frame are looked at, so a long frame steps over nobody
            was, shot[1] = shot[1], shot[1] - SHOT_SPEED * dt
            if self.struck(shot[0], shot[1], was + SHOT_H) or shot[1] < TOP:
                self.shots.remove(shot)
        bare = self.away <= 0 and self.shield <= 0  # whether the ship can be hit
        for d in self.divers[:]:
            if not self.fly(d, dt):
                self.divers.remove(d)
                self.cells[d.cell] = d.kind
            # into the ship (the middle 7 of its 9, from its third row: forgiving): both go
            # ponytail: a diver is not swept as a shot is: the fastest moves 7.7 pixels in a frame of 0.05 s and these rows are 9 for it; a FASTEST over 1.8 wants its move cut into steps
            elif bare and abs(d.x + 3.5 - self.ship) < 7 and SHIP_Y - 3 < d.y < SHIP_Y + SHIP_H:
                self.divers.remove(d)
                self.gone(d.kind, d.x, d.y, 0)
                bare = self.lose()
            elif not d.dropped and not d.home and d.y >= BOMB_Y:
                d.dropped = True
                if len(self.bombs) < BOMBS and self.rng.random() < self.bombing:  # ponytail: a bomb falls straight down, not at the ship: the diver's own aim is all the aiming there is
                    self.bombs.append([round(d.x) + 3, d.y + 5])
        for bomb in self.bombs[:]:
            was, bomb[1] = bomb[1], bomb[1] + BOMB_SPEED * dt
            if bare and abs(bomb[0] + 0.5 - self.ship) < 4 and was < SHIP_Y + SHIP_H and bomb[1] + BOMB_H > SHIP_Y + 2:
                self.bombs.remove(bomb)
                bare = self.lose()
            elif bomb[1] >= H:
                self.bombs.remove(bomb)
        if self.state == PLAY and not self.cells and not self.divers:  # the wave's end: what still flies goes
            self.state, self.since, self.shots, self.bombs = CLEARED, 0.0, [], []
            self.click("wave")

    def peel(self, cell):  # one leaves its place and dives at where the ship is now
        self.divers.append(Diver(cell, self.cells.pop(cell), min(max(self.ship - 3.5, 0.0), W - 7.0), self.rng.choice((-1, 1))))

    def fly(self, d, dt):
        """A diver dt further along its run -> whether it is still out. Where it is follows from its time alone.
        A dart or a ring falls at its own speed, sliding to its aim as it nears the ship's row (a ring late: its
        bend), a dart weaving more the lower it is; past the bottom it is `home`: in again at the top, over its
        place, and down to it. A kite's eight touches the ship's row half way, at its aim, and ends in its place."""
        (sx, sy), (_, _, fall, weave, bend) = cell_at(d.cell), KINDS[d.kind]
        d.t += dt * self.pace
        if d.home:
            d.x, d.y = sx, TOP + HOME * d.t
            return d.y < sy
        if fall:
            u = min(1.0, d.t * fall / (SHIP_Y - sy))  # (1: at the ship's row, and from there straight on)
            d.x = sx + (d.aim - sx) * u ** bend + d.side * weave * math.sin(2 * math.pi * d.t / WEAVE_T) * min(1.0, 2 * u)
            d.y = sy + fall * d.t
            if d.y >= H:
                d.home, d.t = True, 0.0
        else:
            u = d.t / EIGHT_T
            d.x = sx + (d.aim - sx) * math.sin(math.pi * u) ** 2 + d.side * EIGHT_R * math.sin(2 * math.pi * u)
            d.y = sy + (SHIP_Y - sy) * math.sin(math.pi * u)
        d.x = min(max(d.x, 0.0), W - 7.0)
        return fall > 0 or u < 1

    def struck(self, x, top, bottom):
        """The ship's shot in column x has passed the rows top to bottom: the attacker it met there goes, a
        diver before one in the formation and the lowest first -> whether there was one. A pixel beside an
        attacker still hits: forgiving. Only a diver shot is felt: the formation's would be a buzz."""
        for d in self.divers:
            if -1 <= x - round(d.x) <= 7 and d.y < bottom and d.y + 5 > top:  # ponytail: an attacker is hit as its 7 x 5 box, not as its lit pixels
                self.divers.remove(d)
                self.gone(d.kind, d.x, d.y, 2)
                self.click("shot")
                return True
        c, off = divmod(x - FX + 1, CELL_W)
        if off <= 8 and top < FY + ROWS * CELL_H:
            for r in range(ROWS - 1, -1, -1):
                y = FY + r * CELL_H
                if (c, r) in self.cells and y < bottom and y + 5 > top:
                    self.gone(self.cells.pop((c, r)), FX + c * CELL_W, y, 1)
                    return True
        return False

    def gone(self, kind, x, y, times):  # an attacker hit: scored so many times its kind's score, and a pop where it was
        self.score += KINDS[kind][1] * times
        self.pops.append([round(x), round(y), POP])

    def lose(self):  # the ship is hit -> False: it cannot be hit again
        self.lives -= 1
        self.pops.append([int(self.ship) - 3, SHIP_Y, 2 * POP])
        self.click("hit")
        if self.lives > 0:
            self.away = RESPAWN
        else:
            self.state, self.since = OVER, 0.0
        return False


# ---- the app ----
class App:
    def __init__(self, timed=False):
        self.d = d = display.Display()
        screen = d.screen()
        # As Bricks' window: no window manager's, the whole screen, raised once: deskd.py takes it for an app that has the screen and puts its arrow in the corner
        self.win = win = screen.root.create_window(0, 0, W, H, 0, screen.root_depth, X.InputOutput, X.CopyFromParent, background_pixel=0, override_redirect=True,
                                                   event_mask=X.ExposureMask | X.KeyPressMask | X.ButtonPressMask | X.PointerMotionMask | X.FocusChangeMask)
        win.set_wm_name("Swarm")
        win.set_wm_class("swarm", "Swarm")
        win.change_property(d.intern_atom("_HUBBA_NO_DWELL"), Xatom.CARDINAL, 32, [1])  # the ship held still under an attacker is not a click
        self.font, self.gcs = d.open_font("5x7"), {}  # (a gc for each colour, made when it is first drawn with)
        rows = os.environ.get("SWARM_ROWS", "")
        self.game = Game(rows=max(1, int(rows)) if rows.isdigit() else ROWS)
        self.shown, self.state = self.nothing(), READY  # what the window shows of the game: draw() draws what differs; the game's state as it was last drawn
        self.viewable, self.focused, self.asked = False, False, 0.0  # the window has shown; the keys are ours; when they were last asked for
        self.timed, self.clock, self.alive = timed, [0.0, 0, 0.0, 0.0], True  # --time: since when; frames; seconds in them; the longest
        self.keys = {XK.XK_Escape: "leave", XK.XK_q: "leave", XK.XK_Return: "press", XK.XK_KP_Enter: "press", XK.XK_space: "press", XK.XK_Up: "press"}
        win.map()
        win.configure(stack_mode=X.Above)  # (once: deskd.py's arrow raises itself over whatever covers it, and two that do would never rest)

    @staticmethod
    def nothing():
        return {"cells": set(), "things": set(), "score": None, "lives": None, "words": ("", "")}

    # -- drawing --
    def gc(self, colour):
        if colour not in self.gcs:
            self.gcs[colour] = self.win.create_gc(foreground=colour, background=0, font=self.font, graphics_exposures=False)
        return self.gcs[colour]

    def draw(self):
        """What differs between the game and what the window shows of it. A shape is put as its lit pixels alone,
        so putting one never takes anything away; only the black boxes do, and whatever stands under one of
        them (an attacker a diver flew over, the ship beside a bomb, the words) is put again after."""
        g, s = self.game, self.shown
        if g.state != self.state:
            self.state = g.state
            if g.state == PLAY:  # a new game or a new wave: from a black screen
                return self.repaint()
        things, cells = set(g.things()), g.cells
        dead, born = s["cells"] - cells.keys(), cells.keys() - s["cells"]  # (dead: shot, or peeled off; born: a diver back in its place)
        boxes = [(x, y) + SIZE[name] for name, x, y in s["things"] - things] + [cell_at(c) + (7, 5) for c in dead]
        put = (things - s["things"]) | {(KINDS[cells[c]][0],) + cell_at(c) for c in born}
        if boxes:
            self.win.poly_fill_rectangle(self.gc(0), boxes)
            for x, y, w, h in boxes:
                if y < FY + ROWS * CELL_H:  # the places of the formation a box reaches into
                    for c in range((x - FX) // CELL_W, (x + w - 1 - FX) // CELL_W + 1):
                        for r in range((y - FY) // CELL_H, (y + h - 1 - FY) // CELL_H + 1):
                            if (c, r) in cells:
                                put.add((KINDS[cells[c, r]][0],) + cell_at((c, r)))
            for t in things & s["things"]:  # ponytail: what else has stayed where it was (the ship, a pop), each tried against every box: a handful of both; a grid if there are ever hundreds
                tw, th = SIZE[t[0]]
                if any(t[1] < x + w and x < t[1] + tw and t[2] < y + h and y < t[2] + th for x, y, w, h in boxes):
                    put.add(t)
        by = {}  # colour -> rectangles: one request a colour
        # ponytail: nothing is in front of anything: two shapes that overlap both show, in whichever colour came last
        for name, x, y in put:
            for colour, dx, dy, w, h in SHAPES[name]:
                by.setdefault(colour, []).append((x + dx, y + dy, w, h))
        for colour, rects in by.items():
            self.win.poly_fill_rectangle(self.gc(colour), rects)
        s["things"], s["cells"] = things, set(cells) if dead or born else s["cells"]
        if g.score != s["score"]:
            s["score"] = g.score
            self.win.image_text(self.gc(WHITE), 17, 10, str(g.score % 1000000))
        if g.lives != s["lives"]:  # the ships left, small, in the top right corner
            s["lives"] = g.lives
            self.win.fill_rectangle(self.gc(0), W - 7 * LIVES, 4, 7 * LIVES, 3)
            if g.lives:
                self.win.poly_fill_rectangle(self.gc(SHIP), [r for x in range(W - 7 * g.lives, W, 7) for r in ((x + 2, 4, 1, 1), (x, 5, 5, 2))])
        words = g.words()
        if words != s["words"] or any(words) and (boxes or put):  # (the words are letters on black boxes: put last, and again when anything was drawn, they stay whole and on top)
            s["words"] = words
            for n, text in enumerate(words):
                if text:
                    self.win.image_text(self.gc(WHITE if n else {READY: YELLOW, CLEARED: GREEN}.get(g.state, RED)), (W - 5 * len(text)) // 2, WORDS[0] + 8 + 12 * n, text)

    def repaint(self):  # all of the window
        self.win.clear_area()
        self.shown = self.nothing()
        self.draw()

    # -- what is done --
    def keys_to_us(self, now):
        """The keys, asked for when the window first shows and when they have gone elsewhere, as Bricks does: twice a second at the most."""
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
                g.press()
            elif e.detail in (4, 5):
                g.nudge(WHEEL if e.detail == 5 else -WHEEL)
        elif e.type == X.KeyPress:
            does = self.keys.get(self.d.keycode_to_keysym(e.detail, 0))
            if does == "leave":
                self.alive = False
            elif does == "press":
                g.press()
        elif e.type == X.Expose:
            if e.count == 0:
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
                dt, last, due = min(now - last, 0.05), now, max(due + FRAME, now)  # (a frame that came late is not made up for: nothing leaps)
                g.step(dt)
                while g.events:  # (one a frame at the most: Game.click)
                    click(CLICKS[g.events.pop(0)])
                self.draw()
                if self.timed:
                    c, t = self.clock, time.monotonic()
                    if c[1] == 0:
                        c[0] = now
                    c[1:] = c[1] + 1, c[2] + t - now, max(c[3], t - now)
                    if t - c[0] >= 1.0:
                        print(f"{c[1] / (t - c[0]):5.1f} frames/s  {1e3 * c[2] / c[1]:5.2f} ms a frame  the longest {1e3 * c[3]:5.2f} ms  {g.state}  wave {g.wave}  attackers {len(g.cells)}  divers {len(g.divers)}  score {g.score}  lives {g.lives}",
                              file=sys.stderr, flush=True)
                        self.clock = [0.0, 0, 0.0, 0.0]
            d.flush()
            if self.alive and not d.pending_events():  # asleep until X says something or the next frame is due; before the first touch and with the game over, nothing moving, a second at a time
                resting = (g.state == READY or g.state == OVER and g.since > WAIT + 1) and not g.pops and g.ship == g.goal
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
    rng, felt, worst = random.Random(5), [], [0]  # (felt: (when, click) as they came; worst: the most pixels lit in a frame)

    def run(g, seconds, until=lambda g: False, dt=FRAME):  # stepped that long, or until something is so -> whether it came to be
        for _ in range(int(seconds / dt)):
            g.step(dt)
            felt.extend((g.clock, kind) for kind in g.events)
            del g.events[:]
            things = g.things()
            assert len(g.shots) <= SHOTS and len(g.bombs) <= BOMBS and len(g.pops) <= POPS and len(g.divers) <= DIVERS_MOST  # the caps the light is added up with
            assert all(0 <= x <= W - SIZE[name][0] and y >= TOP for name, x, y in things), things  # nothing over the sides, nothing in the top row
            worst[0] = max(worst[0], sum(LIT[name] for name, _, _ in things) + sum(LIT[KINDS[m][0]] for m in g.cells.values()) + 6 * 35 + LIVES * 11 + 35 * sum(map(len, g.words())))
            if until(g):
                return True
        return False

    def game(cell=None, ship=W / 2):  # a wave begun, the ship there, nobody diving by itself; with a place given, the attacker there dives -> the game, the diver
        g = Game(rng)
        g.press()
        g.ship, g.goal, g.dive_in = ship, ship, 1e9
        del felt[:]
        return g, (g.peel(cell) or g.divers[0] if cell else None)

    # the formations fit the places and the screen, the shapes are the sizes the game reckons with, the clicks are ones Hubba plays; the light: every place full is under 15 %
    assert all(len(lay) == ROWS and all(len(line) == COLS and set(line) <= set(KINDS) | {"."} for line in lay) for lay in WAVES)
    assert SIZE["ship"] == (SHIP_W, SHIP_H) and {SIZE[k[0]] for k in KINDS.values()} | {SIZE["pop"]} == {(7, 5)} and SIZE["shot"] == (1, SHOT_H) and SIZE["bomb"] == (1, BOMB_H)
    assert FX + (COLS - 1) * CELL_W + 7 == W - FX and TOP + 5 <= FY and FY + ROWS * CELL_H < BOMB_Y < WORDS[0] and WORDS[1] < SHIP_Y and SHIP_Y + SHIP_H < H
    assert set(CLICKS) == {"shot", "hit", "wave"} and all(p == "tap" or len(p.split()) <= 6 and all(1 <= int(n) <= 60 for n in p.split()) for p in CLICKS.values())
    assert LIT == {"ship": 26, "dart": 14, "kite": 14, "ring": 17, "pop": 10, "shot": 4, "bomb": 3} and LIT_MOST == 36 * 17 + 26 + 12 + 12 + 60 + 210 + 33 + 700 == 1665 and LIT_MOST <= 0.15 * W * H
    most = max(sum(LIT[KINDS[m][0]] for m in "".join(lay) if m != ".") for lay in WAVES)
    assert max(len("".join(lay).replace(".", "")) for lay in WAVES) == 24 and most == 342 and LIT_MOST - 36 * 17 + most == 1395  # (and with the formations as they are: 6.5 %)

    # before the first touch nothing moves but the ship; then a wave: a shot goes up by itself, hits the attacker over the ship and scores. Not felt: only divers are
    g = Game(rng)
    assert (g.state, g.lives, g.score, g.wave, len(g.cells)) == (READY, 3, 0, 1, 15) and g.words() == ("SWARM", "TAP TO PLAY")
    g.point(cell_at((4, 3))[0] + 3 - SLACK), run(g, 1.0)
    assert g.state == READY and not g.shots and not g.divers and g.things() == [("ship", 63, SHIP_Y)]
    g.press()
    assert g.state == PLAY and g.words() == ("", "") and run(g, FIRE_EVERY + 0.05, until=lambda g: g.shots) and g.shots[0][0] == 67
    g.dive_in = 1e9
    assert run(g, 2, until=lambda g: (4, 3) not in g.cells) and g.score == 30 and len(g.cells) == 14 and g.pops == [[64, 47, POP]] and not felt
    g.fire_in, g.shots, g.cells[4, 1] = 1e9, [[67, 100.0], [59, 100.0], [75, 100.0]], "K"  # frames a fifth of a second long, 26 rows a move: the shot still meets the next one up, it does not step over; two columns beside it is a miss
    run(g, 1, dt=0.2)
    assert (4, 1) not in g.cells and g.score == 50 and len(g.cells) == 14 and not g.shots

    # a diver shot: twice its kind's score, and felt
    g, d = game((4, 3))
    d.aim, g.ship, g.goal = d.x, d.x + 3.5, d.x + 3.5  # (straight down, the ship under it)
    assert run(g, 3, until=lambda g: not g.divers) and g.score == 60 and g.lives == 3 and (4, 3) not in g.cells and [k for _, k in felt] == ["shot"]

    # the runs. A kite's eight touches the ship's row where the ship was and returns to its place; a dart and a ring go out by the bottom and come back in at the top
    for cell, mark in (((1, 2), "K"), ((2, 2), "D"), ((4, 3), "R")):
        g, d = game(cell, 20.0)
        g.ship, g.goal, g.fire_in, was = 125.0, 125.0, 1e9, []  # (the ship gets out of the way: nobody is hit)
        assert d.kind == mark and d.aim == 16.5 and run(g, 12, until=lambda g: was.append((d.y, d.x)) or cell in g.cells) and not g.divers and g.lives == 3
        low = max(was)
        if mark == "K":
            assert SHIP_Y - 0.2 < low[0] <= SHIP_Y and abs(low[1] - d.aim) < 2 and len(was) == round(EIGHT_T / FRAME)
        else:
            after = was[was.index(low) + 1:]
            assert low[0] >= H and after[0][0] < FY and all(x == cell_at(cell)[0] for _, x in after) and after == sorted(after)
            assert any(abs(y - SHIP_Y) < 2 and abs(x - d.aim) < (14 if mark == "D" else 1) for y, x in was)  # (through the ship's row at its aim: a dart within its weave)
        assert all(abs(b[0] - a[0]) < 3 and abs(b[1] - a[1]) < 3 for a, b in zip(was, was[1:]) if b[0] > a[0] - 50), mark  # a curve without leaps (but the one from the bottom to the top)

    # a diver drops its bomb at BOMB_Y, from under its middle; with BOMBS of them in the air it drops none
    g, d = game((2, 2), 125.0)
    g.bombing, g.bombs = 1.0, [[130, 20.0 + n] for n in range(BOMBS - 1)]
    assert run(g, 1, until=lambda g: d.dropped) and len(g.bombs) == BOMBS and g.bombs[-1][0] == round(d.x) + 3 and BOMB_Y + 5 <= g.bombs[-1][1] < BOMB_Y + 9
    g.peel((6, 2))
    g.pops = [[9 * n, 70, 1.0] for n in range(POPS + 4)]  # (and of the pops only the newest POPS stay)
    assert run(g, 1, until=lambda g: g.divers[-1].dropped) and len(g.bombs) == BOMBS and [p[0] for p in g.pops] == [9 * n for n in range(4, POPS + 4)]

    # the ship: a bomb takes it, and it is felt; the next comes after RESPAWN and cannot be hit while it blinks; a diver takes one too; after three the game is over
    g, _ = game(ship=5.0)  # (beside the formation: its shots meet nobody)
    def bombed(g):
        g.bombs.append([int(g.ship), SHIP_Y - 6.0])
        run(g, 0.2)
        return g.lives
    assert bombed(g) == 2 and g.state == PLAY and g.away > 0 and [k for _, k in felt] == ["hit"] and not g.bombs and [t[0] for t in g.things()] == ["pop"]
    run(g, RESPAWN - 0.25)
    assert g.away > 0 and not g.shots  # (no ship: nothing is fired)
    run(g, 0.2)
    assert g.away <= 0 and g.shield > 0 and bombed(g) == 2  # shielded
    seen = [any(t[0] == "ship" for t in g.things()) for _ in range(70) if not run(g, FRAME)]
    assert True in seen[:10] and False in seen[:10] and seen[-5:] == [True] * 5 and g.shield == 0  # it blinked, and stays
    assert bombed(g) == 1 and not run(g, RESPAWN + SHIELD + 0.1) and g.lives == 1
    g.fire_in = 1e9
    g.peel((4, 3))  # a ring, and the ship stays where it is: it comes down on it
    assert run(g, 4, until=lambda g: g.state == OVER) and g.lives == 0 and not g.divers and [k for _, k in felt] == ["hit"] * 3 and g.words() == ("GAME OVER", "")
    g.press()
    assert g.state == OVER and not any(t[0] == "ship" for t in g.things())  # (too soon: the touch that was playing)
    run(g, WAIT + 0.1)
    assert g.state == OVER and g.words() == ("GAME OVER", "TAP TO PLAY") and not g.pops
    g.press()
    assert (g.state, g.lives, g.score, g.wave, len(g.cells)) == (PLAY, 3, 0, 1, 15)

    # a wave ends when the last attacker goes, and it is felt; the next is another formation, and harder; however far it goes, no harder than the ceilings
    g, _ = game(ship=cell_at((4, 3))[0] + 3.5)
    g.cells = {(4, 3): "R"}
    assert run(g, 3, until=lambda g: g.state == CLEARED) and [k for _, k in felt] == ["wave"] and g.words() == ("WAVE 2", "") and not g.shots
    was = g.pace, g.every, g.most, g.bombing
    g.press()
    assert g.state == CLEARED and was == (1.0, DIVE_EVERY, DIVERS, BOMBING)  # (a touch between two waves is nothing)
    assert run(g, CLEAR_SHOW + 0.1, until=lambda g: g.state == PLAY) and g.wave == 2 and len(g.cells) == 20 and g.score == 30 and g.lives == 3
    assert g.pace == FASTER > was[0] and g.every == DIVE_EVERY * SOONER < was[1] and g.bombing > was[3] and g.most == was[2]
    g.next_wave()
    assert g.most == DIVERS + 1 and g.pace > FASTER and g.every < DIVE_EVERY * SOONER and len(g.cells) == 18
    g.wave = 40
    g.next_wave()
    assert (g.pace, g.every, g.most, g.bombing) == (FASTEST, DIVE_LEAST, DIVERS_MOST, 1.0) and g.cells  # (the formations come round again)

    # the ship and the pointer, as Bricks' paddle: SLACK behind a pointer that moves, the wheel all of its step, both ends reached and not passed
    g = Game(rng)
    g.point(60), run(g, 0.5), g.nudge(-WHEEL), run(g, 0.5)
    ends = [g.ship] + [(g.point(x), run(g, 0.5)) and (g.ship, g.things()) for x in (-50, 500)]
    assert ends == [63.0 - WHEEL, (SHIP_W / 2, [("ship", 0, SHIP_Y)]), (W - SHIP_W / 2, [("ship", W - SHIP_W, SHIP_Y)])], ends

    # the clicks: never two within CLICK_GAP. Inside it a diver shot is dropped, the hit and the wave's end wait, the hit first. The file: added to, never written over; no folder is no error
    g, _ = game()
    g.click("shot"), g.click("shot"), g.click("wave"), g.click("hit"), g.click("wave")
    assert g.events.pop() == "shot" and not g.events and g.owed == "hit"
    at = g.clock
    run(g, CLICK_GAP + 0.05)
    assert [k for _, k in felt] == ["hit"] and CLICK_GAP <= felt[0][0] - at < CLICK_GAP + FRAME + 1e-9 and g.owed is None
    run(g, 3, until=lambda g: g.click("shot") or g.click("hit") or g.click("wave"))  # all three asked for in every frame: still under eight a second
    times = [t for t, _ in felt]
    assert len(times) == 22 and all(b - a >= CLICK_GAP - 1e-9 for a, b in zip(times, times[1:])) and all(b - a > 1 for a, b in zip(times, times[8:]))
    say = os.path.join(os.environ.get("TMPDIR", "/tmp"), "swarm-check-%d" % os.getpid())
    try:
        open(say, "w").write("level=5\n")
        click(CLICKS["shot"], say), click(CLICKS["hit"], say), click("tap", "/no/such/folder/say")
        assert open(say).read() == "level=5\nclick tap\nclick 50 40 50\n"
    finally:
        os.remove(say)

    # 400 seconds played by a pointer that sweeps and trembles, and touches when a game is over: what holds in every frame (run() looks), the clicks, the light
    g = Game(rng)
    del felt[:]
    def played(g):
        if g.state in (READY, OVER) and g.since > 1:
            g.press()
        g.point(W / 2 + 62 * math.sin(g.clock * 0.9) + rng.uniform(-4, 4))
    run(g, 400, until=played)
    times = [t for t, _ in felt]
    assert all(b - a >= CLICK_GAP - 1e-9 for a, b in zip(times, times[1:])) and all(b - a > 1 for a, b in zip(times, times[8:]))  # never nine in a second
    assert {k for _, k in felt} == set(CLICKS) and len(felt) > 40 and g.clock > 399, (len(felt), g.clock)  # (divers were shot, ships lost and waves ended in it)
    assert 1000 < worst[0] <= LIT_MOST - 36 * 17 + most <= LIT_MOST <= 0.15 * W * H  # no frame of all this had more lit than the fullest formation allows
    print("swarm.py: all of it passed (the worst frame: %d pixels lit, %.1f %% of the screen, with every place full; %d, %.1f %%, with the formations as they are)"
          % (LIT_MOST, 100 * LIT_MOST / (W * H), LIT_MOST - 36 * 17 + most, 100 * (LIT_MOST - 36 * 17 + most) / (W * H)))


if __name__ == "__main__":
    check() if "--check" in sys.argv else main()
