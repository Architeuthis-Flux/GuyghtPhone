#!/usr/bin/env python3
"""Bricks: a brick-breaker that takes the whole 135 x 160 screen (README.md: the apps).

Rows of rainbow bricks at the top, a paddle near the bottom, a ball. Three balls; the score
and the balls left are in the top row; each level cleared brings another layout and a ball
a little faster.

    the pointer     the paddle is under it: hovering is enough, nothing is pressed. It follows
                    through SLACK pixels of play, so a pointer that trembles moves nothing.
                    With two players it is player one's paddle, the bottom one, and no other
    the wheel       (the drum) the paddle a few pixels a click. With two players it is player
                    two's paddle, the top one, DRUM pixels a click, and not player one's.
                    Before a game's first ball has gone, and once the game is over, it moves
                    no paddle: it says how many play (below)
    left, right     the paddle, player one's, for as long as the key is down (F1 and F2 the
                    same: the A and B buttons, tapped)
    a touch, Return, space, up
                    launches the ball; after the last ball is lost, a new game
    Escape, q       leave (and deskd.py's arrow in the top left corner cuts the app off)

The ball waits on the paddle, and goes by itself after AUTO seconds: nobody has to find out
that a touch launches it. Where it meets the paddle says how it leaves: straight up from the
middle, as far as 60 degrees to the side from an end. It never flies flatter than 17 degrees
(MIN_RISE), so it cannot go to and fro between the walls for ever. Its speed is the level's
and nothing else changes it.

Two players (Kevin, 2026-12-26: "make bricks optionally 2 player (one with wand and the other
with the drum"): the same field, one against the other, with one ball. Player one keeps the
bottom paddle and the pointer. Player two has a paddle at the top, as far under the top row
as the other is over the bottom, and the drum: DRUM pixels a click, which the paddle takes
DRUM_TAU seconds over two thirds of (its glide: a turn's clicks run into one move). The
bricks are an hourglass lying on its side, half way between the two paddles (HOURGLASS:
five layers at the walls, three further in, ONE in the middle of the field), and the top is
no wall. A ball past a paddle costs that player a ball and gives the other GOAL. THE DRUM'S
PLAYER SERVES EVERY BALL. Both are Kevin's, 2026-12-28, after playing it: "right now whoever
starts basically wins, the drum is harder so maybe we make the default mode that the drum
always starts, the bricks aren't just a line in th middle but more of an hourglass with
only 1 layer in the center". (Until then: three whole rows across, and who lost the ball
served the next, player one the first. Whoever served had the wall to themselves until
there was a hole in it; now the first ball up the middle makes the hole.) A brick is 1, to the one whose
paddle the ball last left. The game is over when either has no ball left, and the words say
which hand won: "WAND WINS" or "DRUM WINS". In the top row player one's score and balls are
on the left in that paddle's colour, player two's on the right in the other's.
How many play is said with the drum, where no paddle needs it: before a game's first ball
has gone (the game is laid again at once) and once the game is over (the next game is so).
A click the way that takes a paddle right is the next of the games, a click the other way the
one before, and no further than the first or the last: "1P", "2P", "VS", "CPU" (MODES). The
top row's middle shows which, for as long as the drum can change it. BRICKS_PLAYERS=2
starts with two; BRICKS_MODE=VS or CPU with one of the two below.

The rally (Kevin, 2026-12-28: "we need options for bricks that makes it into pong"): the
field for two with NO BRICKS in it, a ball and two paddles and nothing else. "VS" is the
wand against the drum, as "2P" is. "CPU" is the wand against a paddle that plays by itself
(the drum is then player one's too, as with one player): it goes toward where the ball is
while the ball comes, CPU_SPEED pixels a second at the most, which is less than a fast ball
goes sideways, and it means to meet the ball a little off its middle, another way each
time, so its returns differ. A ball past a paddle is a point to the other and no ball is
counted: the game is to RALLY_TO points, and the top row has the two scores and no dots.
The one who lost the point serves. So that a rally ends, the ball is RALLY_FASTER times
faster at every paddle it leaves, up to FASTEST times; the next serve begins slow again.
The words: "WAND WINS" or "DRUM WINS"; against the paddle that plays by itself, "YOU WIN"
or "CPU WINS".

The clicker (Kevin, 2026-12-26, of the games: "make sure there's haptics when they bounce
and stuff"): a click when the ball leaves a paddle, another when a ball is lost, a pattern
when a level is cleared (CLICKS). None for a brick: that would be a buzz. Never two within
CLICK_GAP. The Game says them (`events`) and the app plays them, each a line added to
Hubba's `say` file ($HUBBA_RUN/say); with no such file or folder, nothing.

The screen is LEDs and the panel's supply cannot take a mostly lit one: everything is small
and on black. If every one of the 63 places had a brick (no layout has more than 40), that
with the paddle, the ball, the sparks, the top row and the words would be LIT_MOST pixels,
20 % of the screen; with the layouts as they are it is 15 % at the most (check() adds it up).
With two players it is less: 27 places for a brick, and two paddles, two scores of four
digits and twice the balls left make LIT_TWO pixels, 13 %. The two letters that say how many
play are counted in LIT_TWO and are not in LIT_MOST's way: they show only while the words do
not, or the paddle and the ball do not.

Only what changed is drawn: the ball and the paddle where they were and where they are, a
brick when it goes. Measured on the board, 2026-12-13, on a second X screen, the board busy
with other work (load 5 on its four cores): 50 frames a second held; a frame is 0.8 to 1.3 ms
while the ball flies (3 ms at the longest), 0.15 ms while it waits, 5 to 6 ms with the
fireworks' sparks (19 at the longest); twice a second, and nothing drawn, once the game is over.

    python3 bricks.py            the game
    python3 bricks.py --time     the same, and a line a second to stderr: frames, ms a frame
    python3 bricks.py --check    the pure parts, without an X server
BRICKS_ROWS=1 keeps only so many rows of every layout: for trying how a level ends.

Two players and the clicks were written on the Mac, 2026-12-26, and tried there only: by
check(), and the app's drawing against a made-up Xlib that keeps the picture (no error, the
light under the sums, the picture drawn bit by bit the same as a repaint's, one player's
game and picture the same as before in every frame but for the two letters, with the drum
left alone where it now says how many play). Not on an X server, not on the board, not with
a drum in a hand, no click felt, nobody has played it. DRUM, DRUM_TAU and CLICKS are guesses
to be tuned there.
One player's game is as it was but for this: before a game's first ball has gone and once it
is over, the drum no longer moves the paddle, and the two letters show.
ponytail: at the start the drum has only the AUTO seconds until the ball goes by itself to
say two players (after that: at the next game over). A screen that waits to be told, if
that is too short to find.
ponytail: one ball for the two. A ball each, if the drum's serve and the hourglass's thin
middle (the docstring's "Two players") still leave it unfair.
ponytail: a click of the drum is DRUM pixels however fast it is turned. If a step fine
enough to aim with is too slow to cross the screen: clicks that come fast worth more.
ponytail: deskd.py gives the pointer to the hand that moved last: a click of the drum holds
the wand's moves back until the wand has gone 8 pixels (its TAKE_PX) from where it was, and
its touches with them. With both playing at once player one's paddle may stick and jump, and
nothing in this file can help it: deskd.py would have to leave the pointer with the wand
over a window that asks for that (a property, as _HUBBA_NO_DWELL is).
"""
import math, os, random, select, sys, time

