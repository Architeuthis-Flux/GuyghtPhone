#!/usr/bin/env python3
"""Crawl: a shooter that takes the whole 135 x 160 screen (README.md: the apps).

A crawler, a chain of twelve links with its head in front, winds down a field of stones: along
a row until a wall or a stone is in its way, then down a row and back the other way. A stone
it comes down on is eaten; past the bottom row it comes in again at the top. The shooter moves
in the six rows at the bottom and fires upwards by itself, three shots a second. A shot that
meets a link turns it to stone, and what was before it and behind it are two crawlers from
then on. A stone takes two shots: the first cracks it, and none stops the shooter. With every
link gone the next crawler comes, faster. Three lives: one goes when a link is on the shooter,
or a snare has it; the links that are left then come again from the top. The score and the
lives are in the top row.

The snare is this game's own: every so often a red ring blinks round the place the shooter is
at, for a second, and then shuts for a moment. A shooter still inside it loses a life: nobody
stands still under the crawler for long.

    the pointer     the shooter is under it, across the screen and up and down within its six
                    rows: hovering is enough, nothing is pressed. It follows through SLACK
                    pixels of play, so a pointer that trembles moves nothing
    the wheel       the drum: the shooter a few pixels a click, left and right
    a touch, Return, space
                    begins; after the last life is lost, a new game. Return is the A button and
                    the drum's push as well
    Escape, q       leave: Escape is the B button and Back as well (and deskd.py's arrow in the
                    top left corner cuts the app off)

A and B are taken as README.md's "The controls" has them since 2026-12-19, a tap of Return and
a tap of Escape, and not as bricks.py's table had them when this was written (F1 and F2, which
only a window that asks for them still gets): this window asks for nothing of its own. No key
moves the shooter.

The clicker (../click.h) is asked through Hubba's `say` file, a line added to it and never
written over it: a short click for a link shot, two ticks when a crawler comes down a row in
the shooter's rows or the two above them, a long one when a life goes. CLICK_GAP apart, so
eight in a second at the most with the long one counted. The Game says when (`events`), the
App writes the lines; with no such file (the Mac) nothing is written and nothing is wrong.

The screen is LEDs and the panel's supply cannot take a mostly lit one: everything is small
and on black. No more than STONES_MOST stones ever stand: the oldest crumbles when one more
comes. With all of them whole, every link a head, the shooter, the shots, a snare, the top row
and the words, LIT_MOST pixels are lit, 11 % of the screen (check() adds it up, and counts the
pictures that the drawing makes of the fullest games).

Only what changed is drawn. The crawlers go a whole cell at a time, so a move of one is three
cells drawn again; the shooter and the shots where they were and where they are: three or four
requests to X a frame, eight at the most, each a list of boxes. NOT MEASURED on the board:
written on the Mac (2026-12-26), where there is no X, and the window has not once been up. The
speeds and the numbers of stones and shots were tried only on players made of a few lines of
Python. --time says what a frame takes; check() draws with the App's own draw() into a picture
kept in Python.

    python3 crawl.py            the game
    python3 crawl.py --time     the same, and a line a second to stderr: frames, ms a frame, the game
    python3 crawl.py --check    the pure parts and the drawing, without an X server
CRAWL_LINKS=2 makes every crawler so many links long: for trying how a level ends.
"""
import math, os, random, select, sys, time

W, H = 135, 160
TOP = 14  # the field's top. Above it: deskd.py's arrow in the corner, the score, the lives left
CELL, SIZE = 5, 4  # a place in the field; the stone or the link in it (a dark pixel to its right and below)
COLS, ROWS, ZONE = 27, 29, 6  # the places; how many rows at the bottom are the shooter's
FIELD_Y, ZONE_Y = H - ROWS * CELL, H - ZONE * CELL  # the first row of pixels of the field, and of the shooter's rows
NEAR = ROWS - ZONE - 2  # a crawler that comes down into this row or a lower one is felt
LENGTH = 12  # the links of a crawler
STONES, STONES_MOST = 45, 100  # scattered when a game begins; never more than so many (the light)
SPEED, FASTER, FASTEST = 12.0, 1.15, 2.5  # cells a second at level 1; so much more each level; never more than so many times it
SHOT_EVERY, SHOT_SPEED, SHOT_H = 1 / 3, 180.0, 3  # seconds between shots; pixels a second; a shot is 1 x 3
SHOTS_MOST = int((H - FIELD_Y) / SHOT_SPEED / SHOT_EVERY) + 1  # (as many as can be in the air)
LIVES, LINK_SCORE, STONE_SCORE, LEVEL_SCORE = 3, 10, 1, 100
SNARE, SNARE_EVERY, SNARE_WARN, SNARE_SHUT = 9, (7.0, 14.0), 1.0, 0.3  # the ring's side; seconds from one to the next (from, to); it blinks so long; it is shut so long
PAUSE, WAIT = 1.2, 0.8  # seconds after a life goes before the links that are left come again; after the last life before a touch is a new game (the touch that was playing is not it)
SLACK, TAU = 3.0, 0.03  # pixels the pointer may move before the shooter does (the probe's place trembles by 1 to 4); seconds the shooter takes over two thirds of a move
WHEEL = 6  # pixels a click of the wheel
BLINK = 0.12  # seconds lit, then dark: the snare before it shuts, the shooter while a life goes
CLICK_GAP = 0.15  # seconds from one click to the next at the least
CLICKS = {"shot": "12", "drop": "10 20 10", "touched": "40 30 40 30 40"}  # what is felt -> the clicker's pattern: ms in, out, in ... Guesses, never felt. (Numbers and not `tap`: click.h drops a tap that follows a click closely)
SAY = os.environ.get("HUBBA_RUN", "/run/hubba") + "/say"
FRAME = 1 / 50
WHITE, RED, ORANGE, YELLOW, GREEN, BLUE = 0xFFFFFF, 0xFF2020, 0xFF9010, 0xFFE020, 0x30E040, 0x3070FF
WORDS_Y = 92  # the row the first line of words stands on; the second is 12 below
READY, PLAY, HIT, OVER = "ready", "play", "hit", "over"  # the name shows and a touch begins; the crawlers come; a life has just gone; none is left