W, H = 135, 160
TOP = 14  # the field's top. Above it: deskd.py's arrow in the corner, the score, the balls left
COLS, ROWS = 9, 7  # the places a brick can be
CELL_W, CELL_H, BRICK_W, BRICK_H, BRICKS_TOP = 15, 6, 13, 4, 22  # a place; the brick in it (a dark pixel all round); the first row's top
PADDLE_W, PADDLE_H, PADDLE_Y = 24, 3, 145  # (its top: a dozen rows from the bottom, so a ball that is missed is seen to go)
R = 1.5  # half the ball, which is 3 x 3
CATCH = 1.0  # pixels beyond the paddle's ends that still catch the ball: forgiving
MAX_ANGLE = math.radians(60)  # how far from straight up the ball leaves the paddle's very end
MIN_RISE = 0.3  # the least share of the ball's speed that is up or down
SPEED, FASTER, FASTEST = 70.0, 1.08, 1.8  # pixels a second at level 1; so much more each level; never more than so many times it
LIVES = 3
AUTO = 3.0  # seconds the ball waits on the paddle before it goes by itself (0: it waits for ever)
SLACK = 3.0  # pixels the pointer may move before the paddle does: the probe's place trembles by 1 to 4
TAU = 0.03  # seconds the paddle takes over two thirds of a move: its steps softened
WAIT = 0.8  # seconds after the last ball before a touch is a new game: the touch that was playing is not it
CLEAR_SHOW = 2.0  # seconds of fireworks before the next level
WHEEL, KEY_STEP, KEY_SPEED = 6, 6, 110.0  # pixels a click of the wheel; at once for a key; a second while it is held
FRAME = 1 / 50
SPARKS = 80  # the most sparks at once
COLOURS = [0xFF2020, 0xFF9010, 0xFFE020, 0x30E040, 0x20D0FF, 0x3070FF, 0xE040FF]  # a row's bricks, from the top
WHITE, PADDLE = 0xFFFFFF, 0x20D0FF
WORDS = (84, 108)  # the rows "GAME OVER" and "TAP TO PLAY" stand in
LIT_MOST = COLS * ROWS * BRICK_W * BRICK_H + PADDLE_W * PADDLE_H + 9 + SPARKS + 6 * 35 + LIVES * 9 + (9 + 11) * 35  # bricks, paddle, ball, sparks, six digits, the balls left, the words (a letter is 5 x 7)
# Two players (the docstring says how it goes):
PADDLE2_Y, VS_ROWS, VS_TOP = 26, 5, 73  # player two's paddle (its top; its underside is its face: player one's turned over in the field); the hourglass's rows; the first one's top (it is 44 rows from either face)
HOURGLASS = ["##.....##", "####.####", "#########", "####.####", "##.....##"]  # the bricks between two players: the same turned over and the same mirrored, five layers at the walls and one in the middle
DRUM, DRUM_TAU = 8, 0.06  # pixels a click of the drum moves player two's paddle; seconds the paddle takes over two thirds of them. (Guessed: at level 1 a ball crosses at some 60 pixels a second at the most, which is 8 clicks a second; at the fastest level nearly twice that)
GOAL = 10  # what a ball past the other's paddle scores (a brick is 1)
# The games the drum steps through before a game's first ball (Game.drum), by what the top row's middle says of each.
# The last two are the rally: the field for two with no brick in it (the docstring: "The rally").
MODES = ("1P", "2P", "VS", "CPU")
RALLY_TO = 7  # points a rally game is to
RALLY_FASTER = 1.04  # the ball so much faster at every paddle it leaves in a rally (to FASTEST times at the most: fifteen paddles)
CPU_SPEED = 0.8 * SPEED  # pixels a second the paddle that plays by itself goes at the most. A ball off a paddle's end goes 0.87 of its speed sideways: at the serve's speed that is just out of reach, and a rally only gets faster
CPU_SERVES = 1.0  # seconds it waits before it serves
PADDLE2 = 0xE040FF  # player two's colour (the band's rows are red, orange and yellow: neither paddle's)
WORDS2 = (104, 128)  # the words' rows with two players: under the band
LIT_TWO = sum(line.count("#") for line in HOURGLASS) * BRICK_W * BRICK_H + 2 * PADDLE_W * PADDLE_H + 9 + SPARKS + 2 * 4 * 35 + 2 * LIVES * 9 + (9 + 11) * 35 + 2 * 35  # the band's bricks, two paddles, ball, sparks, twice four digits, twice the balls left, the words, the two letters that say how many play
# The clicker: what follows "click" in a line of Hubba's `say` file (../click.h: milliseconds in, out, in). Guessed, not felt.
# The paddle's is the wand's tap as numbers: by its name Hubba plays no tap within 120 ms of another click, and the drum clicks at every step.
CLICKS = {"paddle": "12", "lost": "40 40 40", "cleared": "15 30 15 30 15"}
CLICK_GAP = 1 / 8  # seconds between two of them at the least
SAY = os.environ.get("HUBBA_RUN", "/run/hubba") + "/say"

LAYOUTS = [["#########"] * 4,
           ["#.#.#.#.#", ".#.#.#.#."] * 3,
           [".##...##.", "####.####", "#########", ".#######.", "..#####..", "...###...", "....#...."],  # a heart
           ["#########", "#.......#", "#.#####.#", "#.#...#.#", "#.#####.#", "#.......#", "#########"],
           ["....#....", "...###...", "..#####..", ".#######.", "#########"]]
READY, PLAY, CLEARED, OVER = "ready", "play", "cleared", "over"  # the ball waits on the paddle; flies; the level is cleared; no ball is left