def shape(*rows):  # a shape written as rows of # and . -> its lit pixels as boxes (x, y, w, h), one for each run in a row
    boxes = []
    for y, row in enumerate(rows):
        x = 0
        for run in row.split("."):
            if run:
                boxes.append((x, y, len(run), 1))
            x += len(run) + 1
    return boxes


def placed(boxes, x, y):  # a shape's boxes with its top left there
    return [(x + bx, y + by, w, h) for bx, by, w, h in boxes]


def lit(boxes):  # how many pixels
    return sum(w * h for _, _, w, h in boxes)


CRACKED, STONE, LINK, HEAD = 1, 2, 3, 4  # what a cell holds. A stone's number is the shots it still takes
SHAPES = {CRACKED: (BLUE, shape("##..", "#...", "...#", "..##")), STONE: (BLUE, shape("####", "#..#", "#..#", "####")),
          LINK: (ORANGE, shape(".##.", "####", "####", ".##.")), HEAD: (YELLOW, [(0, 0, SIZE, SIZE)])}  # kind -> colour, boxes
SHOOTER, SHOOTER_W, SHOOTER_H = shape("..#..", ".###.", "#####", "#.#.#"), 5, 4
RING = [(0, 0, SNARE, 1), (0, SNARE - 1, SNARE, 1), (0, 1, 1, SNARE - 2), (SNARE - 1, 1, 1, SNARE - 2)]  # the snare
LIT_MOST = STONES_MOST * lit(SHAPES[STONE][1]) + LENGTH * SIZE * SIZE + lit(SHOOTER) + SHOTS_MOST * SHOT_H + lit(RING) + 6 * 35 + LIVES * 9 + (9 + 11) * 35  # stones, heads, shooter, shots, snare, six digits, the lives left, the words (a letter is 5 x 7)


def click(pattern, say=SAY):  # the clicker, as deskd.py's click(): a line added to Hubba's `say` file, not written over it (a click must not cost a line that waits there)
    try:
        with open(say, "a") as f:
            f.write("click " + pattern + "\n")
    except OSError:
        pass  # (no folder: the Mac; or a file not ours to write: no click, and no error)


class Game:
    """The game, with no X in it: step(dt) moves it on, and the stones (cell -> shots it still takes), the crawlers
    (each a list of links (column, row, way), head first), `body` (cell -> LINK or HEAD), the shots ([x, y] of the
    top pixel), the snare ([x, y] of its corner; shut once `snare_in` is 0), the shooter (x, y: its middle), the
    score, the lives and the state are there to be drawn. `dirty` is the cells whose picture is no longer right:
    who draws them empties it. `events` is the clicks wished for, in order: who plays them empties it."""

    def __init__(self, rng=random, length=LENGTH):
        self.rng, self.length = rng, length
        self.x, self.y = self.goal = [W / 2, H - SHOOTER_H / 2]  # the shooter's middle, and where it is going
        self.now, self.felt, self.events = 0.0, -CLICK_GAP, []  # seconds played; when the last click was wished for
        self.new_game()

    def new_game(self):
        self.score, self.lives, self.level = 0, LIVES, 1
        self.stones = dict.fromkeys(self.rng.sample([(c, r) for r in range(1, ROWS - ZONE) for c in range(COLS)], STONES), STONE)  # (none in the top row, none in the shooter's)
        self.body, self.dirty, self.crept = {}, set(), 0.0  # (crept: the share of a cell the crawlers have still to go)
        self.shots, self.snare, self.fire_in, self.snare_in = [], None, SHOT_EVERY, self.rng.uniform(*SNARE_EVERY)  # (the two: seconds until the next shot; until the next snare shuts)
        self.arrive(self.length)
        self.state, self.since = READY, 0.0  # (since: seconds in this state)

    def arrive(self, n):  # a crawler of n links comes, and is the only one: along the top row from a corner, its head inmost, at the level's speed
        d = self.rng.choice((-1, 1))
        self.crawlers = [[(n - 1 - i if d > 0 else COLS - n + i, 0, d) for i in range(n)]]
        self.speed = SPEED * min(FASTER ** (self.level - 1), FASTEST)
        self.mapped()

    def mapped(self):
        """`body` made anew from the crawlers. A cell that differs from before is to be drawn, and a stone under
        a link is eaten: so a link is never over anything, and a cell is one picture."""
        was, self.body = self.body, {link[:2]: LINK for links in self.crawlers for link in links}
        self.body.update({links[0][:2]: HEAD for links in self.crawlers})
        self.dirty |= {cell for cell in was.keys() | self.body.keys() if was.get(cell) != self.body.get(cell)}
        for cell in self.body.keys() & self.stones.keys():
            del self.stones[cell]

    def press(self):  # a touch, OK, the space bar
        if self.state == OVER and self.since >= WAIT:
            self.new_game()
        if self.state == READY:
            self.state, self.since = PLAY, 0.0

    def point(self, x, y):
        """The pointer is there. The shooter follows it as bricks.py's paddle does, as if on a short string, each way on its
        own: only when the pointer is more than SLACK from where it is going, so a pointer that trembles moves nothing."""
        self.goal = [min(max(goal, to - SLACK), to + SLACK) for goal, to in zip(self.goal, (x, y))]

    def nudge(self, dx):  # the wheel: across by so much, with no slack
        self.goal[0] += dx

    def box(self):  # -> the top left pixel of the shooter
        return round(self.x - SHOOTER_W / 2), round(self.y - SHOOTER_H / 2)

    def feel(self, kind):  # a click wished for: CLICK_GAP after the last, or not at all. A life gone is always felt (nothing follows it for PAUSE)
        if kind == "touched" or self.now - self.felt >= CLICK_GAP:
            self.felt = self.now
            self.events.append(kind)

    def step(self, dt):
        self.since += dt
        self.now += dt
        # ponytail: a stone left in the shooter's rows does not stop it (its shots, yes). To stop it, a way round would have to be found for a pointer that jumps
        if self.state in (READY, PLAY):  # the shooter, kept to its rows
            self.goal = [min(max(goal, lo), hi) for goal, lo, hi in zip(self.goal, (SHOOTER_W / 2, ZONE_Y + SHOOTER_H / 2), (W - SHOOTER_W / 2, H - SHOOTER_H / 2))]
            self.x, self.y = (goal if abs(goal - was) < 0.05 else was + (goal - was) * (1 - math.exp(-dt / TAU)) for goal, was in zip(self.goal, (self.x, self.y)))
        if self.state == PLAY:
            self.play(dt)
        elif self.state == HIT and self.since >= PAUSE:  # the links that are left, as one crawler from the top
            self.arrive(sum(map(len, self.crawlers)))
            self.state, self.since = PLAY, 0.0

    def play(self, dt):
        self.crept += self.speed * dt
        while self.crept >= 1:
            self.crept -= 1
            self.crawl()
            if self.caught():
                return self.touched()
        self.fire_in -= dt
        if self.fire_in <= 0:  # a shot, from the pixel above the shooter's tip
            self.fire_in += SHOT_EVERY
            x, y = self.box()
            self.shots.append([x + SHOOTER_W // 2, float(y - SHOT_H)])
        self.fly(dt)
        self.snare_in -= dt
        if self.snare is None and self.snare_in <= SNARE_WARN:  # the snare shows: round where the shooter is now, and all of it on the screen
            x, y = self.box()
            self.snare = [min(max(x - (SNARE - SHOOTER_W) // 2, 0), W - SNARE), min(y - (SNARE - SHOOTER_H) // 2, H - SNARE)]
        elif self.snare_in < -SNARE_SHUT:  # it has been shut long enough
            self.snare, self.snare_in = None, self.rng.uniform(*SNARE_EVERY)
        if self.caught():
            self.touched()

    def crawl(self):  # every crawler a cell on
        # ponytail: a whole cell at a time, so at 12 cells a second it is seen to hop. For a glide every link would be drawn between cells every frame: some 30 requests where there are 4
        # ponytail: two crawlers know nothing of each other: they cross, and where they do the cell shows one of them. To turn at each other, the head would look in `body` as it looks in `stones`
        for links in self.crawlers:
            c, r, d = links[0]
            if 0 <= c + d < COLS and (c + d, r) not in self.stones:
                head = (c + d, r, d)
            else:  # a wall or a stone in its way: down a row and back the other way (a stone there is eaten: mapped()); past the bottom, in again at the top
                head = (c, (r + 1) % ROWS, -d)
                if head[1] >= NEAR:
                    self.feel("drop")
            links.insert(0, head)  # (and every link is where the one before it was)
            links.pop()
        self.mapped()

    def fly(self, dt):  # the shots dt further up, in moves of a cell at the most, so that none steps over what is in its way; one goes when it meets something or leaves the field's top
        n = int(SHOT_SPEED * dt / CELL) + 1
        for shot in self.shots[:]:
            for i in range(n + 1):  # (looked at where it is, too: a link may have come to it)
                shot[1] -= SHOT_SPEED * dt / n if i else 0.0
                if shot[1] < FIELD_Y or self.hit((shot[0] // CELL, int(shot[1] - FIELD_Y) // CELL)):
                    self.shots.remove(shot)
                    break

    def hit(self, cell):
        """A shot is in a cell -> whether something there stopped it. A link turns to stone, and what was before it and
        behind it are crawlers of their own from then on (the one behind has the stone in its way at once, and turns)."""
        for n, links in enumerate(self.crawlers if cell in self.body else ()):  # ponytail: every link is looked at, a dozen at the most; with longer crawlers `body` would say which and where
            for i, link in enumerate(links):
                if link[:2] == cell:
                    self.crawlers[n:n + 1] = [part for part in (links[:i], links[i + 1:]) if part]
                    self.stones[cell] = STONE
                    self.mapped()  # (which eats the stone again if another crawler is crossing there)
                    if len(self.stones) > STONES_MOST:  # the oldest crumbles for it: the light
                        self.dirty.add(next(iter(self.stones)))
                        del self.stones[next(iter(self.stones))]
                    self.score += LINK_SCORE
                    self.feel("shot")
                    if not self.crawlers:  # that was the last link: the next crawler, faster
                        self.level, self.score = self.level + 1, self.score + LEVEL_SCORE
                        self.arrive(self.length)
                    return True
        if cell in self.stones:  # a stone: cracked, or gone
            self.stones[cell] -= 1
            if not self.stones[cell]:
                del self.stones[cell]
                self.score += STONE_SCORE
            self.dirty.add(cell)
            return True
        return False

    def caught(self):  # whether a link, or a snare that has shut, is on the shooter: on its inner 3 x 2, so a pixel all round is forgiven
        x, y = self.box()
        if any(((x + dx) // CELL, (y + dy - FIELD_Y) // CELL) in self.body for dx in (1, 3) for dy in (1, 2)):
            return True
        s = self.snare
        return bool(s and self.snare_in <= 0 and s[0] - 3 <= x < s[0] + SNARE - 1 and s[1] - 2 <= y < s[1] + SNARE - 1)

    def touched(self):  # a life goes: nothing moves for PAUSE, or, with none left, until a new game
        self.lives -= 1
        self.shots, self.snare, self.snare_in = [], None, self.rng.uniform(*SNARE_EVERY)
        self.state, self.since = (HIT if self.lives else OVER), 0.0
        self.feel("touched")


# ---- the app ----
class App:
    def __init__(self, timed=False):
        self.d = d = display.Display()
        screen = d.screen()
        # As bricks.py's window: no window manager's, the whole screen, raised once. deskd.py takes such a window for
        # an app that has the screen and puts its arrow in the corner. The pointer is heard wherever it is.
        self.win = win = screen.root.create_window(0, 0, W, H, 0, screen.root_depth, X.InputOutput, X.CopyFromParent, background_pixel=0, override_redirect=True,
                                                   event_mask=X.ExposureMask | X.KeyPressMask | X.ButtonPressMask | X.PointerMotionMask | X.FocusChangeMask)
        win.set_wm_name("Crawl")
        win.set_wm_class("crawl", "Crawl")
        win.change_property(d.intern_atom("_HUBBA_NO_DWELL"), Xatom.CARDINAL, 32, [1])  # the shooter held still is not a click
        self.font, self.gcs = d.open_font("5x7"), {}  # (a gc for each colour, made when it is first drawn with)
        self.begin(Game(length=min(max(1, int(os.environ.get("CRAWL_LINKS") or LENGTH)), LENGTH)))  # ponytail: a CRAWL_LINKS that is no number ends the app in Python's own words (it is for trying, not for playing)
        self.viewable, self.focused, self.asked = False, False, 0.0  # the window has shown; the keys are ours; when they were last asked for
        self.timed, self.clock, self.clicks = timed, [0.0, 0, 0.0, 0.0], 0  # --time: since when; frames; seconds in them; the longest. The clicks asked for
        self.alive = True
        self.keys = {XK.XK_Escape: "leave", XK.XK_q: "leave", XK.XK_Return: "press", XK.XK_KP_Enter: "press", XK.XK_space: "press"}
        win.map()
        win.configure(stack_mode=X.Above)  # (once: deskd.py's arrow raises itself over whatever covers it, and two that do would never rest)

    def begin(self, game):  # what the drawing needs, and no X (check() draws without one)
        self.game, self.state = game, game.state  # (state: the game's as it was last drawn)
        self.shown = self.nothing()  # what the window shows of the game: draw() draws what differs

    @staticmethod
    def nothing():
        return {"snare": None, "shots": None, "shooter": None, "score": None, "lives": None, "words": ("", "")}

    # -- drawing: all of it goes through boxes(), text() and clear() (check() has its own of the three) --
    def gc(self, colour):
        if colour not in self.gcs:
            self.gcs[colour] = self.win.create_gc(foreground=colour, background=0, font=self.font, graphics_exposures=False)
        return self.gcs[colour]

    def boxes(self, colour, boxes):  # (one request, however many)
        if boxes:
            self.win.poly_fill_rectangle(self.gc(colour), boxes)

    def text(self, colour, x, y, text):
        self.win.image_text(self.gc(colour), x, y, text)

    def clear(self):
        self.win.clear_area()

    def draw(self):
        """What differs between the game and what the window shows of it. First what lay over the cells and has
        moved is taken off; then the cells that changed, or lay under that; then what lies over them, where it
        is now: all of it again if anything under it was drawn, else only what moved."""
        g, s = self.game, self.shown
        if g.state != self.state:
            was, self.state = self.state, g.state
            if g.state == PLAY and was in (READY, OVER):  # the first game or a new one: from a black screen (the words go, the stones are others)
                return self.repaint()
        over = {"snare": None, "shots": None, "shooter": None}  # what lies over the cells: a colour and its boxes, drawn in this order
        if g.snare and (g.snare_in <= 0 or int(g.snare_in / BLINK) % 2 == 0):  # (it blinks until it shuts)
            over["snare"] = (RED, placed(RING, *g.snare))
        if g.shots:
            over["shots"] = (WHITE, [(x, int(y), 1, SHOT_H) for x, y in g.shots])
        if g.state in (READY, PLAY) or (g.state == HIT and int(g.since / BLINK) % 2):  # (it blinks while a life goes; with none left it is gone)
            over["shooter"] = (GREEN, placed(SHOOTER, *g.box()))
        black = [box for key, thing in over.items() if s[key] and s[key] != thing for box in s[key][1]]
        for x, y, w, h in black:  # the cells under what is taken off: what stands in them is drawn again
            for cell in ((c, r) for c in range(x // CELL, (x + w - 1) // CELL + 1) for r in range((y - FIELD_Y) // CELL, (y + h - 1 - FIELD_Y) // CELL + 1)):
                if cell in g.body or cell in g.stones:
                    g.dirty.add(cell)
        fresh = {}  # colour -> boxes
        for c, r in g.dirty:
            black.append((c * CELL, FIELD_Y + r * CELL, SIZE, SIZE))
            kind = g.body.get((c, r)) or g.stones.get((c, r))
            if kind:
                fresh.setdefault(SHAPES[kind][0], []).extend(placed(SHAPES[kind][1], c * CELL, FIELD_Y + r * CELL))
        g.dirty.clear()
        self.boxes(0, black)
        for colour, boxes in fresh.items():
            self.boxes(colour, boxes)
        for key, thing in over.items():
            if thing and (black or thing != s[key]):
                self.boxes(*thing)
        s.update(over)
        if g.score != s["score"]:
            s["score"] = g.score
            self.text(WHITE, 17, 10, str(g.score % 1000000))
        if g.lives != s["lives"]:  # the lives left, as dots in the top right corner
            s["lives"] = g.lives
            self.boxes(0, [(W - 5 * LIVES - 1, 4, 5 * LIVES + 1, 5)])
            self.boxes(GREEN, [(W - 5 * (i + 1), 5, 3, 3) for i in range(g.lives)])
        words = ("CRAWL", "TAP TO PLAY") if g.state == READY else ("GAME OVER", "TAP TO PLAY" if g.since >= WAIT else "") if g.state == OVER else ("", "")
        for i, colour in enumerate((YELLOW if g.state == READY else RED, WHITE)):  # (they stand over the stones, and go only with a black screen)
            if words[i] and words[i] != s["words"][i]:
                self.text(colour, (W - 5 * len(words[i])) // 2, WORDS_Y + 12 * i, words[i])
        s["words"] = words

    def repaint(self):  # all of the window
        self.clear()
        self.shown = self.nothing()
        self.game.dirty = set(self.game.stones) | set(self.game.body)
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
        elif e.type == X.ButtonPress:
            if e.detail == 1:
                g.point(e.event_x, e.event_y)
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
                for kind in g.events:
                    click(CLICKS[kind])
                self.clicks += len(g.events)
                g.events.clear()
                self.draw()
                if self.timed:
                    c, t = self.clock, time.monotonic()
                    if c[1] == 0:
                        c[0] = now
                    c[1:] = c[1] + 1, c[2] + t - now, max(c[3], t - now)
                    if t - c[0] >= 1.0:
                        print(f"{c[1] / (t - c[0]):5.1f} frames/s  {1e3 * c[2] / c[1]:5.2f} ms a frame  the longest {1e3 * c[3]:5.2f} ms  {g.state}  level {g.level}  links {len(g.body)}  "
                              f"crawlers {len(g.crawlers)}  stones {len(g.stones)}  shots {len(g.shots)}  score {g.score}  lives {g.lives}  clicks {self.clicks}", file=sys.stderr, flush=True)
                        self.clock = [0.0, 0, 0.0, 0.0]
            d.flush()
            if self.alive and not d.pending_events():  # asleep until X says something or the next frame is due; with the game over, a second at a time
                resting = g.state == OVER and g.since > WAIT + 1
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
    rng, felt = random.Random(3), {}  # (felt: game -> when each of its clicks was wished for, in every game that run() steps)

    def run(g, seconds, dt=FRAME, until=lambda g: False):  # stepped that long, or until something is so -> whether it came to be
        for _ in range(int(seconds / dt)):
            n = len(g.events)
            g.step(dt)
            felt.setdefault(g, []).extend([g.now] * (len(g.events) - n))
            assert all(g.crawlers) and all(0 <= c < COLS and 0 <= r < ROWS and d in (-1, 1) for links in g.crawlers for c, r, d in links)  # no crawler without a link, every link in the field
            assert set(g.body) == {link[:2] for links in g.crawlers for link in links} and len(g.body) <= g.length and not g.body.keys() & g.stones.keys()
            assert len(g.stones) <= STONES_MOST and set(g.stones.values()) <= {CRACKED, STONE} and len(g.shots) <= SHOTS_MOST  # never more stones or shots than the light allows
            assert SHOOTER_W / 2 <= g.x <= W - SHOOTER_W / 2 and ZONE_Y + SHOOTER_H / 2 <= g.y <= H - SHOOTER_H / 2 and (g.lives == 0) == (g.state == OVER)  # the shooter never leaves its rows
            if until(g):
                return True
        return False

    def bare(*crawlers, stones=()):  # a game in play with only these crawlers and these whole stones, no shot and no snare but the ones put there, the shooter in the bottom right corner
        g = Game(rng)
        g.state, g.stones, g.crawlers = PLAY, dict.fromkeys(stones, STONE), [list(links) for links in crawlers]
        g.x, g.y = g.goal = [W - SHOOTER_W / 2, H - SHOOTER_H / 2]
        g.fire_in = g.snare_in = 1e9
        g.mapped(), g.dirty.clear()
        return g

    def row(c, r, d, n):  # a crawler of n links lying in a row, its head at column c and going d
        return [(c - d * i, r, d) for i in range(n)]

    # the shapes fit their places, the field fits the screen under the top row, the words stand clear of the shooter's rows
    assert all(x + w <= SIZE and y + h <= SIZE for _, boxes in SHAPES.values() for x, y, w, h in boxes) and [lit(SHAPES[k][1]) for k in (CRACKED, STONE, LINK, HEAD)] == [6, 12, 12, 16]
    assert COLS * CELL == W and FIELD_Y >= TOP and ZONE_Y == 130 and WORDS_Y + 13 < ZONE_Y and lit(SHOOTER) == 12 and lit(RING) == 32 and SHOTS_MOST == 3
    # the light: what can be lit at the most, summed, is under 15 % of the screen (the pictures themselves are counted further down)
    assert LIT_MOST == 100 * 12 + 12 * 16 + 12 + 3 * 3 + 32 + 210 + 27 + 700 == 2382 and LIT_MOST / (W * H) <= 0.15
    # the clicks: a pattern is six numbers at the most, each 60 ms at the most, and over before the next can come
    assert all(len(p.split()) <= 6 and all(1 <= int(n) <= 60 for n in p.split()) and sum(map(int, p.split())) < 1000 * (PAUSE if kind == "touched" else CLICK_GAP) for kind, p in CLICKS.items())

    # a new game: the name shows and nothing moves until a touch. The stones scattered, none in the top row or the shooter's; a crawler of twelve along the top. Begun, it fires by itself, upwards
    g = Game(rng)
    was = [list(links) for links in g.crawlers]
    assert (g.state, g.lives, g.score, g.level, len(g.stones), len(g.crawlers), len(g.body)) == (READY, 3, 0, 1, STONES, 1, LENGTH) and list(g.body.values()).count(HEAD) == 1
    assert all(1 <= r < ROWS - ZONE for _, r in g.stones) and all(r == 0 for _, r in g.body) and not run(g, 2, until=lambda g: g.state != READY) and g.crawlers == was and not g.shots and not g.events
    g.press()
    assert g.state == PLAY and run(g, 2, until=lambda g: g.shots) and g.crawlers != was and g.shots[0][0] == W // 2 and g.shots[0][1] < g.box()[1]

    # the crawler at a wall: down a row and back the other way, every link through the cell the one before it left; past the bottom row, in again at the top
    g = bare(row(COLS - 2, 5, 1, 4))
    g.step(1.001 / g.speed)  # (a cell takes 1 / speed seconds)
    assert g.crawlers[0] == row(COLS - 1, 5, 1, 4)
    g.crawl()
    assert g.crawlers[0] == [(COLS - 1, 6, -1)] + row(COLS - 1, 5, 1, 3)
    g.crawl(), g.crawl(), g.crawl()
    assert g.crawlers[0] == row(COLS - 4, 6, -1, 4) and not g.events  # (far above the shooter: nothing felt)
    g = bare(row(0, 7, -1, 3), row(0, ROWS - 1, -1, 2))
    g.crawl()
    assert g.crawlers == [[(0, 8, 1), (0, 7, -1), (1, 7, -1)], [(0, 0, 1), (0, ROWS - 1, -1)]] and not g.events
    # at a stone: the same, and a stone it comes down on is eaten
    g = bare(row(3, 5, 1, 3), stones=[(4, 5), (3, 6)])
    g.crawl()
    assert g.crawlers[0] == [(3, 6, -1), (3, 5, 1), (2, 5, 1)] and g.stones == {(4, 5): STONE} and (3, 6) in g.dirty
    g.crawl()
    assert g.crawlers[0][0] == (2, 6, -1) and g.body == {(2, 6): HEAD, (3, 6): LINK, (3, 5): LINK}
    # a row come down near the shooter is felt, one further up is not; two at once are one click
    g = bare(row(0, NEAR - 1, -1, 2), row(COLS - 1, NEAR - 1, 1, 2), row(0, NEAR - 2, -1, 2))
    g.crawl()
    assert [links[0][1] for links in g.crawlers] == [NEAR, NEAR, NEAR - 1] and g.events == ["drop"]

    # a link shot: a stone where it was, and two crawlers; the one behind turns at the stone
    g = bare(row(10, 5, 1, 6))
    assert g.hit((8, 5)) and g.crawlers == [row(10, 5, 1, 2), row(7, 5, 1, 3)] and g.stones == {(8, 5): STONE} and (8, 5) in g.dirty
    assert g.events == ["shot"] and g.score == LINK_SCORE and g.body == {(10, 5): HEAD, (9, 5): LINK, (7, 5): HEAD, (6, 5): LINK, (5, 5): LINK}
    g.crawl()
    assert g.crawlers == [row(11, 5, 1, 2), [(7, 6, -1), (7, 5, 1), (6, 5, 1)]]
    # the head or the tail shot: one crawler, a link shorter, and never one without links; shot in the middle of a turn: each part knows its own way
    g = bare(row(10, 5, 1, 3))
    assert g.hit((10, 5)) and g.crawlers == [row(9, 5, 1, 2)] and g.body[(9, 5)] == HEAD and g.hit((8, 5)) and g.crawlers == [[(9, 5, 1)]] and not g.hit((20, 20))
    g = bare([(COLS - 1, 6, -1), (COLS - 1, 5, 1), (COLS - 2, 5, 1)])
    assert g.hit((COLS - 1, 5)) and g.crawlers == [[(COLS - 1, 6, -1)], [(COLS - 2, 5, 1)]]
    g.crawl()
    assert g.crawlers == [[(COLS - 2, 6, -1)], [(COLS - 2, 6, -1)]] and g.body == {(COLS - 2, 6): HEAD}  # (they cross: one cell, one picture)
    # by shots that fly, in frames as long as a twentieth of a second: each meets the first thing in its way and steps over nothing. A stone cracked; gone, with nothing felt; a link; a miss, which leaves by the top
    g = bare(row(10, 5, 1, 6), stones=[(8, 20)])
    g.speed = 0.0
    for x, stones, crawlers, score, events in ((42, {(8, 20): CRACKED}, 1, 0, []), (42, {}, 1, 1, []), (42, {(8, 5): STONE}, 2, 11, ["shot"]), (100, {(8, 5): STONE}, 2, 11, ["shot"])):
        g.shots, since = [[x, 150.0]], g.now
        assert run(g, 2, dt=0.05, until=lambda g: not g.shots) and (g.stones, len(g.crawlers), g.score, g.events) == (stones, crawlers, score, events) and (g.now - since > 0.7) == (x == 100)

    # the last link shot: the next crawler, whole, along the top, faster; and no faster than FASTEST however far it goes
    g = bare([(5, 5, 1)])
    assert g.hit((5, 5)) and g.level == 2 and g.crawlers in ([row(LENGTH - 1, 0, 1, LENGTH)], [row(COLS - LENGTH, 0, -1, LENGTH)]) and abs(g.speed - SPEED * FASTER) < 1e-9
    assert g.score == LINK_SCORE + LEVEL_SCORE and g.stones == {(5, 5): STONE} and g.events == ["shot"] and g.state == PLAY
    g.level = 40
    g.arrive(LENGTH)
    assert g.speed == SPEED * FASTEST
    # never more stones than STONES_MOST: the oldest crumbles for the one a shot link leaves
    g = bare(row(10, 5, 1, 3), stones=[(c, r) for r in range(8, 12) for c in range(25)])
    assert len(g.stones) == STONES_MOST and g.hit((9, 5)) and len(g.stones) == STONES_MOST and (9, 5) in g.stones and (0, 8) not in g.stones and (0, 8) in g.dirty

    # a link on the shooter: a life goes, once, however long the link stays, and the links left come again from the top. After three the game is over: nothing moves until a touch, which is a new game, begun at once
    g = bare(row(22, ROWS - 1, 1, 3))  # (along the bottom row, towards the shooter in the corner)
    for left in (2, 1, 0):
        assert run(g, 2, until=lambda g: g.lives == left) and g.events == ["touched"] * (3 - left) and g.state == (HIT if left else OVER) and g.crawlers == [row(COLS - 1, ROWS - 1, 1, 3)]
        g.press()  # (too soon to be a new game: the touch that was playing)
        assert not run(g, PAUSE - 0.1, until=lambda g: g.state != (HIT if left else OVER) or g.lives != left or g.crawlers != [row(COLS - 1, ROWS - 1, 1, 3)]) and g.caught()
        if left:
            assert run(g, 0.2, until=lambda g: g.state == PLAY) and g.lives == left and [len(links) for links in g.crawlers] == [3] and g.crawlers[0][0][1] == 0
            g.crawlers = [row(COLS - 2, ROWS - 1, 1, 3)]
            g.mapped()
    g.press()
    assert (g.state, g.lives, g.score, g.level, len(g.stones), len(g.body)) == (PLAY, 3, 0, 1, STONES, LENGTH)

    # the snare: round the shooter where it is, blinking for a second, then shut. A shooter still in it loses a life; one that has left does not
    for leaves in (False, True):
        g = bare(row(5, 2, 1, 3))
        g.speed, g.snare_in = 0.0, SNARE_WARN
        g.step(FRAME)
        assert g.snare == [W - SNARE, H - SNARE] and not g.caught()  # (all of it on the screen, the shooter within; it does nothing yet)
        if leaves:
            g.point(W - 20, H)  # (a dozen pixels to the side is out of it)
            assert not run(g, SNARE_WARN + SNARE_SHUT + 0.1, until=lambda g: g.lives < 3) and g.snare is None and g.snare_in > SNARE_EVERY[0] - 1 and not g.events
        else:
            assert not run(g, SNARE_WARN - 0.1, until=lambda g: g.lives < 3) and run(g, 0.2, until=lambda g: g.lives < 3) and g.events == ["touched"] and g.snare is None

    # the shooter and the pointer: under it, SLACK behind, in its rows only; a pointer that trembles moves nothing once the middle of it is found; the wheel: all of the step; every corner reached and not passed
    g = Game(rng)
    g.point(60, 20), run(g, 0.5)
    assert (g.x, g.y) == (63.0, ZONE_Y + SHOOTER_H / 2)  # (it came from the right; the pointer is far above its rows)
    for n in range(300):
        g.point(60 + rng.randint(-2, 2), 140 + rng.randint(-2, 2)), g.step(FRAME)
        rest = g.box() if n < 200 else rest
        assert n < 200 or (g.box() == rest and abs(g.x - 60) <= 1 and abs(g.y - 140) <= 1)
    g.nudge(-WHEEL), run(g, 0.3)
    assert g.box() == (rest[0] - WHEEL, rest[1])
    g.point(-50, 500), run(g, 0.5)
    assert g.box() == (0, H - SHOOTER_H)
    g.point(500, -50), run(g, 0.5)
    assert g.box() == (W - SHOOTER_W, ZONE_Y)

    # the clicker's file: lines are added, what was there stays; no folder is no error
    path = os.path.join(os.environ.get("TMPDIR", "/tmp"), f"crawl-check-{os.getpid()}")
    with open(path, "w") as f:
        f.write("re-init panel\n")
    click(CLICKS["shot"], path), click(CLICKS["touched"], path), click(CLICKS["drop"], path + "/none/say")
    with open(path) as f:
        assert f.read() == "re-init panel\nclick 12\nclick 40 30 40 30 40\n"
    os.remove(path)

    # ---- the drawing, with no X: the App's own draw(), its three ways to draw painting a picture kept here ----
    class Dry(App):
        def __init__(self, game):
            self.px, self.asked_for = {}, 0  # pixel -> colour, the lit ones only; how many requests X would have had
            self.begin(game)
            self.repaint()

        def boxes(self, colour, boxes):
            self.asked_for += bool(boxes)
            for x, y, w, h in boxes:
                assert 0 <= x and x + w <= W and 0 <= y and y + h <= H and w > 0 and h > 0, (x, y, w, h)  # nothing is drawn off the screen
                for at in ((i, j) for i in range(x, x + w) for j in range(y, y + h)):
                    self.px.pop(at, None) if colour == 0 else self.px.update({at: colour})

        def text(self, colour, x, y, text):  # (a letter's whole box lit, 5 x 7: more than the letter, as the sum has it)
            self.boxes(colour, [(x, y - 6, 5 * len(text), 7)])

        def clear(self):
            self.px.clear()

        def same_as_new(self):  # the picture made drawing by drawing is the picture drawn anew: nothing left behind, nothing bitten out. And nothing in deskd.py's corner
            seen = dict(self.px)
            self.repaint()
            assert self.px == seen and not any(x < 17 and y < TOP for x, y in seen), (self.game.state, sorted(set(seen.items()) ^ set(self.px.items()))[:8])

    # games played by a pointer that wanders (and at times stays, for the crawlers and the snare to have it), drawn every frame
    most, seen, frames, asked = 0, set(), 0, 0
    for length in (LENGTH, 5, 2):
        g = Game(rng, length=length)
        screen, to = Dry(g), [60.0, 150.0]
        assert screen.px[(W // 2, WORDS_Y - 3)] == YELLOW and screen.px[(W // 2, WORDS_Y + 9)] == WHITE and {GREEN, ORANGE, BLUE} <= set(screen.px.values())  # the name, and all else
        for n in range(6000):
            if n % 40 == 39:
                g.press()
            if n % 150 < 100:
                to = [min(max(to[0] + rng.uniform(-6, 6), 0), W), min(max(to[1] + rng.uniform(-4, 4), 100), H)]
                g.point(*to)
            run(g, FRAME)
            g.events.clear()
            was, screen.asked_for = screen.state, 0
            screen.draw()
            assert screen.asked_for <= (0 if g.state == OVER and g.since > WAIT + 0.1 else 8) or was != g.state, screen.asked_for  # a frame is a few requests, and none once the game is over (a state just changed may be a black screen and all of it anew)
            most, frames, asked = max(most, len(screen.px)), frames + 1, asked + screen.asked_for
            seen.add((g.state, g.level > 1, bool(g.snare)))
            if n % 23 == 0:
                screen.same_as_new()
    assert {s[0] for s in seen} == {READY, PLAY, HIT, OVER} and (PLAY, True, True) in seen and most <= LIT_MOST  # (all of it was come through: lives lost, games over and begun again, levels cleared, snares)

    # the fullest pictures there can be: every stone whole, every link a head, shots, a snare shut, six digits; then the same with the game over and its words
    g = bare(*[[(2 * i + 1, 2, 1)] for i in range(LENGTH)], stones=[(c, r) for r in (4, 6, 8, 10) for c in range(25)])
    g.shots, g.snare, g.snare_in, g.score = [[60, 20.0 + 30 * i] for i in range(SHOTS_MOST)], [20, 140], 0.0, 987654
    g.x, g.y = g.goal = [100.0, 150.0]
    screen = Dry(g)
    full = len(screen.px)
    assert full == 100 * 12 + 12 * 16 + 12 + 3 * 3 + 32 + 210 + 27 == LIT_MOST - 700
    g.touched(), g.touched(), g.touched(), g.step(WAIT + 0.1), screen.draw()
    over = len(screen.px)
    assert g.state == OVER and over == 100 * 12 + 12 * 16 + 210 + 700 <= LIT_MOST and max(full, over, most) / (W * H) <= 0.15 and screen.px[(W // 2, WORDS_Y - 3)] == RED
    screen.same_as_new()

    # a level cleared by play: a pointer kept under the lowest head, low in its rows, and out of a snare; then the next crawler, faster
    def played(g):
        c, r, d = max((links[0] for links in g.crawlers), key=lambda link: link[1])
        g.point(g.snare[0] + (24 if g.snare[0] < W / 2 else -16) if g.snare else c * CELL + 2 + 3 * d, H)
        return g.level == 2
    g = Game(rng)
    g.press()
    assert run(g, 600, until=played) and g.score >= LENGTH * LINK_SCORE + LEVEL_SCORE and abs(g.speed - SPEED * FASTER) < 1e-9 and len(g.body) == LENGTH, (g.state, g.lives, g.score)
    # the clicks, over all of the above: never more than eight in any second of a game
    assert sum(map(len, felt.values())) > 100 and all(b - a > 1.0 for times in felt.values() for a, b in zip(times, times[8:]))
    print(f"crawl.py: all of it passed. The most lit: {LIT_MOST} pixels by the sum, {100 * LIT_MOST / (W * H):.1f} % of the screen; in the pictures drawn, {full} in play at the fullest and {over} with the game over "
          f"({100 * max(full, over) / (W * H):.1f} %), {most} at the most in {frames} frames of wandering play, {asked / frames:.1f} requests a frame")


if __name__ == "__main__":
    check() if "--check" in sys.argv else main()