def tint(brick, two):  # a brick's colour: its row's; in the hourglass by how far its row is from the middle one, so the two ends are alike and no row is a paddle's colour
    return COLOURS[VS_ROWS // 2 - abs(brick[1] - VS_ROWS // 2) if two else brick[1]]


def brick_box(brick, top=BRICKS_TOP):  # -> x, y of a brick's top left (top: the first row's, which with two players is the band's)
    return brick[0] * CELL_W + 1, top + brick[1] * CELL_H


def click(pattern, say=SAY):
    """The clicker plays a pattern (deskd.py's click): a line added to Hubba's `say` file, never written over it,
    so that a line waiting there is not lost. No such file or folder (the Mac, a test): no click, and no error."""
    try:
        with open(say, "a") as f:
            f.write("click " + pattern + "\n")
    except OSError:
        pass


class Game:
    """The game, with no X in it: step(dt) moves it on, and the bricks, the ball (x, y: its middle), the paddle
    (its middle), the score, the lives and the state are there to be drawn. With two players: paddle2, score2 and
    lives2 are player two's. `events` is what the clicker is to say ("paddle", "lost", "cleared"), for whoever
    steps the game to play and empty."""

    def __init__(self, rng=random, rows=ROWS, players=1, mode=None):
        self.rng, self.rows = rng, rows
        self.paddle = self.goal = W / 2  # the paddle's middle, and where it is going
        self.paddle2 = self.goal2 = W / 2  # player two's
        self.want = mode or players  # the game the next one is to be, from 1: MODES[want - 1] is its name (the top row shows it while the drum can change it). 1 and 2 are how many play
        self.events, self.clock, self.felt = [], 0.0, -CLICK_GAP  # for the clicker; seconds this game has been stepped; when the last was said
        self.new_game()

    def new_game(self):
        self.mode = self.want  # the game this one is
        self.players = 1 if self.mode == 1 else 2  # how many paddles
        self.bare, self.cpu = self.mode >= 3, self.mode == 4  # a rally: no bricks, points and no balls counted; player two's paddle plays by itself
        self.aim = 0.0  # how far off its middle that paddle means to meet the ball
        self.score, self.lives, self.level = 0, LIVES, 0
        self.score2, self.lives2 = 0, LIVES
        self.server = self.last = 2 if self.players == 2 and not self.cpu else 1  # whose paddle the ball waits on; whose it last left. Two people: the drum's player serves, this ball and every one (the docstring)
        self.fresh = True  # no ball of this game has gone yet
        self.next_level()

    def next_level(self):
        self.level += 1
        two = self.players == 2
        self.top = VS_TOP if two else BRICKS_TOP  # the first row's top
        layout = [] if self.bare else HOURGLASS[:self.rows] if two else LAYOUTS[(self.level - 1) % len(LAYOUTS)][:self.rows]
        self.bricks = {(c, r) for r, line in enumerate(layout) for c, mark in enumerate(line) if mark == "#"}
        self.speed = SPEED * min(FASTER ** (self.level - 1), FASTEST)
        self.serve()

    def serve(self):  # the ball on the paddle, waiting (player two's, if that is who lost the last one: under it)
        self.state, self.since = READY, 0.0  # (since: seconds in this state)
        if self.bare:
            self.speed = SPEED  # (a rally's ball got faster at every paddle: the serve is slow again)
        self.x, self.y, self.vx, self.vy = self.paddle, PADDLE_Y - R, 0.0, 0.0
        if self.server == 2:
            self.x, self.y = self.paddle2, PADDLE2_Y + PADDLE_H + R

    def launch(self):  # up, as far as 26 degrees to either side (down, from player two's paddle)
        a = self.rng.uniform(-0.45, 0.45)
        self.vx, self.vy = self.speed * math.sin(a), -self.speed * math.cos(a)
        if self.server == 2:
            self.vy = -self.vy
        self.state, self.since = PLAY, 0.0
        self.fresh, self.last = False, self.server

    def press(self):  # a touch, OK, the space bar
        if self.state == READY:
            self.launch()
        elif self.state == OVER and self.since >= WAIT:
            self.new_game()

    def point(self, x):
        """The pointer is at x. The paddle follows it as if on a short string: it goes only when the
        pointer is more than SLACK from where it is going, so a pointer that trembles moves nothing,
        and one that moves is followed at once, SLACK behind."""
        self.goal = min(max(self.goal, x - SLACK), x + SLACK)

    def nudge(self, dx):  # the wheel and the keys: by so much, with no slack
        self.goal += dx

    def drum(self, way):
        """A click of the drum: way is 1 (the way that takes a paddle right) or -1.
        Where no paddle needs it, it says which game is played (Kevin, 2026-12-26: "make bricks optionally 2 player
        (one with wand and the other with the drum"; 2026-12-28, the rally: MODES): 1 the next of them, -1 the one
        before, and no further than the first or the last. That is before a game's first ball has gone, where
        the game is laid again at once for so many, and once the game is over and WAIT has passed (the drum that
        was playing is not it), where the next game is for so many.
        Otherwise with two players it moves player two's paddle DRUM pixels and nothing of player one's; with one,
        or against the paddle that plays by itself, it is the paddle, WHEEL pixels, as it ever was."""
        if self.fresh or (self.state == OVER and self.since >= WAIT):
            self.want = min(max(self.want + (1 if way > 0 else -1), 1), len(MODES))  # (the next game, or the one before: MODES)
            if self.fresh and self.want != self.mode:
                self.new_game()
        elif self.players == 2 and not self.cpu:
            self.goal2 += way * DRUM
        else:
            self.nudge(way * WHEEL)

    def feel(self, what):  # something for the clicker, unless the last was less than CLICK_GAP ago
        if self.clock - self.felt >= CLICK_GAP:
            self.events.append(what)
            self.felt = self.clock

    def step(self, dt):
        self.since += dt
        self.clock += dt
        self.goal = min(max(self.goal, PADDLE_W / 2), W - PADDLE_W / 2)
        gap = self.goal - self.paddle
        self.paddle = self.goal if abs(gap) < 0.05 else self.paddle + gap * (1 - math.exp(-dt / TAU))
        if self.cpu:  # the paddle that plays by itself: toward where the ball is while it comes, back to the middle while it goes; where it stands, with the ball on it to serve
            target = self.x + self.aim if self.state == PLAY and self.vy < 0 else self.goal2 if self.state == READY and self.server == 2 else W / 2
            self.goal2 += max(-CPU_SPEED * dt, min(CPU_SPEED * dt, target - self.goal2))
        if self.players == 2:  # player two's paddle the same way, with the drum's glide
            self.goal2 = min(max(self.goal2, PADDLE_W / 2), W - PADDLE_W / 2)
            gap = self.goal2 - self.paddle2
            self.paddle2 = self.goal2 if abs(gap) < 0.05 else self.paddle2 + gap * (1 - math.exp(-dt / DRUM_TAU))
        if self.state == READY:
            self.x = self.paddle2 if self.server == 2 else self.paddle
            if (AUTO and self.since >= AUTO) or (self.cpu and self.server == 2 and self.since >= CPU_SERVES):
                self.launch()
        elif self.state == PLAY:
            n = int(self.speed * dt) + 1  # in moves of a pixel at the most: a brick is 4 high, and the ball is not to step over one
            for _ in range(n):
                self.move(dt / n)
                if self.state != PLAY:
                    break
        elif self.state == CLEARED and self.since >= CLEAR_SHOW:
            self.next_level()

    def brick_at(self, x, y):  # the brick the ball overlaps with its middle there, or None
        if not self.top - R < y < self.top + ROWS * CELL_H + R:
            return None
        for r in {int(y - R - self.top) // CELL_H, int(y + R - self.top) // CELL_H}:
            for c in {int(x - R) // CELL_W, int(x + R) // CELL_W}:
                if (c, r) in self.bricks:
                    bx, by = brick_box((c, r), self.top)
                    if bx - R < x < bx + BRICK_W + R and by - R < y < by + BRICK_H + R:
                        return c, r
        return None

    def gain(self, who, points):
        if who == 2:
            self.score2 += points
        else:
            self.score += points

    def hit(self, brick):
        self.bricks.discard(brick)
        if self.players == 2:
            self.gain(self.last, 1)  # (to the one whose paddle the ball last left)
        else:
            self.score += ROWS - brick[1]  # (the higher rows are worth more)
        if not self.bricks:
            self.state, self.since = CLEARED, 0.0
            self.feel("cleared")

    def winner(self):  # of a game for two that is over: 1 or 2 (a rally's: by the points; else the one with a ball left)
        return (1 if self.score > self.score2 else 2) if self.bare else 1 if self.lives > 0 else 2

    def lost(self, who):
        """A ball has gone past a player's paddle: one fewer for that one. With two players the other scores GOAL,
        and the drum's player serves the next, as every ball. Over when anyone has none left. (A rally: below.)"""
        self.feel("lost")
        if self.bare:  # a rally: a point to the other, to RALLY_TO, and no ball counted
            self.gain(3 - who, 1)
            self.server = who if self.cpu else 2  # (against the paddle that plays by itself: who lost the point. Two people: the drum's player, always)
            if max(self.score, self.score2) < RALLY_TO:
                self.serve()
            else:
                self.state, self.since = OVER, 0.0
            return
        if who == 2:
            self.lives2 -= 1
        else:
            self.lives -= 1
        if self.players == 2:
            self.gain(3 - who, GOAL)
            self.server = 2  # (the drum's player serves every ball)
        if min(self.lives, self.lives2) > 0:
            self.serve()
        else:
            self.state, self.since = OVER, 0.0

    def move(self, dt):
        """The ball dt further: across first and then down, each on its own, so that what it meets says
        which way it turns: a wall or a brick's side turns it back across, a brick's top or
        underside turns it back up or down."""
        x, y = self.x + self.vx * dt, self.y
        if x < R:
            x, self.vx = R, abs(self.vx)
        elif x > W - R:
            x, self.vx = W - R, -abs(self.vx)
        else:
            brick = self.brick_at(x, y)
            if brick:
                self.hit(brick)
                x, self.vx = self.x, -self.vx
        y += self.vy * dt
        if y < TOP + R:
            y, self.vy = TOP + R, abs(self.vy)
        else:
            brick = self.brick_at(x, y)
            if brick:
                self.hit(brick)
                y, self.vy = self.y, -self.vy
        # the paddle: a ball coming down whose underside has just passed the paddle's top, over it or CATCH beside it
        if self.vy > 0 and self.y + R <= PADDLE_Y < y + R and abs(x - self.paddle) <= PADDLE_W / 2 + R + CATCH:
            if self.bare:  # a rally: faster at every paddle; and the paddle that plays by itself means to meet this one a little off its middle, another way each time
                self.speed, self.aim = min(self.speed * RALLY_FASTER, SPEED * FASTEST), self.rng.uniform(-0.8, 0.8) * PADDLE_W / 2
            a = MAX_ANGLE * max(-1.0, min(1.0, (x - self.paddle) / (PADDLE_W / 2 + R)))
            y, self.vx, self.vy = PADDLE_Y - R, self.speed * math.sin(a), -self.speed * math.cos(a)
            self.last = 1
            self.feel("paddle")
        # player two's paddle, the same turned over: a ball going up whose top has just passed the paddle's underside
        face = PADDLE2_Y + PADDLE_H
        if self.players == 2 and self.vy < 0 and self.y - R >= face > y - R and abs(x - self.paddle2) <= PADDLE_W / 2 + R + CATCH:
            if self.bare:
                self.speed = min(self.speed * RALLY_FASTER, SPEED * FASTEST)
            a = MAX_ANGLE * max(-1.0, min(1.0, (x - self.paddle2) / (PADDLE_W / 2 + R)))
            y, self.vx, self.vy = face + R, self.speed * math.sin(a), self.speed * math.cos(a)
            self.last = 2
            self.feel("paddle")
        if abs(self.vy) < MIN_RISE * self.speed:  # never flat: it would go to and fro for ever
            self.vy = math.copysign(MIN_RISE * self.speed, self.vy or -1.0)
            self.vx = math.copysign(math.sqrt(self.speed ** 2 - self.vy ** 2), self.vx)
        self.x, self.y = x, y
        if self.state == PLAY:
            if y - R >= H:  # past the bottom: a ball lost
                self.lost(1)
            elif self.players == 2 and y <= TOP + R:  # with two players the top is no wall: at the field's top the ball is player two's, lost (it is never drawn into the top row)
                self.lost(2)


# ---- the app ----
class App:
    def __init__(self, timed=False):
        self.d = d = display.Display()
        screen = d.screen()
        # As Paint's and Testolomew's windows: no window manager's, the whole screen, raised once. deskd.py takes such a
        # window for an app that has the screen and puts its arrow in the corner. The pointer is heard wherever it is.
        self.win = win = screen.root.create_window(0, 0, W, H, 0, screen.root_depth, X.InputOutput, X.CopyFromParent, background_pixel=0, override_redirect=True,
                                                   event_mask=X.ExposureMask | X.KeyPressMask | X.KeyReleaseMask | X.ButtonPressMask | X.PointerMotionMask | X.FocusChangeMask)
        win.set_wm_name("Bricks")
        win.set_wm_class("bricks", "Bricks")
        win.change_property(d.intern_atom("_HUBBA_NO_DWELL"), Xatom.CARDINAL, 32, [1])  # the paddle held still under the ball is not a click
        nothing = win.create_pixmap(1, 1, 1)  # the pointer's arrow is not shown over the game (Kevin, 2026-12-28: "hide the mouse pointer when we use the trackball for pong"): the paddle is where the pointer is: the arrow over it says nothing more, and with the trackball (no light of the wand's to take its place) it sat on the paddle. A cursor with nothing in it, as 3 Body's
        nothing.fill_rectangle(nothing.create_gc(foreground=0), 0, 0, 1, 1)
        win.change_attributes(cursor=nothing.create_cursor(nothing, (0, 0, 0), (0, 0, 0), 0, 0))
        win.change_property(d.intern_atom("_HUBBA_BOTH_HANDS"), Xatom.CARDINAL, 32, [1])  # the drum does not take the pointer from the wand here (deskd.py): with two players each has a paddle, and with one the wheel only nudges
        self.font, self.gcs = d.open_font("5x7"), {}  # (a gc for each colour, made when it is first drawn with: a frame is then two or three requests and no change of colour)
        try:
            rows = max(1, int(os.environ.get("BRICKS_ROWS", ROWS)))
        except ValueError:
            rows = ROWS
        asked = os.environ.get("BRICKS_MODE", "")
        self.game = Game(rows=rows, players=2 if os.environ.get("BRICKS_PLAYERS") == "2" else 1, mode=MODES.index(asked) + 1 if asked in MODES else None)
        self.shown = self.nothing()  # what the window shows of the game: draw() draws what differs
        self.state, self.fired = READY, 0  # the game's state as it was last drawn; the fireworks let off this level
        self.mode = self.game.mode  # the game it was when it was last drawn
        self.sparks, self.spark_px = [], []  # [x, y, vx, vy, colour, seconds left]; the pixels the last drawing lit for them
        self.held, self.let_go = {}, None  # the paddle's keys that are down: key code -> -1 or 1; the (key, time) of the last one let go
        self.viewable, self.focused, self.asked = False, False, 0.0  # the window has shown; the keys are ours; when they were last asked for
        self.timed, self.clock = timed, [0.0, 0, 0.0, 0.0]  # --time: since when; frames; seconds in them; the longest
        self.alive = True
        self.keys = {XK.XK_Escape: "leave", XK.XK_q: "leave", XK.XK_Return: "press", XK.XK_KP_Enter: "press", XK.XK_space: "press", XK.XK_Up: "press",
                     XK.XK_Left: -1, XK.XK_F1: -1, XK.XK_Right: 1, XK.XK_F2: 1}
        win.map()
        win.configure(stack_mode=X.Above)  # (once: deskd.py's arrow raises itself over whatever covers it, and two that do would never rest)

    @staticmethod
    def nothing():
        return {"bricks": set(), "paddle": None, "paddle2": None, "ball": None, "score": None, "score2": None, "lives": None, "lives2": None, "mode": None, "words": (False, False)}

    # -- drawing --
    def gc(self, colour):
        if colour not in self.gcs:
            self.gcs[colour] = self.win.create_gc(foreground=colour, background=0, font=self.font, graphics_exposures=False)
        return self.gcs[colour]

    def rect(self, colour, x, y, w, h):
        self.win.fill_rectangle(self.gc(colour), x, y, w, h)

    def words(self, colour, y, text):  # across the middle
        self.win.image_text(self.gc(colour), (W - 5 * len(text)) // 2, y, text)

    def stands(self, x, y):
        """Whether something that stays is at a pixel: the top row, a brick's place, the paddle's rows (both
        paddles', with two players), the words. A spark is not drawn there, so taking it away again needs
        nothing put back."""
        g = self.game
        two = g.players == 2
        if not (0 <= x < W and TOP <= y < H) or PADDLE_Y <= y < PADDLE_Y + PADDLE_H or (two and PADDLE2_Y <= y < PADDLE2_Y + PADDLE_H):
            return True
        words = WORDS2 if two else WORDS
        if g.state == OVER and words[0] <= y < words[1]:
            return True
        return (x // CELL_W, (y - g.top) // CELL_H) in g.bricks

    def spark(self, x, y, vx, vy, colour, life):
        self.sparks.append([x, y, vx, vy, colour, life])
        del self.sparks[:-SPARKS]  # (never more than SPARKS: the oldest go)

    def burst(self, x, y, n, colours, speed, life):  # n sparks from a place, every way
        for _ in range(n):
            a, v = random.uniform(0, 2 * math.pi), random.uniform(0.3, 1.0) * speed
            self.spark(x, y, v * math.cos(a), v * math.sin(a) - 15, random.choice(colours), random.uniform(0.6, 1.0) * life)

    def draw_sparks(self, dt):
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
        two = g.players == 2
        if g.mode != self.mode:  # the drum has said another game: that one, from a black screen
            self.mode, self.state, self.fired, self.sparks = g.mode, g.state, 0, []
            return self.repaint()
        if g.state != self.state:
            was, self.state, self.fired = self.state, g.state, 0
            if g.state == READY and was in (OVER, CLEARED):  # a new game or a new level: from a black screen
                self.sparks = []
                return self.repaint()
            if g.state == OVER:  # the paddle goes up in sparks (with two players: the one whose balls are gone; the top one's go down, into the field)
                middle, y, up = (g.paddle2, PADDLE2_Y + PADDLE_H, -1) if two and g.winner() == 1 else (g.paddle, PADDLE_Y, 1)
                for i in range(24):
                    self.spark(middle + random.uniform(-PADDLE_W / 2, PADDLE_W / 2), y, random.uniform(-25, 25), up * random.uniform(-75, -20), random.choice(COLOURS[:3]), random.uniform(0.7, 1.2))
        if g.state == CLEARED:  # fireworks: three, a third of a second apart
            while self.fired < 3 and g.since >= 0.35 * self.fired:
                self.burst(random.uniform(25, W - 25), random.uniform(35, 95), 26, COLOURS, 45, 1.0)
                self.fired += 1
        gone = s["bricks"] - g.bricks
        for brick in gone:
            x, y = brick_box(brick, g.top)
            self.rect(0, x, y, BRICK_W, BRICK_H)
            if len(gone) <= 2:  # (hit by the ball, not a layout taken away: a few sparks of its colour)
                self.burst(x + BRICK_W / 2, y + BRICK_H / 2, 4, [tint(brick, two)], 30, 0.5)
        for brick in g.bricks - s["bricks"]:
            self.rect(tint(brick, two), *brick_box(brick, g.top), BRICK_W, BRICK_H)
        if gone or len(s["bricks"]) != len(g.bricks):
            s["bricks"] = set(g.bricks)
        sparks = bool(self.sparks or self.spark_px)
        if sparks:
            self.draw_sparks(dt)
        paddle = round(g.paddle - PADDLE_W / 2) if g.state != OVER else None
        paddle2 = round(g.paddle2 - PADDLE_W / 2) if two and g.state != OVER else None
        ball = (round(g.x - R), round(g.y - R)) if g.state in (READY, PLAY) else None
        bitten = False, False
        if ball != s["ball"] and s["ball"]:
            self.rect(0, *s["ball"], 3, 3)
            bitten = s["ball"][1] + 3 > PADDLE_Y, s["ball"][1] < PADDLE2_Y + PADDLE_H  # (a lost ball beside a paddle: taking it away may have taken a bit of the paddle)
        for key, at, y, colour, bit in (("paddle", paddle, PADDLE_Y, PADDLE, bitten[0]), ("paddle2", paddle2, PADDLE2_Y, PADDLE2, bitten[1])):
            if at != s[key] or bit:
                if s[key] is not None and at != s[key]:
                    self.rect(0, s[key], y, PADDLE_W, PADDLE_H)
                if at is not None:
                    self.rect(colour, at, y, PADDLE_W, PADDLE_H)
                s[key] = at
        if ball and (ball != s["ball"] or sparks):
            self.rect(WHITE, *ball, 3, 3)
        s["ball"] = ball
        # the top row. One player: the score, and the balls left as dots in the top right corner. Two: player one's score
        # and dots on the left in the paddle's colour, player two's dots in the corner and the score before them in the other's
        if g.score != s["score"]:
            s["score"] = g.score
            self.win.image_text(self.gc(PADDLE if two else WHITE), 17, 10, str(g.score % (10000 if two else 1000000)))
        if two and g.score2 != s["score2"]:
            s["score2"] = g.score2
            text = str(g.score2 % 10000)
            self.win.image_text(self.gc(PADDLE2), W - 5 * LIVES - 3 - 5 * len(text), 10, text)  # (it ends where the dots begin, and only ever grows)
        corner = W - 5 * LIVES - 1
        for key, n, x, colour in (("lives", None if g.bare else g.lives, 39 if two else corner, PADDLE), ("lives2", g.lives2 if two and not g.bare else None, corner, PADDLE2)):  # (a rally counts no balls: no dots)
            if n != s[key]:
                s[key] = n
                self.rect(0, x, 4, 5 * LIVES + 1, 5)
                for i in range(n):
                    self.rect(colour, x + 5 * (LIVES - i) - 4, 5, 3, 3)
        mode = MODES[g.want - 1].center(3) if g.fresh or g.state == OVER else "   "  # which game, while the drum can still say (Game.drum)
        if mode != s["mode"]:
            s["mode"] = mode
            self.words(WHITE, 10, mode)
        words = (g.state == OVER, g.state == OVER and g.since >= WAIT)
        if words != s["words"]:
            s["words"] = words
            top = (WORDS2 if two else WORDS)[0]
            if words[0]:  # (with two players: which hand won, in its paddle's colour)
                colour, text = (COLOURS[0], "GAME OVER") if not two else (PADDLE, "YOU WIN" if g.cpu else "WAND WINS") if g.winner() == 1 else (PADDLE2, "CPU WINS" if g.cpu else "DRUM WINS")
                self.words(colour, top + 8, text)
            if words[1]:
                self.words(WHITE, top + 20, "TAP TO PLAY")

    def repaint(self):  # all of the window
        self.win.clear_area()
        self.shown, self.spark_px = self.nothing(), []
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
            g.point(e.event_x)
        elif e.type == X.ButtonPress:
            if e.detail == 1:
                g.point(e.event_x)
                g.press()
            elif e.detail in (4, 5):
                g.drum(1 if e.detail == 5 else -1)
        elif e.type == X.KeyPress:
            does = self.keys.get(self.d.keycode_to_keysym(e.detail, 0))
            if does == "leave":
                self.alive = False
            elif does == "press":
                g.press()
            elif does is not None:
                if (e.detail, e.time) != self.let_go:  # (not the server repeating a held key: that is a release and a press at one time)
                    g.nudge(does * KEY_STEP)
                self.held[e.detail] = does
        elif e.type == X.KeyRelease:
            if self.held.pop(e.detail, None) is not None:
                self.let_go = (e.detail, e.time)
        elif e.type == X.Expose:
            if e.count == 0:
                self.viewable = True
                self.repaint()
        elif e.type in (X.FocusIn, X.FocusOut) and e.detail not in (X.NotifyPointer, X.NotifyPointerRoot, X.NotifyDetailNone):
            self.focused = e.type == X.FocusIn  # (not the ones that only say the pointer is over us while the keys are nobody's)
            if not self.focused:
                self.held = {}  # (a key's release would go elsewhere, and the paddle would run on)

    def run(self):
        d, g = self.d, self.game
        last = due = time.monotonic()
        while self.alive:
            while d.pending_events():
                self.event(d.next_event())
            now = time.monotonic()
            self.keys_to_us(now)
            if self.viewable and now >= due:
                dt, last, due = min(now - last, 0.05), now, max(due + FRAME, now)  # (a frame that came late is not made up for: the ball does not leap)
                for way in self.held.values():
                    g.nudge(way * KEY_SPEED * dt)
                g.step(dt)
                for what in g.events:  # the clicker: the ball off a paddle, a ball lost, a level cleared
                    click(CLICKS[what])
                del g.events[:]
                self.draw(dt)
                if self.timed:
                    c, t = self.clock, time.monotonic()
                    if c[1] == 0:
                        c[0] = now
                    c[1:] = c[1] + 1, c[2] + t - now, max(c[3], t - now)
                    if t - c[0] >= 1.0:
                        print(f"{c[1] / (t - c[0]):5.1f} frames/s  {1e3 * c[2] / c[1]:5.2f} ms a frame  the longest {1e3 * c[3]:5.2f} ms  {g.state}  level {g.level}  bricks {len(g.bricks)}  sparks {len(self.sparks)}  score {g.score}  lives {g.lives}"
                              + (f"  two: score {g.score2}  lives {g.lives2}  paddle {g.paddle2:.0f}" if g.players == 2 else ""), file=sys.stderr, flush=True)
                        self.clock = [0.0, 0, 0.0, 0.0]
            d.flush()
            if self.alive and not d.pending_events():  # asleep until X says something or the next frame is due; with the game over and the sparks out, a second at a time
                resting = g.state == OVER and g.since > WAIT + 1 and not self.sparks and not self.spark_px and self.shown["mode"] == MODES[g.want - 1].center(3)  # (... and the top row shows what the drum last said)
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
    rng = random.Random(3)

    def fly(g, x, y, vx, vy):  # the ball put there, flying that way at the level's speed
        n = math.hypot(vx, vy)
        g.state, g.x, g.y, g.vx, g.vy = PLAY, x, y, g.speed * vx / n, g.speed * vy / n

    def run(g, seconds, dt=FRAME, until=lambda g: False):  # stepped that long, or until something is so -> whether it came to be
        for _ in range(int(seconds / dt)):
            g.step(dt)
            assert g.state != PLAY or (R <= g.x <= W - R and g.y >= TOP + R), (g.x, g.y)  # the ball never leaves the field but past the bottom
            assert g.state != PLAY or abs(math.hypot(g.vx, g.vy) - g.speed) < 1e-6  # and nothing changes its speed
            assert g.state != PLAY or abs(g.vy) >= MIN_RISE * g.speed - 1e-6  # and it is never flat
            if until(g):
                return True
        return False

    # the layouts fit the places, none is empty, and what can be lit is under a third of the screen with room to spare
    assert all(len(lay) <= ROWS and all(len(line) == COLS and set(line) <= set("#.") for line in lay) and "#" in "".join(lay) for lay in LAYOUTS)
    assert COLS * CELL_W == W and BRICKS_TOP + ROWS * CELL_H < PADDLE_Y - 60 and PADDLE_Y + PADDLE_H < H and BRICKS_TOP - TOP >= 2 * R + 2
    most = max(sum(line.count("#") for line in lay) for lay in LAYOUTS)
    assert most == 40 and LIT_MOST == 63 * 52 + 72 + 9 + 80 + 210 + 27 + 700 and LIT_MOST / (W * H) < 0.21 and LIT_MOST < W * H / 3
    assert (most * BRICK_W * BRICK_H + LIT_MOST - 63 * 52) / (W * H) < 0.15  # (and with the layouts as they are: 15 %)

    # a new game: the first layout, three balls, the ball on the paddle; it goes at a touch, upwards
    g = Game(rng)
    assert (g.state, g.lives, g.score, g.level, len(g.bricks)) == (READY, 3, 0, 1, 36) and (g.x, g.y) == (W / 2, PADDLE_Y - R)
    g.press()
    assert g.state == PLAY and g.vy < 0 and abs(math.hypot(g.vx, g.vy) - SPEED) < 1e-9 and abs(g.vx) <= SPEED * math.sin(0.45) + 1e-9
    # ... or by itself after AUTO seconds, and until then it rides on the paddle
    g = Game(rng)
    g.point(30)
    assert not run(g, AUTO - 0.1, until=lambda g: g.state != READY) and abs(g.x - g.paddle) < 1e-9 and abs(g.paddle - 33) < 0.1
    assert run(g, 0.2, until=lambda g: g.state == PLAY)

    # the walls: left, right and the top turn it back, each its own way
    g = Game(rng, rows=0)
    g.bricks = {(8, 6)}  # (one brick out of the way, so the level is not cleared)
    fly(g, 10, 100, -3, -1)
    assert run(g, 1, until=lambda g: g.vx > 0) and g.vy < 0 and g.x < 4
    fly(g, W - 10, 100, 3, -1)
    assert run(g, 1, until=lambda g: g.vx < 0) and g.vy < 0 and g.x > W - 4
    fly(g, 60, TOP + 8, 1, -2)
    assert run(g, 1, until=lambda g: g.vy > 0) and g.vx > 0 and g.y < TOP + 4

    # the paddle: straight up from the middle, further to the side the further out, 60 degrees at the end, never beyond; missed past its end
    def off_paddle(offset, vx=0.0):  # the ball dropped onto the paddle so far from its middle -> the angle it leaves at, degrees from straight up; None if it went by
        g = Game(rng, rows=0)
        g.bricks = {(8, 0)}
        g.paddle = g.goal = 60.0
        fly(g, 60 + offset - vx * (12 - R), PADDLE_Y - 12, vx, 1)  # (12 above the paddle's top: it comes down 10.5 before its underside is there)
        went = run(g, 1, until=lambda g: g.vy < 0 or g.state != PLAY)
        assert went
        return math.degrees(math.atan2(g.vx, -g.vy)) if g.state == PLAY else None, g
    angles = [off_paddle(o)[0] for o in (-13, -9, -4.5, 0, 4.5, 9, 13)]
    assert abs(angles[3]) < 1e-6 and angles == sorted(angles) and abs(angles[0] + 57.8) < 0.5 and abs(angles[6] - 57.8) < 0.5, angles
    assert abs(angles[4] - 20) < 0.1 and abs(angles[5] - 40) < 0.1 and [round(a + b, 6) for a, b in zip(angles, angles[::-1])] == [0] * 7
    assert abs(off_paddle(14.2)[0] - 60) < 1e-6 and off_paddle(15)[0] is None and off_paddle(-15)[0] is None  # (the last pixel beside the end still catches)
    a, g = off_paddle(0, vx=1.5)  # however it comes in, it leaves by where it met the paddle
    assert abs(a) < 5 and g.y <= PADDLE_Y - R  # (a move is up to a pixel, and a pixel off the middle is 4 degrees)
    _, g = off_paddle(40)
    assert g.state == READY and g.lives == 2 and g.x == g.paddle  # a ball lost: one fewer, and the next waits on the paddle

    # the bricks: from below a brick turns the ball down, from the side back across, from above up; it goes, and scores by its row
    g = Game(rng)
    bx, by = brick_box((4, 3))
    fly(g, bx + 6, by + 14, 0.2, -1)
    assert run(g, 1, until=lambda g: len(g.bricks) < 36) and (4, 3) not in g.bricks and g.vy > 0 and g.vx > 0 and g.score == ROWS - 3
    g = Game(rng)
    g.bricks = {(4, 3), (8, 6)}
    fly(g, bx - 10, by + 2, 1, 0.31)
    assert run(g, 1, until=lambda g: len(g.bricks) < 2) and g.vx < 0 and g.vy > 0 and g.x < bx
    g.bricks = {(4, 3), (8, 6)}
    fly(g, bx + 6, by - 8, 0.2, 1)
    assert run(g, 1, until=lambda g: len(g.bricks) < 2) and g.vy < 0 and g.y < by
    g = Game(rng)  # a frame as long as a fifth of a second: the ball still meets the first brick in its way, it does not step over
    fly(g, bx + 6, by + 14, 0, -1)
    g.step(0.05), g.step(0.05), g.step(0.05), g.step(0.05)
    assert (4, 3) not in g.bricks and len(g.bricks) == 35 and g.vy > 0
    g = Game(rng)  # never flat: a ball made to fly level is turned to rise
    g.state, g.x, g.y, g.vx, g.vy = PLAY, 60.0, 100.0, g.speed, 0.0
    g.step(FRAME)
    assert abs(abs(g.vy) - MIN_RISE * g.speed) < 1e-9 and abs(math.hypot(g.vx, g.vy) - g.speed) < 1e-9

    # the paddle and a pointer that trembles: nothing moves; a pointer that moves: followed, SLACK behind; the wheel and keys: all of the step
    g = Game(rng)
    g.point(60), run(g, 0.5)
    assert g.paddle == 63.0  # (it came from the right, and stopped SLACK short of the pointer)
    for n in range(200):
        g.point(60 + rng.randint(-2, 2))
        g.step(FRAME)
        if n == 99:
            rest = g.paddle
    assert g.paddle == rest and abs(rest - 60) <= 1.0  # a tremble of 2: once it has found the middle of it, not a pixel
    for n in range(300):
        g.point(60 + rng.randint(-4, 4))
        g.step(FRAME)
        assert n < 100 or abs(g.paddle - 60) <= 1.0 + 1e-9  # a tremble of 4: a pixel either way at the most, and slowly
    g.point(100), run(g, 0.2)
    assert abs(g.paddle - 97) < 0.1
    g.nudge(-WHEEL), run(g, 0.2)
    assert abs(g.paddle - 91) < 0.1
    g.point(-50), run(g, 0.5)
    assert g.paddle == PADDLE_W / 2
    g.point(500), run(g, 0.5)
    assert g.paddle == W - PADDLE_W / 2  # (both ends are reached, and not passed)

    # a level is cleared by play: a pointer kept near the ball; then fireworks, the next layout, a faster ball
    g = Game(rng)
    def played(g):
        g.point(g.x + 6 * math.sin(g.since * 2.1))
        return g.state == CLEARED
    assert run(g, 900, until=played), (g.state, g.lives, len(g.bricks))
    assert g.level == 1 and not g.bricks and g.score == 9 * (7 + 6 + 5 + 4) and g.lives >= 1
    lives = g.lives
    g.press()
    assert g.state == CLEARED  # (a touch during the fireworks is nothing)
    assert run(g, CLEAR_SHOW + 0.1, until=lambda g: g.state == READY)
    assert g.level == 2 and len(g.bricks) == 27 and abs(g.speed - SPEED * FASTER) < 1e-9 and g.lives == lives and g.score == 198
    g.level = 40
    g.next_level()
    assert g.speed == SPEED * FASTEST and g.bricks  # (and no faster than that, however far it goes; the layouts come round again)

    # the lives run out: a paddle kept away from the ball loses all three; then nothing moves until a touch, which is a new game
    g = Game(rng)
    seen = []
    def lost(g):
        g.point(0 if g.x > W / 2 else W)
        if not seen or seen[-1] != g.lives:
            seen.append(g.lives)
        return g.state == OVER
    assert run(g, 300, until=lost) and seen == [3, 2, 1, 0] and g.lives == 0
    g.press()
    assert g.state == OVER  # (too soon: the touch that was playing)
    run(g, WAIT + 0.1)
    assert g.state == OVER
    g.press()
    assert (g.state, g.lives, g.score, g.level, len(g.bricks)) == (READY, 3, 0, 1, 36)

    # ---- two players, and the clicker (2026-12-26). After all of the above and with dice of its own: what is above is as it was ----
    rng = random.Random(5)
    # the light: less than one player's. And one player's sum stands with the two letters that say how many play: they
    # show with the words only when the paddle and the ball do not (the game over), or without the words (no ball gone yet)
    assert LIT_TWO == 33 * 52 + 144 + 9 + 80 + 280 + 54 + 700 + 70 and LIT_TWO / (W * H) < 0.15 and LIT_TWO < LIT_MOST and 2 * 35 <= PADDLE_W * PADDLE_H + 9 < (9 + 11) * 35
    # the field turned over is itself: the band as far from either face, the paddles as far from the field's ends; every
    # layout has a brick in the rows that are kept; the words are under the band and over the paddle
    assert VS_TOP - (PADDLE2_Y + PADDLE_H) == PADDLE_Y - (VS_TOP + VS_ROWS * CELL_H - CELL_H + BRICK_H) == 44 and PADDLE2_Y - TOP == H - PADDLE_Y - PADDLE_H
    assert VS_TOP + VS_ROWS * CELL_H <= WORDS2[0] and WORDS2[1] < PADDLE_Y
    # the hourglass (2026-12-28): the same turned over and the same mirrored (neither player's side is the easier), one layer in the middle of the field, more toward the walls and never fewer; its two ends one colour, and no row a paddle's
    deep = [sum(line[c] == "#" for line in HOURGLASS) for c in range(COLS)]
    assert len(HOURGLASS) == VS_ROWS and HOURGLASS == HOURGLASS[::-1] and all(line == line[::-1] and len(line) == COLS for line in HOURGLASS) and deep == [5, 5, 3, 3, 1, 3, 3, 5, 5] and HOURGLASS[VS_ROWS // 2] == "#" * COLS
    assert [tint((0, r), True) for r in range(VS_ROWS)] == [COLOURS[0], COLOURS[1], COLOURS[2], COLOURS[1], COLOURS[0]] and PADDLE not in COLOURS[:3] and PADDLE2 not in COLOURS[:3] and tint((0, 4), False) == COLOURS[4]

    # how many play: before a game's first ball has gone the drum says it, one way two and the other way one, and
    # the game is laid again for so many; no paddle moves
    g = Game(rng)
    assert (g.players, g.want, g.fresh) == (1, 1, True)
    g.drum(-1)
    assert (g.players, len(g.bricks), g.goal) == (1, 36, W / 2)
    g.drum(1)
    assert (g.players, g.want, g.state, len(g.bricks), g.top, g.goal, g.goal2) == (2, 2, READY, 33, VS_TOP, W / 2, W / 2)
    g.drum(-1)
    assert (g.players, len(g.bricks), g.top) == (1, 36, BRICKS_TOP)
    g.drum(1), g.press()
    assert (g.players, g.state, g.fresh, g.server) == (2, PLAY, False, 2) and g.vy > 0 and g.y < VS_TOP  # (the drum's player serves: down the field, from the top paddle)
    # the ball gone, the drum is player two's paddle and nothing of player one's; the pointer player one's and nothing of player two's
    g.drum(1), g.drum(1), run(g, DRUM_TAU)
    assert g.paddle == W / 2 and 0.5 < (g.paddle2 - W / 2) / (2 * DRUM) < 0.75  # (its glide: two thirds of the way after DRUM_TAU)
    g.point(30), run(g, 0.5)
    assert abs(g.paddle - 33) < 0.1 and abs(g.paddle2 - (W / 2 + 2 * DRUM)) < 0.1 and g.players == 2
    for n in range(40):
        g.drum(-1)
    run(g, 0.5)
    assert g.paddle2 == PADDLE_W / 2 and abs(g.paddle - 33) < 0.1  # (the end is reached, and not passed)
    g = Game(rng)  # with one player it is the paddle as it ever was, WHEEL pixels
    g.press(), g.drum(-1), run(g, 0.3)
    assert abs(g.paddle - (W / 2 - WHEEL)) < 0.1 and g.paddle2 == W / 2 and g.players == 1

    def versus():  # a game for two, its first ball gone
        g = Game(rng, players=2)
        g.press()
        return g

    # a ball past the top paddle: player two has one fewer, player one scores, the next waits under player two's paddle and goes down
    g = versus()
    g.paddle2 = g.goal2 = 30.0
    fly(g, 100, 45, 0, -1)
    assert run(g, 1, until=lambda g: g.state == READY) and (g.lives, g.lives2, g.score, g.score2, g.server) == (3, 2, GOAL, 0, 2)
    assert g.events == ["lost"] and (g.x, g.y) == (g.paddle2, PADDLE2_Y + PADDLE_H + R)
    g.drum(1), run(g, 0.5)
    assert g.x == g.paddle2 == 30.0 + DRUM  # (it rides on that paddle)
    g.press()
    assert g.state == PLAY and g.vy > 0 and g.last == 2
    # ... and past the bottom one: the reverse, but for who serves: the drum's player, as every ball (2026-12-28; until then who lost it)
    g = versus()
    g.paddle = g.goal = 30.0
    fly(g, 100, 130, 0, 1)
    assert run(g, 1, until=lambda g: g.state == READY) and (g.lives, g.lives2, g.score, g.score2, g.server) == (2, 3, 0, GOAL, 2)
    assert g.events == ["lost"] and (g.x, g.y) == (g.paddle2, PADDLE2_Y + PADDLE_H + R)

    # the top paddle turns the ball down as the bottom one turns it up: by where they met; a click; the brick it then takes is player two's, 1
    g = versus()
    g.paddle2 = g.goal2 = 60.0
    fly(g, 64.5, 45, 0, -1)
    assert run(g, 1, until=lambda g: g.vy > 0) and g.state == PLAY and g.last == 2 and g.events == ["paddle"]
    assert abs(math.degrees(math.atan2(g.vx, g.vy)) - 20) < 0.1 and g.y >= PADDLE2_Y + PADDLE_H + R
    assert run(g, 2, until=lambda g: len(g.bricks) < 33) and (g.score, g.score2) == (0, 1) and g.vy < 0
    g.paddle = g.goal = 60.0  # ... and the one after the bottom paddle is player one's
    fly(g, 60, 130, 0, 1)
    assert run(g, 1, until=lambda g: g.vy < 0) and g.last == 1 and g.events == ["paddle", "paddle"]
    assert run(g, 2, until=lambda g: len(g.bricks) < 32) and (g.score, g.score2) == (1, 1)

    # the hourglass cleared: a pattern for the clicker, fireworks, the hourglass again with the ball faster; nobody loses a ball by it
    g = versus()
    g.bricks = {(4, 1)}
    bx, by = brick_box((4, 1), g.top)
    fly(g, bx + 6, by + 14, 0, -1)
    assert run(g, 1, until=lambda g: g.state == CLEARED) and g.events == ["cleared"] and (g.score, g.score2) == (0, 1)  # (the brick is the one's whose paddle the ball last left: the serve's, the drum's player's)
    assert run(g, CLEAR_SHOW + 0.1, until=lambda g: g.state == READY) and (g.level, len(g.bricks), g.lives, g.lives2, g.server) == (2, 33, 3, 3, 2) and g.speed > SPEED

    # the game is over when either has lost three; then the drum says how many play the next, once WAIT has passed
    def lose(g, who):  # the ball sent past that player's paddle, three times
        for n in range(LIVES):
            g.paddle = g.goal = g.paddle2 = g.goal2 = 30.0
            fly(g, 100, 80 if g.players == 1 else 45 if who == 2 else 130, 0, -1 if who == 2 else 1)
            assert run(g, 2, until=lambda g: g.state != PLAY)
        return g
    g = lose(versus(), 1)
    assert (g.state, g.lives, g.lives2, g.score, g.score2) == (OVER, 0, 3, 0, 3 * GOAL)
    g = lose(versus(), 2)
    assert (g.state, g.lives, g.lives2, g.score, g.score2) == (OVER, 3, 0, 3 * GOAL, 0) and g.events == ["lost"] * 3
    g.drum(-1)
    assert g.want == 2  # (too soon: the drum that was playing)
    run(g, WAIT + 0.1)
    g.drum(-1)
    assert (g.want, g.players, g.state, g.lives2) == (1, 2, OVER, 0)  # (what is on the screen stays: only the letters change)
    g.press()
    assert (g.players, g.state, g.lives, g.score, len(g.bricks), g.top, g.fresh) == (1, READY, 3, 0, 36, BRICKS_TOP, True)
    g.press()  # ... and from one player's game over to two
    g = lose(g, 1)
    assert (g.state, g.lives, g.lives2, g.score2) == (OVER, 0, 3, 0)
    run(g, WAIT + 0.1), g.drum(1), g.press()
    assert (g.players, g.state, g.lives, g.lives2, len(g.bricks)) == (2, READY, 3, 3, 33)

    # ---- the rally (2026-12-28): the field for two with no brick in it ----
    # the drum on from "2P" is "VS" and on from that "CPU", and no further; back the same way, and no further than "1P"
    g = Game(random.Random(7))
    seen = []
    for way in (1, 1, 1, 1, 1, -1, -1, -1, -1, -1, 1, 1):
        g.drum(way), seen.append((MODES[g.mode - 1], g.players, len(g.bricks), g.cpu))
    assert seen[:5] == [("2P", 2, 33, False), ("VS", 2, 0, False), ("CPU", 2, 0, True), ("CPU", 2, 0, True), ("CPU", 2, 0, True)] and seen[5:10] == [("VS", 2, 0, False), ("2P", 2, 33, False), ("1P", 1, 36, False)] + [("1P", 1, 36, False)] * 2
    assert (g.mode, g.want, g.bare, g.state, g.fresh) == (3, 3, True, READY, True) and 3 * 35 <= 33 * BRICK_W * BRICK_H  # ("VS". Its light: the band's bricks are gone, and "CPU" is a letter more than the two LIT_TWO counts)
    # a point is a ball past a paddle, to the other, and no ball is counted; who lost it serves; the ball is faster at every paddle and slow again at the serve
    g.press()
    g.paddle = g.goal = 100.0
    fly(g, 100, 130, 0, 1)
    assert run(g, 2, until=lambda g: g.last == 1 and g.vy < 0) and abs(g.speed - SPEED * RALLY_FASTER) < 1e-9 and g.events[-1] == "paddle"
    g.paddle2 = g.goal2 = 30.0
    fly(g, 100, 45, 0, -1)
    assert run(g, 2, until=lambda g: g.state != PLAY)
    assert (g.state, g.score, g.score2, g.lives, g.lives2, g.server, g.speed) == (READY, 1, 0, LIVES, LIVES, 2, SPEED) and g.y < VS_TOP
    for n in range(RALLY_TO - 1):  # ...to RALLY_TO: then it is over, and the words are the winner's
        assert g.state == READY
        g.paddle2 = g.goal2 = 30.0
        fly(g, 100, 45, 0, -1)
        assert run(g, 2, until=lambda g: g.state != PLAY)
    assert (g.state, g.score, g.score2, g.winner()) == (OVER, RALLY_TO, 0, 1)
    run(g, WAIT + 0.1), g.drum(1), g.press()
    assert (MODES[g.mode - 1], g.cpu, g.state, g.score, g.score2) == ("CPU", True, READY, 0, 0)
    # against the paddle that plays by itself: the drum is player one's; a ball sent straight up the middle comes back; one sent up from the far side, fast, is past it
    g.press()
    was = g.goal, g.goal2
    g.drum(1)
    assert (g.goal, g.goal2) == (was[0] + WHEEL, was[1])
    g.paddle2 = g.goal2 = W / 2
    fly(g, 80, 120, 0.2, -1)
    assert run(g, 3, until=lambda g: g.last == 2) and g.vy > 0 and g.state == PLAY
    g.paddle = g.goal = g.paddle2 = g.goal2 = 20.0
    g.speed = SPEED * FASTEST
    fly(g, 20, 120, 0.9, -1)
    assert run(g, 3, until=lambda g: g.state != PLAY) and (g.score, g.score2, g.server) == (1, 0, 2)
    assert run(g, CPU_SERVES + 0.2, until=lambda g: g.state == PLAY) and g.vy > 0  # ...and it serves by itself, a second on

    # the clicker with one player: the paddle, a ball lost; never two within CLICK_GAP; no click for a brick
    g = Game(rng)
    g.press()
    g.paddle = g.goal = 60.0
    fly(g, 60, PADDLE_Y - 12, 0, 1)
    assert run(g, 1, until=lambda g: g.vy < 0) and g.events == ["paddle"]
    assert run(g, 3, until=lambda g: len(g.bricks) < 36) and g.events == ["paddle"]
    fly(g, 120, PADDLE_Y - 12, 0, 1)
    assert run(g, 1, until=lambda g: g.state == READY) and g.events == ["paddle", "lost"] and g.lives == 2
    g.feel("paddle")
    assert g.events == ["paddle", "lost"]  # (the ball was lost in this very frame)
    run(g, CLICK_GAP + FRAME), g.feel("paddle"), run(g, CLICK_GAP - FRAME), g.feel("lost")
    assert g.events == ["paddle", "lost", "paddle"]
    run(g, 2 * FRAME), g.feel("lost")
    assert g.events == ["paddle", "lost", "paddle", "lost"]
    # what it is told: a line added to the `say` file after what waits there; no folder, no error; patterns Hubba takes
    import tempfile
    with tempfile.TemporaryDirectory() as folder:
        with open(folder + "/say", "w") as f:
            f.write("re-init panel\n")
        click(CLICKS["paddle"], folder + "/say"), click(CLICKS["lost"], folder + "/say")
        with open(folder + "/say") as f:
            assert f.read() == "re-init panel\nclick 12\nclick 40 40 40\n"
        click(CLICKS["cleared"], folder + "/none/say")
        assert os.listdir(folder) == ["say"]
    assert set(CLICKS) == {"paddle", "lost", "cleared"} and len(set(CLICKS.values())) == 3
    assert all(1 <= len(p.split()) <= 6 and all(1 <= int(n) <= 60 for n in p.split()) for p in CLICKS.values())
    print("bricks.py: all of it passed")


if __name__ == "__main__":
    check() if "--check" in sys.argv else main()
