#!/usr/bin/env python3
"""Paint: a drawing app that takes the whole 135 x 160 screen (README.md: the apps).

The screen is LEDs: bright colours on black glow, greys and dark colours go under, and a
white screen is a lot of current. So the canvas starts black, the app's own marks are white
or coloured on black, and the palette is the brightest colours. The first touch draws: the
tool at the start is the rainbow pen.

The pointer is mostly the magnet probe, which is not precise (listapp.py says how the
desktop's apps answer that). Here:

    the canvas     a touch draws at once, and what is drawn is joined from one place of the
                   pointer to the next, however fast it goes. A place far from the last
                   (JUMP) waits for the next one: the probe's fit jumps now and then, and a
                   jump there and back would be a spike across the picture (steady()).
    the bar        the top 16 rows: the way out (in the Light skin deskd.py's own arrow
                   stands there), then the tool, the colour, the brush (its size, and the
                   mirrors), undo, and the menu. Each is a TAP, a press and its release on
                   the same thing (listapp.touch). The bar gives way while a stroke is drawn
                   into its rows, and is back when the press is let go.
    the column     down the left edge five folders, a small picture each of what is chosen
                   in it now: the tool, the colour, the brush's size and mirrors, the soft
                   brush's feel, the menu (Kevin, 2026-12-13: "they should be like folders
                   on the left, where you hover over brush and it shows the brushes, feel
                   should show those options, color (on the left)"). The pointer held on one
                   opens its panel beside it (fly()): its tiles, and a top line that names
                   the tile the pointer is on. A tap on a tile chooses it and the panel
                   goes (the Feel's stays); so does the pointer off both for a moment, a
                   touch on the canvas, a key, or the wand that opened it gone. A tap on a
                   folder opens it at once. The column gives way to a stroke as the bar does.
    the soft brush the first of the tools. It lays colour OVER what is there, as
                   much of it as its opacity says, in a dab that is soft at its edge, and
                   what its opacity, width and hardness follow is the probe: how high it is
                   over the glass, how fast it goes, how far it leans (Hubba's `magnet`
                   file). As it comes: opacity by height (nothing from 15 mm up, all of it
                   on the glass: it draws as the wand comes down, with no touch needed; the
                   15 is the Feel screen's "Reach"),
                   width by speed (fast: thin), hardness by lean (upright: hard). Which
                   follows which is the Feel folder (and the Menu's "Feel"); choosing there
                   takes the soft brush, the only tool that has a feel. A mouse has none of the three:
                   it draws while pressed, full and hard. The server cannot lay one colour
                   over another, so these strokes are worked out here, on a copy of the
                   canvas, and put there (Soft, below).
    the screens    a tap on the bar's tool, colour, brush or menu shows a screen of big
                   tiles under the bar, which itself stays: Tools, Colours (the palette,
                   and a field of every hue from pale to dark), Brush (sizes; the mirrors:
                   left-right, up-down, four ways, a kaleidoscope of twelve), Menu (undo,
                   redo, clear, save, gallery, replay, leave), Gallery (the saved pictures,
                   six a page) and one picture of it (open, delete: a second tap). A tap on
                   a tile chooses it and the canvas is back; a tap on the bar's lit thing
                   is the way back without choosing. The bottom row names what the pointer
                   is on. Nothing is chosen by where the pointer merely is.

Other things that come as X events:
    the wheel      the drum. On the canvas a mark goes over the bar's things (tool, colour,
                   brush, undo, menu: DRUM), a thing a click, and shows for half a second (a
                   yellow box); on a screen it is the ring that marks a tile
    KP_Enter       the drum's push (../toy.h). On the canvas: the thing the mark is on, as a
                   tap on it, whether the mark still shows or not. On a screen: the ringed
                   tile, as a tap. (Kevin, 2026-12-25: "the wheel should scroll highlighting
                   through the toolbar items (with it highlighting for a half second) the
                   click should select that option". The brush's size, the wheel's on the
                   canvas until then, is the Brush screen's, and the keys - and =.)
    the ball       the trackball. While the canvas shows, with no folder open, it is not the
                   pointer: it chooses the colour, on a colour wheel, and the wand stays where
                   it paints (Kevin, 2026-12-26: "let the trackball in paint choose the color
                   on a color wheel, and flesh that out overninght"). Rolled left and right the
                   colour goes round the hues, 3 degrees a step (DIAL_DEG; a fast roll's steps
                   count for up to five each, so a flick crosses the wheel). Rolled up it goes
                   out to the rim, the hue at its strongest; down, in to the middle, which is
                   white. Not darker: on LEDs a dark colour is only a dim one, and a pale one
                   is as bright as any. The ball's press gives the wheel a dim middle instead
                   (the hue at a third of its strength, the Colours field's darkest), and the
                   next press the white one again. The wheel shows while the ball is rolled
                   and a second after (DIAL_S), small, in the corner of the canvas furthest
                   from the pointer: dots round the hues, a white box where the colour is and
                   a chip of it. The first step only brings it up. The colour is Paint's own
                   as one from the palette is: the chips in the bar and the column, the next
                   stroke (one being drawn keeps its colour), the pen in place of the rainbow
                   pen or the eraser. It comes as keys: KP_Left, KP_Right, KP_Up and KP_Down a
                   step, KP_Begin the press (deskd.py, the window's _HUBBA_BALL_KEYS). On a
                   screen and in a folder's panel the ball is the pointer, as everywhere.
    Return, space  on the canvas: the Tools screen. On a screen: the ringed tile, as a tap
    Escape         back: from a screen to the one before, from the canvas out of the app
    F1 F2 F3       undo, redo, the Colours screen
    a keyboard     z undo, y redo, c colours, t tools, b brush, m menu, s save, g gallery,
                   r replay, x or Delete clear, k the next mirror, - and = (or [ and ]) the
                   size, h the bar hidden or shown, the arrows move the ring, q leaves

The picture is kept: after every stroke it is written to FOLDER/.paint-now.png (beside,
synced, renamed over: whole() ), by a thread of its own, since the card takes 7 to 17 ms to
sync and now and then far longer. The app can be cut off at any moment (the Light skin's
arrow does, and the plug): the next start shows the picture again. The tool, colour and
size are NOT kept: a start with the eraser, or black, would look broken.
"Save" puts a copy in the same folder as paint-0001.png and so on (numbered, not dated:
the board has no clock that keeps time). The gallery shows any PNG that is there.

Undo is LEVELS pictures kept on the X server (a copy each: no bytes come over); it does not
reach back past the app's start. Beside them the strokes themselves are kept, as the points
the pointer gave: "Replay" draws the picture again from them, in 2 to 8 seconds, from the
last clearing (or the picture that was opened, or the one the app began with). A touch or
a key ends it.

A tilt sensor, if the board has one (the file /run/hubba/tilt: "x y z n", n the shakes
counted): a shake while the canvas shows clears it, the picture sliding off the way that is
down. Undo brings it back.

While the canvas shows, the window has the property _HUBBA_NO_DWELL: the desktop's
hold-still-to-click would plant dots. And _HUBBA_BALL_KEYS: the ball, above.

    python3 paint.py            DESK_SKIN=light: the corner is left to deskd.py's arrow
    python3 paint.py --check    the pure parts, without an X server
PAINT_FOLDER names another folder than ~/Pictures/hubba, HUBBA_RUN another than /run/hubba.
"""
import colorsys, functools, math, os, random, select, struct, sys, threading, time, zlib
from types import SimpleNamespace

from listapp import RAINBOW, touch  # the wordmark's colours, for the rule under the bar; and what a tap is

FOLDER = os.environ.get("PAINT_FOLDER") or os.path.expanduser("~/Pictures/hubba")
NOW = ".paint-now.png"  # the picture as it stands, in FOLDER (a dot name: not in the gallery, nor in the Files app)
TILT = os.environ.get("HUBBA_RUN", "/run/hubba") + "/tilt"
MAGNET = os.environ.get("HUBBA_RUN", "/run/hubba") + "/magnet"  # the probe as Hubba's fit has it: where it points, how high, which way its magnet leans
SIDE, SIDE_H = 14, 28  # the column's width, and a folder's cell of it: five under the bar
FLY_NOTE = 10  # the rows at the top of a folder's panel that name what the pointer is on
FLY_OPENS_S, FLY_CLOSES_S, FLY_GONE_S = 0.12, 0.4, 1.5  # the pointer on a folder this long opens it (a fit's jump across the column does not); off the folder and its panel this long, it closes; a wand that opened it, gone this long, the same (a lifted wand leaves the pointer where it was)
FEEL_FILE = ".paint-feel"  # in FOLDER: what the soft brush's opacity, width and hardness follow (kept: it is how the wand is held, not what is drawn)
FAR_MM = 15.0      # over the glass from which the soft brush leaves nothing, when its opacity (or what else) is by height: as it comes. The Feel screen's "Reach" sets it
# What is "fast" to it, pixels a second, and "all the way over", degrees from upright. By the hand: of 209 readings of
# Kevin's wand in use (2026-12-13, 23 s) half were under 35 pixels a second and nine in ten under 131, half leant under
# 10 degrees and nine in ten under 18. With these at 400 and 50, as they were, the width and the hardness hardly
# moved whatever they were set to follow ("the feel settings dont do anything").
SPEED_TOP = 200.0
LEAN_TOP = 30.0
FEELS, BYS, REACHES = ("opacity", "width", "hardness"), ("none", "height", "speed", "tilt"), ("8", "15", "25", "40")
FEEL = {"opacity": "height", "width": "speed", "hardness": "tilt", "reach": "15"}  # as it comes (reach: FAR_MM, in mm)
SOFT_DABS = 300    # a soft stroke is ended after so many dabs, and the next begun: a wand that hovers for a minute is not one stroke to undo, and the picture gets to the card meanwhile
BAR, CORNER, NOTE = 16, 14, 11  # the bar's rows; the corner deskd.py's arrow has in the Light skin; the rows of a screen's bottom line
KEYS_TAB = (15, 9)  # deskd.py's keyboard tab, always over the bottom right corner: nothing to tap is put under it
LEVELS = 16  # how many strokes back undo goes
JUMP = 30  # pixels from one place of the pointer to the next that are not drawn at once (steady())
TURN = 150  # pixels of rainbow pen to once round the hues
FPS = 30  # the replay's and the wipe's pictures a second
LOG_POINTS = 150000  # the strokes kept for the replay: more, and it begins again from the picture as it then is
WHITE, YELLOW, CYAN = 0xFFFFFF, 0xFFFF00, 0x00FFFF
PALETTE = [(0xFF0000, "Red"), (0xFF8000, "Orange"), (0xFFFF00, "Yellow"), (0x80FF00, "Lime"), (0x00FF00, "Green"),
           (0x00FF80, "Mint"), (0x00FFFF, "Cyan"), (0x0080FF, "Sky"), (0x0000FF, "Blue"), (0x8000FF, "Violet"),
           (0xFF00FF, "Magenta"), (0xFF0080, "Pink"), (0xFFC080, "Peach"), (0xFFFFFF, "White"), (0x000000, "Black")]  # (no greys: on the LEDs they go under)
TOOLS = [("brush", "Soft brush"), ("rainbow", "Rainbow pen"), ("pen", "Pen"), ("spray", "Spray can"), ("eraser", "Eraser"),
         ("line", "Line"), ("rect", "Box"), ("oval", "Oval"), ("fill", "Fill"),
         ("frect", "Filled box"), ("foval", "Filled oval"), ("pick", "Pick a colour up"), ("heart", "Hearts"),
         ("star", "Stars"), ("smiley", "Smileys"), ("flower", "Flowers"), ("spark", "Sparkles")]
STAMPS = {"heart": 0xFF2040, "star": YELLOW, "smiley": YELLOW, "flower": 0xFF60C0, "spark": CYAN}  # the stamps, and the colour of each one's picture on its tile
DRAGGED = ("line", "rect", "oval", "frect", "foval")  # the shapes: pulled out from where the press came down, shown as they are pulled
SIZES = (1, 2, 3, 4, 6, 8, 10, 12)  # the Brush screen's tiles (the wheel has every size from 1 to 12)
MIRRORS = [("off", "One brush"), ("lr", "Mirror left-right"), ("ud", "Mirror up-down"), ("four", "Four ways"), ("kal", "Kaleidoscope")]
DOES = [("undo", "Undo"), ("redo", "Redo"), ("clear", "Clear"), ("save", "Save"), ("gallery", "Gallery"), ("replay", "Replay"), ("feel", "Feel"), ("leave", "Leave")]  # (Feel: what the soft brush follows. The tile holds seven letters)
FOLDERS = ("tools", "colours", "brush", "feel", "menu")  # the column, from the top: a folder each, named as its screen is (SCREENS)
ON_BAR = ("tools", "colours", "brush", "undo", "menu")  # the bar's things after the corner, left to right
DRUM = ON_BAR  # ...which are what the drum's mark goes over, in that order (not the corner's way out: Back leaves)
MARK_S = 0.5  # how long the mark shows after the drum has moved it or its push has taken it


def drum_to(mark, way):  # the mark a click of the drum on, round at both ends
    return (mark + way) % len(DRUM)


# The colour wheel the ball turns (the docstring). `dial` in the names here: `wheel` is the drum's. A place on it is
# (the hue, 0 to 1 and round again; how far out from the middle, 0 to 1 at the rim; whether the middle is dim, not white).
DIAL_DEG = 3.0     # degrees round the hues, a step of the ball. Hubba counts a step for 1, 2, 3 or 5 the sooner it follows the last (../toy.h: speed()): a slow roll is 3 degrees a step, a flick's dozen steps half way round
DIAL_OUT = 1 / 16  # of the way between the middle and the rim, a step
DIAL_DIM = 0.35    # how much of its strength a hue keeps in a dim middle: what the Colours field's bottom row has (field()). Less goes under on the LEDs, and black is the palette's
DIAL_S = 1.0       # seconds the wheel still shows after the ball's last step
DIAL_R = 15        # the wheel's radius as it shows, pixels
DIAL_BOX = 2 * DIAL_R + 8  # the side of the black square it shows in: 38 (the wheel, the box round the colour's place at the rim, a pixel to spare; an even side: the wheel's dots, two by two, lie evenly about its middle)
DIAL_CLEAR = 20    # pixels: the pointer nearer the square than this, and the square goes to another corner


SCREENS = {"tools": "Tools", "colours": "Colours", "brush": "Brush size, mirrors", "menu": "Menu", "gallery": "Gallery", "detail": "", "feel": "Soft brush follows"}
UP = {"detail": "gallery", "gallery": "menu", "feel": "menu"}  # the screen Escape goes back to (any other: the canvas)
KEYS = {"Escape": "back", "q": "quit", "Return": "enter", "KP_Enter": "push", "space": "enter", "F1": "undo", "z": "undo", "F2": "redo", "y": "redo",
        "F3": "colours", "c": "colours", "t": "tools", "b": "brush", "m": "menu", "s": "save", "g": "gallery", "r": "replay", "x": "clear", "Delete": "clear",
        "k": "mirror", "h": "hide", "minus": "smaller", "bracketleft": "smaller", "equal": "bigger", "plus": "bigger", "bracketright": "bigger",
        "Left": (-1, 0), "Right": (1, 0), "Up": (0, -1), "Down": (0, 1),
        "KP_Left": ("ball", -1, 0, 0), "KP_Right": ("ball", 1, 0, 0), "KP_Up": ("ball", 0, -1, 0), "KP_Down": ("ball", 0, 1, 0), "KP_Begin": ("ball", 0, 0, 1)}  # an X key's name -> what it does (the ball's: a step right, a step down, a press: turn())
SIXTHS = [(math.cos(k * math.pi / 3), math.sin(k * math.pi / 3)) for k in range(6)]  # the kaleidoscope's turns


# ---- colours ----
def rgb(r, g, b):  # three shares of 1 as 0xRRGGBB
    return round(r * 255) << 16 | round(g * 255) << 8 | round(b * 255)


def hue(h):  # a hue (0 to 1, and round again) at its brightest
    return rgb(*colorsys.hsv_to_rgb(h % 1.0, 1.0, 1.0))


def field(u, v):
    """The colour at a place of the Colours screen's field, u across and v down, each 0 to 1:
    the hue across; down from pale, through the pure colour in the middle, to dark."""
    return rgb(*colorsys.hsv_to_rgb(u % 1.0, min(1.0, 0.4 + 1.2 * v), 1.0 if v < 0.5 else 1.65 - 1.3 * v))


# ---- the colour wheel (the ball's) ----
def dial_colour(dial):
    """The colour at a place of the wheel: at the rim the hue at its strongest; toward the middle paler, to white;
    or, the middle dim, darker, to DIAL_DIM of its strength. Never pale and dark at once: that is a grey, and on
    the LEDs goes under."""
    h, out, dim = dial
    return rgb(*colorsys.hsv_to_rgb(h % 1.0, 1.0, DIAL_DIM + (1 - DIAL_DIM) * out)) if dim else rgb(*colorsys.hsv_to_rgb(h % 1.0, out, 1.0))


def dial_of(colour, dial):
    """Where the wheel stands for the colour that is chosen: where it stood (`dial`), if that colour is the one it
    gave there (so white keeps its hue, and comes out again where it went in); for one chosen elsewhere (the
    palette, the field, the dropper) the place nearest it."""
    if dial_colour(dial) == colour:
        return dial
    h, s, v = colorsys.rgb_to_hsv((colour >> 16) / 255, (colour >> 8 & 255) / 255, (colour & 255) / 255)
    return (h, s, False) if v and v >= s else (h, max(0.0, (v - DIAL_DIM) / (1 - DIAL_DIM)), True)


def dial_turn(dial, dx, dy, pushes=0):
    """The wheel's place after the ball's steps, dx to the right and dy down, and so many presses of it: round the
    hues and round again; out as far as the rim (up) and in as far as the middle (down); a press, the other middle."""
    h, out, dim = dial
    return (h + dx * DIAL_DEG / 360) % 1.0, min(1.0, max(0.0, out - dy * DIAL_OUT)), dim != bool(pushes % 2)


def dial_picture(dial):
    """The wheel as it shows, in a black square DIAL_BOX a side: {(x, y): colour} of the pixels lit. Dots, not a
    disc (the light: the screen is LEDs on a weak supply): 24 round the rim, the hues at their strongest, red at
    the top and on clockwise; 12 half way in and one in the middle, what lies that way; a white box about the place
    the colour is at, the colour in it; and a chip of the colour in the square's corner, which a round wheel leaves free."""
    h, out, dim = dial
    lit = {}

    def dot(turn, share, colour, n):  # n x n pixels about the place `turn` of the way round from the top, `share` of the radius out
        # (as many pixels from the middle one way as its like is the other, whichever side it is on: round() does that, once sin's and cos's last places are off it)
        x, y = round(round(share * DIAL_R * math.sin(2 * math.pi * turn), 6)), round(round(-share * DIAL_R * math.cos(2 * math.pi * turn), 6))
        lit.update((((DIAL_BOX - n) // 2 + x + i, (DIAL_BOX - n) // 2 + y + j), colour) for i in range(n) for j in range(n))

    for share, count, n in ((1.0, 24, 2), (0.5, 12, 1)):
        for k in range(count):
            dot(k / count, share, dial_colour((k / count, share, dim)), n)
    dot(0, 0, dial_colour((h, 0.0, dim)), 2)
    dot(h, out, WHITE, 5)
    dot(h, out, dial_colour(dial), 3)
    lit.update(((i, j), dial_colour(dial)) for i in range(5) for j in range(5))
    return lit


def dial_place(at, x, y, W, H):
    """Where the wheel's square stands (its top left) with the pointer at x, y: in the corner of the canvas furthest
    from it, so not under the wand nor the hand that holds it; and once it shows (`at`) it stays, for as long as
    the pointer keeps DIAL_CLEAR pixels off it."""
    if at is not None and not (at[0] - DIAL_CLEAR <= x < at[0] + DIAL_BOX + DIAL_CLEAR and at[1] - DIAL_CLEAR <= y < at[1] + DIAL_BOX + DIAL_CLEAR):
        return at
    return W - DIAL_BOX - 2 if x < (SIDE + W) // 2 else SIDE + 2, H - DIAL_BOX - 2 if y < (BAR + H) // 2 else BAR + 2


# ---- where a brush draws ----
def mirrors(mirror, x, y, W, H):
    """A point and its copies under a mirror, the point itself first. "kal" is twelve: six
    turns about the middle, each with its mirror image (the copies that fall off the screen
    are the server's to clip)."""
    if mirror == "lr":
        return [(x, y), (W - 1 - x, y)]
    if mirror == "ud":
        return [(x, y), (x, H - 1 - y)]
    if mirror == "four":
        return [(x, y), (W - 1 - x, y), (x, H - 1 - y), (W - 1 - x, H - 1 - y)]
    if mirror == "kal":
        cx, cy = (W - 1) / 2, (H - 1) / 2
        turned = [((x - cx) * c - (y - cy) * s, (x - cx) * s + (y - cy) * c) for c, s in SIXTHS]
        return [p for dx, dy in turned for p in ((round(cx + dx), round(cy + dy)), (round(cx - dx), round(cy + dy)))]
    return [(x, y)]


def outline(tool, x0, y0, x1, y1):
    """The points of a shape pulled from x0, y0 to x1, y1, joined in their order: a line; a
    box, ending where it began; an oval, as a polygon of many corners (so that a mirror can
    turn it: the server's own ovals only stand upright)."""
    if tool == "line":
        return [(x0, y0), (x1, y1)]
    if tool in ("rect", "frect"):
        return [(x0, y0), (x1, y0), (x1, y1), (x0, y1), (x0, y0)]
    cx, cy, rx, ry = (x0 + x1) / 2, (y0 + y1) / 2, abs(x1 - x0) / 2, abs(y1 - y0) / 2
    n = max(8, min(40, int(rx + ry)))
    return [(round(cx + rx * math.cos(2 * math.pi * k / n)), round(cy + ry * math.sin(2 * math.pi * k / n))) for k in range(n + 1)]


def spray(rng, a, b, size, most=99):
    """The dots a spray can leaves on its way from a to b (the same place twice: held
    still): scattered about the way, thicker towards it. No more than `most`: a dot is
    47 us of this board (python-xlib packs each by itself), and a mirror is as many again."""
    reach, out = 3 + 1.5 * size, []
    for _ in range(max(3, min(5 + 2 * size, most))):
        t, far, turn = rng.random(), reach * rng.random(), 2 * math.pi * rng.random()
        out.append((round(a[0] + (b[0] - a[0]) * t + far * math.cos(turn)), round(a[1] + (b[1] - a[1]) * t + far * math.sin(turn))))
    return out


def steady(last, far, p):
    """Where a stroke that has come to `last` goes as the pointer comes to p. A place
    further than JUMP is not drawn to at once: it waits (`far`) for the next. If that is
    back by `last`, the probe's fit had jumped, and the far place is dropped. If it is
    nearer the far place, the pointer did go there, fast (the panel is 34 mm across: a
    flick is 50 pixels from one place to the next), and the stroke goes on through it: a
    fast stroke is one place behind, never lost.
    -> (the places the stroke goes on through, in order; the place that waits, or None)"""
    if math.dist(p, last) <= JUMP:
        return [p], None
    if far is not None and math.dist(p, far) <= math.dist(p, last):
        return ([far, p], None) if math.dist(p, far) <= JUMP else ([far], p)
    return [], p


# ---- the soft brush ----
def probe_now(path, now):
    """Hubba's `magnet` file (x y z, fit ok, error, pixel x y, height, the magnet's direction, ...) -> where the
    probe points (pixels), how high over the glass it is (mm, 0 on it) and how far its magnet leans from upright
    (degrees); None with no probe there (the file is 0.3 s old, or says no fit)."""
    try:
        if now - os.stat(path).st_mtime > 0.3:
            return None
        with open(path) as f:
            w = f.read().split()
        if w[3] != "1":
            return None
        return float(w[5]), float(w[6]), max(0.0, float(w[7])), math.degrees(math.acos(min(1.0, abs(float(w[10])))))
    except (OSError, ValueError, IndexError):
        return None


def feel(by, height, speed, lean):
    """What the soft brush is like just now -> (its opacity, 0 to 1; how many times its set width; its hardness, 0
    soft to 1 hard). `by`: what each of the three follows ("none", "height", "speed", "tilt"). Higher, faster and
    further over each make it fainter and softer; higher and further over make it wider, faster makes it thinner."""
    share = {"none": 0.0, "height": min(1.0, max(0.0, height / float(by.get("reach", FAR_MM)))), "speed": min(1.0, max(0.0, speed / SPEED_TOP)), "tilt": min(1.0, max(0.0, lean / LEAN_TOP))}
    w = share[by["width"]]
    return 1.0 - share[by["opacity"]], 1.0 if by["width"] == "none" else 2.0 - 1.6 * w if by["width"] == "speed" else 0.5 + 2.0 * w, 1.0 - share[by["hardness"]]


@functools.lru_cache(maxsize=256)
def dab(r2, hard4):
    """A round dab of radius r2 / 2 pixels, as [(dx, dy, weight)]: weight 256 within `hard4` quarters of the radius
    of its middle, falling away to nothing at its edge (the less hard, the sooner it begins to fall)."""
    r, inner = max(0.5, r2 / 2), max(0.0, r2 / 2 * hard4 / 4 - 0.25)
    out, n = [], math.ceil(r)
    for dy in range(-n, n + 1):
        for dx in range(-n, n + 1):
            d = math.hypot(dx, dy)
            if d <= inner or d < 0.6:
                out.append((dx, dy, 256))
            elif d < r + 0.5:
                out.append((dx, dy, max(1, int(256 * ((r + 0.5 - d) / (r + 0.5 - inner)) ** 2))))
    return tuple(out)


def lay(buf, W, H, x, y, mask, colour, alpha):
    """A dab laid over the picture `buf` (the server's four bytes a pixel: blue, green, red, nothing) about x, y:
    every pixel of it goes toward the colour by its weight times `alpha` -> the box that changed (x0, y0, x1, y1),
    or None if all of it is off the picture."""
    r, g, b, a = colour >> 16 & 255, colour >> 8 & 255, colour & 255, int(alpha * 256)
    box = None
    for dx, dy, w in mask:
        px, py = x + dx, y + dy
        if 0 <= px < W and 0 <= py < H:
            k, i = w * a >> 8, 4 * (py * W + px)
            if not k:
                continue
            # Toward the colour by k of 256, to the nearest level, and by one level at the least: a faint brush gone
            # over often enough gets there (rounded down it stopped up to 50 levels short), and it never goes past.
            d = b - buf[i]
            if d:
                buf[i] += (d * k + 128 >> 8) or (1 if d > 0 else -1)
            d = g - buf[i + 1]
            if d:
                buf[i + 1] += (d * k + 128 >> 8) or (1 if d > 0 else -1)
            d = r - buf[i + 2]
            if d:
                buf[i + 2] += (d * k + 128 >> 8) or (1 if d > 0 else -1)
            box = (px, py, px, py) if box is None else (min(box[0], px), min(box[1], py), max(box[2], px), max(box[3], py))
    return box


def dabs_between(a, b, r):  # the places a stroke's dabs go on its way from a to b: half a radius apart (a itself is not one: it had its dab)
    far = math.dist(a, b)
    n = int(far / max(1.0, r / 2))
    return [(round(a[0] + (b[0] - a[0]) * k / n), round(a[1] + (b[1] - a[1]) * k / n)) for k in range(1, n + 1)] if n else []


# ---- what is drawn: lists of ("line", colour, points, width), ("poly", colour, points), ("disc", colour, x, y, radius),
# ("box", colour, x, y, w, h), ("dots", colour, points), about 0, 0. Made here without X; Paint.draw() sends them ----
def stamp(kind, r, ink):
    """A stamp of radius r in the colour `ink`."""
    def ring(n, radii, a0=-math.pi / 2):  # n points round the middle, at these shares of r in turn
        return [(radii[k % len(radii)] * r * math.cos(a0 + 2 * math.pi * k / n), radii[k % len(radii)] * r * math.sin(a0 + 2 * math.pi * k / n)) for k in range(n)]

    if kind == "star":
        return [("poly", ink, ring(10, (1, 0.45)))]
    if kind == "spark":
        return [("poly", ink, ring(8, (1, 0.28)))]
    if kind == "heart":  # the curve everyone draws it with, moved up to stand on the middle
        return [("poly", ink, [(r * math.sin(t) ** 3, -r * (13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t) + 2.5) / 16) for t in (k * math.pi / 12 for k in range(24))])]
    if kind == "flower":
        return [("disc", ink, x, y, 0.42 * r) for x, y in ring(5, (0.58,))] + [("disc", WHITE if ink == YELLOW else YELLOW, 0, 0, 0.36 * r)]
    dark = WHITE if ink == 0 else 0  # the smiley: its eyes and mouth are black, on a black face white
    mouth = [(0.55 * r * math.cos(a), 0.1 * r + 0.5 * r * math.sin(a)) for a in (math.radians(20 + 20 * k) for k in range(8))]
    return [("disc", ink, 0, 0, r), ("disc", dark, -0.35 * r, -0.3 * r, 0.17 * r), ("disc", dark, 0.35 * r, -0.3 * r, 0.17 * r), ("line", dark, mouth, 0 if r < 9 else round(r / 6))]


def axes(mirror, u):  # a mirror's lines through the middle of a picture u to each side
    turns = {"lr": (90,), "ud": (0,), "four": (0, 90), "kal": (30, 90, 150)}.get(mirror, ())
    return [("line", CYAN, [(-u * math.cos(math.radians(a)), -u * math.sin(math.radians(a))), (u * math.cos(math.radians(a)), u * math.sin(math.radians(a)))], 0) for a in turns]


def icon(name, s):
    """The picture of a tool, a mirror ("sym-" and its name) or a thing to do, s pixels each way about 0, 0."""
    u, thick = s / 2, max(1, round(s / 8))

    def at(a, share=1.0):  # a place on a circle about the middle, a degrees round from the right (downwards: y grows down)
        return share * u * math.cos(math.radians(a)), share * u * math.sin(math.radians(a))

    def arc(a0, a1, share, cx=0.0, cy=0.0, n=10):
        return [(cx + at(a0 + (a1 - a0) * k / n, share)[0], cy + at(a0 + (a1 - a0) * k / n, share)[1]) for k in range(n + 1)]

    if name in STAMPS:
        return stamp(name, 0.85 * u, STAMPS[name])
    if name.startswith("sym-"):  # the mirror's lines, and a dot wherever one touch draws
        dots = mirrors(name[4:], 50 + 0.62 * u * math.cos(math.pi / 4), 50 - 0.62 * u * math.sin(math.pi / 4), 101, 101)
        return axes(name[4:], 0.9 * u) + [("disc", WHITE, x - 50, y - 50, max(1.0, 0.16 * u)) for x, y in (dots if name != "sym-off" else [(50, 50)])]
    if name == "brush":  # a soft round spot: dim at its edge, white in its middle
        return [("disc", 0x505050, 0, 0, 0.9 * u), ("disc", 0xA0A0A0, 0, 0, 0.6 * u), ("disc", WHITE, 0, 0, 0.3 * u)]
    if name == "feel":  # three sliders, each at a place of its own
        return [("box", WHITE, -0.8 * u, y * u, 1.6 * u, 1) for y in (-0.6, 0, 0.6)] + [("disc", c, x * u, y * u, 0.22 * u) for c, x, y in ((YELLOW, -0.4, -0.6), (CYAN, 0.45, 0), (0xFF60C0, -0.1, 0.6))]
    if name == "any":  # any colour: a wheel of them
        return [("poly", hue(k / 6), [(0, 0), at(60 * k, 0.9), at(60 * k + 60, 0.9)]) for k in range(6)]
    if name == "pen":
        return [("line", WHITE, [(-0.25 * u, 0.25 * u), (0.75 * u, -0.75 * u)], thick + 1), ("line", YELLOW, [(-0.8 * u, 0.8 * u), (-0.55 * u, 0.55 * u)], thick)]
    if name == "rainbow":
        return [("line", c, arc(180, 360, share, 0, 0.45 * u), thick) for c, share in ((0xFF0000, 0.9), (YELLOW, 0.62), (0x00A0FF, 0.34))]
    if name == "spray":
        rng = random.Random(7)
        return [("dots", WHITE, [at(360 * rng.random(), 0.9 * rng.random()) for _ in range(int(s * 1.6))])]
    if name == "eraser":
        return [("box", 0xFF80A0, -0.8 * u, -0.4 * u, 0.6 * u, 0.9 * u), ("line", WHITE, [(-0.8 * u, -0.4 * u), (0.8 * u, -0.4 * u), (0.8 * u, 0.5 * u), (-0.8 * u, 0.5 * u), (-0.8 * u, -0.4 * u)], 0)]
    if name == "line":
        return [("line", WHITE, [(-0.7 * u, 0.7 * u), (0.7 * u, -0.7 * u)], 0), ("disc", WHITE, -0.7 * u, 0.7 * u, 0.18 * u), ("disc", WHITE, 0.7 * u, -0.7 * u, 0.18 * u)]
    if name in ("rect", "frect"):
        box = [(-0.8 * u, -0.55 * u), (0.8 * u, -0.55 * u), (0.8 * u, 0.55 * u), (-0.8 * u, 0.55 * u), (-0.8 * u, -0.55 * u)]
        return ([("poly", 0xFF8000, box[:4])] if name == "frect" else []) + [("line", WHITE, box, 0)]
    if name in ("oval", "foval"):
        ring = [(0.85 * x, 0.6 * y) for x, y in arc(0, 360, 1.0, n=16)]
        return ([("poly", 0x00C0FF, ring[:-1])] if name == "foval" else []) + [("line", WHITE, ring, 0)]
    if name == "fill":  # a tilted pot, half full, and a drop
        return [("poly", 0x00FF80, [(-0.75 * u, 0), (0.75 * u, 0), (0, 0.75 * u)]), ("line", WHITE, [(0, -0.75 * u), (0.75 * u, 0), (0, 0.75 * u), (-0.75 * u, 0), (0, -0.75 * u)], 0),
                ("disc", 0x00FF80, 0.75 * u, 0.6 * u, 0.2 * u)]
    if name == "pick":  # a dropper: its bulb, its glass, the drop at its tip
        return [("disc", WHITE, 0.5 * u, -0.5 * u, 0.32 * u), ("line", WHITE, [(0.3 * u, -0.3 * u), (-0.45 * u, 0.45 * u)], thick), ("disc", 0xFF00FF, -0.7 * u, 0.7 * u, 0.2 * u)]
    if name in ("undo", "redo"):  # an arrow that comes back round a bend (undo: to the left)
        k = u if name == "undo" else -u
        return [("line", WHITE, [(-0.3 * k, -0.3 * u), (0.45 * k, -0.3 * u), (0.75 * k, 0), (0.75 * k, 0.35 * u), (0.45 * k, 0.65 * u), (-0.5 * k, 0.65 * u)], thick),
                ("poly", WHITE, [(-0.85 * k, -0.3 * u), (-0.25 * k, -0.8 * u), (-0.25 * k, 0.2 * u)])]
    if name == "clear":
        return [("line", 0xFF3030, [at(225, 0.9), at(45, 0.9)], thick + 1), ("line", 0xFF3030, [at(135, 0.9), at(315, 0.9)], thick + 1)]
    if name == "save":  # an arrow down into a tray
        return [("line", 0x30FF60, [(0, -0.8 * u), (0, 0.1 * u)], thick), ("poly", 0x30FF60, [(-0.45 * u, -0.15 * u), (0.45 * u, -0.15 * u), (0, 0.4 * u)]),
                ("line", WHITE, [(-0.8 * u, 0.35 * u), (-0.8 * u, 0.8 * u), (0.8 * u, 0.8 * u), (0.8 * u, 0.35 * u)], 0)]
    if name == "gallery":
        return [("box", c, x * u, y * u, 0.65 * u, 0.65 * u) for c, x, y in ((0xFF0000, -0.8, -0.8), (YELLOW, 0.15, -0.8), (0x00FF00, -0.8, 0.15), (0x0080FF, 0.15, 0.15))]
    if name == "replay":
        return [("poly", YELLOW, [(-0.55 * u, -0.8 * u), (0.8 * u, 0), (-0.55 * u, 0.8 * u)])]
    if name == "menu":
        return [("box", WHITE, -0.75 * u, y * u - thick / 2, 1.5 * u, thick) for y in (-0.55, 0, 0.55)]
    return [("line", WHITE, [(0.35 * u, -0.7 * u), (-0.35 * u, 0), (0.35 * u, 0.7 * u)], thick)]  # "leave", and anything else: the way back


def reach_of(prims):  # how far from 0, 0 a list of things to draw gets, across or down
    far = 0.0
    for kind, _, *rest in prims:
        pts = rest[0] if kind in ("line", "poly", "dots") else [(rest[0] - rest[2], rest[1] - rest[2]), (rest[0] + rest[2], rest[1] + rest[2])] if kind == "disc" else [(rest[0], rest[1]), (rest[0] + rest[2], rest[1] + rest[3])]
        far = max([far] + [max(abs(x), abs(y)) for x, y in pts])
    return far


# ---- flood fill ----
def flood(data, W, H, x, y, colour):
    """Fill, in a picture of four bytes a pixel (blue, green, red, one unused: as the server
    gives it), the patch of one colour that x, y is in. `data` is a bytearray and is changed.
    -> (the first row changed, the last), or None if the patch is that colour already.

    In bytes, not pixel by pixel: `mask` has a 1 for every pixel of the touched one's colour
    (each colour plane through translate(), the three then-ed together as one long integer),
    and a row's run is found by its ends (find, rfind), so a whole row of an empty canvas is
    a handful of calls. Each run asks the rows above and below it for theirs."""
    at, new = 4 * (y * W + x), bytes((colour & 255, colour >> 8 & 255, colour >> 16 & 255, 0))
    if data[at:at + 3] == new[:3]:
        return None
    same = None
    for c in range(3):
        table = bytearray(256)
        table[data[at + c]] = 1
        plane = int.from_bytes(data[c::4].translate(table), "little")
        same = plane if same is None else same & plane
    mask = bytearray(same.to_bytes(W * H, "little"))
    todo, top, bottom = [y * W + x], y, y
    while todo:
        i = todo.pop()
        if not mask[i]:
            continue
        row = i - i % W
        a = mask.rfind(0, row, i) + 1 or row  # (none before it in its row: rfind's -1 makes 0, and the row begins the run)
        b = mask.find(0, i, row + W)
        b = row + W if b < 0 else b
        mask[a:b] = bytes(b - a)
        data[4 * a:4 * b] = new * (b - a)
        top, bottom = min(top, row // W), max(bottom, row // W)
        for other in (row - W, row + W):
            if 0 <= other < W * H:
                j, end = a - row + other, b - row + other
                while True:  # each run of the patch that touches this one: its first pixel is enough, the run finds its own ends
                    j = mask.find(1, j, end)
                    if j < 0:
                        break
                    todo.append(j)
                    j = mask.find(0, j, end)
                    if j < 0:
                        break
    return top, bottom


# ---- pictures as files: PNG with zlib and struct alone ----
PNG = b"\x89PNG\r\n\x1a\n"


def png_bytes(w, h, pixels):  # a PNG of w x h, three bytes a pixel (red, green, blue)
    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))

    rows = b"".join(b"\0" + pixels[y * 3 * w:(y + 1) * 3 * w] for y in range(h))  # (each row as it is: filter 0. A drawing of flat colours packs to a few thousand bytes anyway)
    return PNG + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(rows, 3)) + chunk(b"IEND", b"")


def png_read(blob):
    """-> (w, h, three bytes a pixel) of a PNG: ours, and any other of 8 bits a colour with
    or without alpha, not interlaced. Anything else, and anything broken, is a ValueError.
    ponytail: palette, grey and 16-bit PNGs are not read, nor ones over 1024 a side (the
    filters are undone byte by byte here). Add them when someone puts one in the gallery."""
    try:
        if blob[:8] != PNG:
            raise ValueError("not a PNG")
        at, head, body = 8, None, []
        while at + 8 <= len(blob):
            n, kind = struct.unpack(">I4s", blob[at:at + 8])
            if kind == b"IHDR":
                head = struct.unpack(">IIBBBBB", blob[at + 8:at + 21])
            elif kind == b"IDAT":
                body.append(blob[at + 8:at + 8 + n])
            at += 12 + n
        w, h, bits, kind, _, _, laced = head
        if bits != 8 or kind not in (2, 6) or laced or not (0 < w <= 1024 and 0 < h <= 1024):
            raise ValueError("a PNG of a kind not read here")
        raw, bpp = zlib.decompress(b"".join(body)), 3 if kind == 2 else 4
        line, out, prior = w * bpp, bytearray(), bytearray(w * bpp)
        if len(raw) < (line + 1) * h:
            raise ValueError("cut short")
        for y in range(h):
            f, row = raw[y * (line + 1)], bytearray(raw[y * (line + 1) + 1:(y + 1) * (line + 1)])
            if f == 1:  # each byte is what it adds to the one a pixel to its left,
                for i in range(bpp, line):
                    row[i] = (row[i] + row[i - bpp]) & 255
            elif f == 2:  # ...to the one above,
                for i in range(line):
                    row[i] = (row[i] + prior[i]) & 255
            elif f == 3:  # ...to the mean of the two,
                for i in range(line):
                    row[i] = (row[i] + ((row[i - bpp] if i >= bpp else 0) + prior[i]) // 2) & 255
            elif f == 4:  # ...or to whichever of left, above and above-left is nearest to left + above - above-left (Paeth)
                for i in range(line):
                    a, b, c = (row[i - bpp], prior[i], prior[i - bpp]) if i >= bpp else (0, prior[i], 0)
                    p = a + b - c
                    row[i] = (row[i] + (a if abs(p - a) <= abs(p - b) and abs(p - a) <= abs(p - c) else b if abs(p - b) <= abs(p - c) else c)) & 255
            elif f:
                raise ValueError("a filter PNG has not")
            out += row
            prior = row
        if bpp == 4:  # (the alpha is left out: the canvas has none)
            flat = bytearray(3 * w * h)
            flat[0::3], flat[1::3], flat[2::3] = out[0::4], out[1::4], out[2::4]
            out = flat
        return w, h, bytes(out)
    except (struct.error, zlib.error, TypeError, IndexError) as e:
        raise ValueError("a broken PNG: %s" % e)


def fit(w, h, pixels, W, H):
    """A picture of any size as one of W x H, three bytes a pixel: as it is if it is that
    size; else whole, as large as fits (the nearest pixel, no smoothing), in the middle on black."""
    if (w, h) == (W, H):
        return pixels
    k = min(W / w, H / h)
    tw, th = max(1, min(W, int(w * k))), max(1, min(H, int(h * k)))
    x0, y0, out = (W - tw) // 2, (H - th) // 2, bytearray(3 * W * H)
    columns = [3 * min(w - 1, int(x / k)) for x in range(tw)]
    for y in range(th):
        row = 3 * w * min(h - 1, int(y / k))
        out[3 * ((y0 + y) * W + x0):3 * ((y0 + y) * W + x0 + tw)] = b"".join([pixels[row + c:row + c + 3] for c in columns])
    return bytes(out)


def for_server(pixels, W, H, k=1):
    """A W x H picture of three bytes a pixel, at one k-th of its size, as the server takes
    it (blue, green, red, one unused) -> (w, h, bytes). k 1 is the picture itself; 3 a
    gallery tile. A small pixel is its k x k pixels or-ed together, not one of them: a line
    one pixel wide, bright on black, is then still a line (every third pixel of it is dots,
    or nothing). In slices with a step, a row of one colour as one long integer: no loop
    over the pixels."""
    w, h = W // k, H // k
    out = bytearray(4 * w * h)
    for y in range(h):
        rows, at = [pixels[3 * W * (y * k + j):3 * W * (y * k + j + 1)] for j in range(k)], 4 * w * y
        for c in range(3):
            both = 0
            for row in rows:
                for i in range(k):
                    both |= int.from_bytes(row[2 - c + 3 * i::3 * k][:w], "little")
            out[at + c:at + 4 * w:4] = both.to_bytes(w, "little")
    return w, h, bytes(out)


def from_server(data):  # the server's four bytes a pixel as red, green, blue
    out = bytearray(len(data) // 4 * 3)
    out[0::3], out[1::3], out[2::3] = data[2::4], data[1::4], data[0::4]
    return bytes(out)


def whole(path, blob):
    """A file written whole or not at all: beside, synced, renamed over, and the folder
    synced (the new name is then on the card as well). Whatever cuts the app off, the file
    is the old picture or the new one."""
    beside = "%s.%d.part" % (path, os.getpid())  # (its own: two Paints at once would write into one another's)
    with open(beside, "wb") as f:
        f.write(blob)
        f.flush()
        os.fsync(f.fileno())
    os.replace(beside, path)
    folder = os.open(os.path.dirname(path) or ".", os.O_RDONLY)
    try:
        os.fsync(folder)
    finally:
        os.close(folder)


def number(name):  # the 12 of "paint-0012.png"; None for a file that is not one of ours
    return int(name[6:-4]) if name.startswith("paint-") and name.endswith(".png") and name[6:-4].isdigit() else None


def listing(folder):  # the gallery: the folder's PNGs, ours the newest first (by number: the board's clock is not to be trusted), then any others by name
    try:
        names = [n for n in os.listdir(folder) if n.lower().endswith(".png") and not n.startswith(".")]
    except OSError:
        return []
    return sorted(names, key=lambda n: (0, -number(n), "") if number(n) is not None else (1, 0, n.casefold()))


def next_name(folder):  # the name "Save" gives: one more than the highest there
    return "paint-%04d.png" % (max([number(n) or 0 for n in listing(folder)], default=0) + 1)


class Saver(threading.Thread):
    """The picture as it stands, written by a thread of its own: the main loop only hands it
    the pixels (4 ms to fetch), and the 10 to 40 ms of packing and syncing happen beside the
    next stroke. Only the newest picture handed over is written."""

    def __init__(self, path):
        super().__init__(daemon=True)
        self.path, self.job, self.busy, self.turn = path, None, False, threading.Condition()

    def put(self, w, h, data):
        with self.turn:
            self.job = (w, h, data)
            self.turn.notify_all()

    def run(self):
        while True:
            with self.turn:
                while self.job is None:
                    self.turn.wait()
                (w, h, data), self.job, self.busy = self.job, None, True
            try:
                os.makedirs(os.path.dirname(self.path), exist_ok=True)
                whole(self.path, png_bytes(w, h, from_server(data)))
            except OSError:
                pass  # (a full or read-only card: the drawing goes on, unkept)
            with self.turn:
                self.busy = False
                self.turn.notify_all()

    def wait(self, seconds):  # until what was handed over is on the card (leaving the app)
        with self.turn:
            self.turn.wait_for(lambda: self.job is None and not self.busy, seconds)


# ---- undo ----
class History:
    """Which of levels + 1 kept pictures is the canvas as it stands, which are older (undo)
    and newer (redo). The pictures themselves are the app's (pixmaps): this only says which
    slot to copy to or from. Slot 0 is the canvas the app began with."""

    def __init__(self, levels):
        self.slots, self.first, self.at, self.last = levels + 1, 0, 0, 0  # (the three count up for ever: a slot is the count's remainder)

    def slot(self):  # where the canvas as it stands is kept
        return self.at % self.slots

    def push(self):  # the canvas has changed -> the slot to keep it in. What could be redone is gone; the oldest falls off the end
        self.at += 1
        self.last, self.first = self.at, max(self.first, self.at - self.slots + 1)
        return self.slot()

    def step(self, way):  # undo (-1) or redo (1) -> the slot to put back, None if there is none that way
        if self.at == (self.first if way < 0 else self.last):
            return None
        self.at += way
        return self.slot()


# ---- the tilt sensor ----
def tilt(path, now):
    """-> (x, y, z, shakes) of the tilt sensor's file, None with no sensor: no file, one not
    written for half a second, or one caught half written. Never waits (a pipe there would)."""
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
    """Whether a shake is to be answered, the count now reading n. `seen` is [the count that
    is believed, one read once and waiting]. A count is believed when it has been read
    twice: the file caught half written reads as another number, and a clear for that would
    be a picture lost to nothing. A count gone down (Hubba begun again) is only taken."""
    if n == seen[0]:
        seen[1] = None
        return False
    if n != seen[1]:
        seen[1] = n
        return False
    more = seen[0] is not None and n > seen[0]
    seen[0], seen[1] = n, None
    return more


REST_S = 3.0  # a sensor's shake is answered only if it read "at rest" this lately


def at_rest(t):
    """Whether the sensor reads what a thing lying still reads: about 1 g in all. A sensor that has not read that
    for REST_S seconds is broken or starved, and its shakes are not answered. (2026-12-19: an MPU read one axis
    stuck at the end of its range, 2.1 g in all, and Hubba counted a shake every two seconds: each would have
    cleared the picture. A real shaking passes through 1 g many times a second.)"""
    return 0.7 <= math.sqrt(t[0] ** 2 + t[1] ** 2 + t[2] ** 2) <= 1.3


# ---- where things are ----
def bar_boxes(W):  # the bar's things: {name: (x, y, w, h)}. "leave" is the corner
    wide = (W - CORNER) // len(ON_BAR)
    return {"leave": (0, 0, CORNER, BAR), **{name: (CORNER + i * wide, 0, wide, BAR) for i, name in enumerate(ON_BAR)}}


def side_boxes(W, H):  # the column's folders under the bar: {("folder", name): (x, y, w, h)}
    return {("folder", name): (0, BAR + i * SIDE_H, SIDE, SIDE_H) for i, name in enumerate(FOLDERS)}


def fly(name, W, H):
    """A folder's panel, beside the column and level with its folder: ((x, y, w, h) of the panel, [(what, (x, y,
    w, h))] of what can be tapped in it, in the order the screen of that name has them). Its top FLY_NOTE rows name
    what the pointer is on. Every tile is 20 pixels or more each way and none is under the keyboard's tab
    (check()); to its right a strip of the canvas is left, to leave it by."""
    if name == "tools":
        cells = grid([("tool", n) for n, _ in TOOLS], 5, 0, 0, 22, 22)
    elif name == "colours":  # the palette, and the picker
        cells = grid([("colour", c) for c, _ in PALETTE] + [("any",)], 4, 0, 0, 27, 20)
    elif name == "brush":
        cells = grid([("size", n) for n in SIZES], 4, 0, 0, 27, 22) + grid([("sym", n) for n, _ in MIRRORS], 5, 0, 44, 22, 22)
    elif name == "feel":  # a row each, its name over it (9 rows), as on the Feel screen
        cells = [(("feel", what, by), (c * 29, r * 29 + 9, 29, 20)) for r, (what, values) in enumerate([(what, BYS) for what in FEELS] + [("reach", REACHES)]) for c, by in enumerate(values)]
    else:  # the menu: its pictures alone (the top line has their names)
        cells = grid([("do", n) for n, _ in DOES], 4, 0, 0, 27, 22)
    w, h = max(x + tw for _, (x, _, tw, _) in cells) + 2, max(y + th for _, (_, y, _, th) in cells) + FLY_NOTE + 2
    top = max(BAR, min(BAR + FOLDERS.index(name) * SIDE_H + SIDE_H // 2 - h // 2, H - KEYS_TAB[1] - h))
    return (SIDE, top, w, h), [(what, (SIDE + 1 + x, top + 1 + FLY_NOTE + y, tw, th)) for what, (x, y, tw, th) in cells]


def grid(things, columns, x, y, w, h):
    return [(thing, (x + i % columns * w, y + i // columns * h, w, h)) for i, thing in enumerate(things)]


def tiles(screen, W, H, pics=(), page=0):
    """What can be tapped on a screen, in the order the wheel goes through it:
    [(what, (x, y, w, h))]. All of it under the bar and over the bottom line, and all but
    the colour field's cells 20 pixels or more each way (check())."""
    top, room = BAR, H - BAR - NOTE
    if screen == "tools":  # five across (seventeen of them since the soft brush)
        w, h = W // 5, room // 4
        return grid([("tool", name) for name, _ in TOOLS], 5, (W - 5 * w) // 2, top, w, h)
    if screen == "colours":  # the palette, fifteen; under it the field, in cells for the wheel (a tap takes the colour where it is, not the cell's)
        w, h = W // 5, 28
        cells = grid([("field", c, r) for r in range(2) for c in range(9)], 9, 0, top + 3 * h + 2, W // 9, (room - 3 * h - 2) // 2)
        return grid([("colour", c) for c, _ in PALETTE], 5, 0, top, w, h) + cells
    if screen == "brush":
        h = room // 3
        return grid([("size", n) for n in SIZES], 4, (W - 4 * (W // 4)) // 2, top, W // 4, h) + grid([("sym", name) for name, _ in MIRRORS], 5, 0, top + 2 * h, W // 5, h)
    if screen == "menu":  # two across
        return grid([("do", name) for name, _ in DOES], 2, 0, top, W // 2, room // 4)
    if screen == "feel":  # a row each for opacity, width and hardness (its name over it), four across: what it follows; and a row for the reach
        w, h = W // 4, room // 4
        rows = [(what, BYS) for what in FEELS] + [("reach", REACHES)]
        return [(("feel", what, by), ((W - 4 * w) // 2 + c * w, top + r * h + 9, w, h - 9)) for r, (what, values) in enumerate(rows) for c, by in enumerate(values)]
    if screen == "gallery":  # six pictures a page, a third of their size; under them the ways to the other pages, where there are any
        w, h, shown = W // 3, 56, pics[6 * page:6 * page + 6]
        turn = [(("page", way), (x, top + 2 * h, W // 2, room - 2 * h)) for way, x in ((-1, 0), (1, W // 2)) if 0 <= page + way <= (len(pics) - 1) // 6]
        return grid([("pic", name) for name in shown], 3, 0, top, w, h) + turn
    if screen == "detail":  # one picture, at half its size on the left; these beside it
        return grid([("open",), ("delete",), ("back",)], 1, W // 2 + 5, top + 4, W - W // 2 - 7, 30)
    return []


def toward(boxes, i, dx, dy):
    """The tile an arrow key goes to from tile i: the nearest whose middle lies that way
    (one straight on before one aside); i itself if none does."""
    mids = [(x + w / 2, y + h / 2) for x, y, w, h in boxes]
    best, least = i, None
    for j, (x, y) in enumerate(mids):
        along, aside = (x - mids[i][0]) * dx + (y - mids[i][1]) * dy, abs((x - mids[i][0]) * dy) + abs((y - mids[i][1]) * dx)
        if along > 0 and (least is None or along + 2 * aside < least):
            best, least = j, along + 2 * aside
    return best


def title(what, sure=False):  # the words for a thing on a screen: the bottom line says them while the pointer or the ring is on it
    kind = what[0]
    if kind in ("tool", "sym", "do"):
        return dict(TOOLS + MIRRORS + DOES)[what[1]]
    if kind == "any":
        return "Any colour"
    if kind == "folder":
        return SCREENS[what[1]]
    if kind == "feel":
        return "%s: %s" % (what[1].capitalize(), {"none": "always same", "height": "by height", "speed": "by speed", "tilt": "by lean"}.get(what[2], what[2] + " mm up"))
    if kind == "colour":
        return dict(PALETTE)[what[1]]
    if kind == "pic":
        return "Picture %d" % number(what[1]) if number(what[1]) is not None else what[1][:-4][:22]
    if kind == "size":
        return "Brush size %d" % what[1]
    if kind == "page":
        return "Newer pictures" if what[1] < 0 else "Older pictures"
    return {"field": "Any colour", "open": "Draw on this picture", "delete": "Tap again: it is gone" if sure else "Delete this picture", "back": "Back to the gallery"}[kind]


def pace(points):  # the points a replay draws in one of its pictures: all of it in 2 to 8 seconds, whatever its length
    return max(1, math.ceil(points / (FPS * min(8.0, max(2.0, points / 150)))))


# ---- the app ----
class Paint:
    def __init__(self):
        self.d = d = display.Display()
        screen = d.screen()
        self.W, self.H, self.depth = screen.width_in_pixels, screen.height_in_pixels, screen.root_depth
        W, H = self.W, self.H
        self.light = os.environ.get("DESK_SKIN") == "light"  # (the corner is then deskd.py's arrow, which cuts the app off)
        still = X.ExposureMask | X.KeyPressMask | X.ButtonPressMask | X.ButtonReleaseMask | X.FocusChangeMask
        self.masks = {False: still | X.PointerMotionMask, True: still | X.PointerMotionMask}  # the pointer is heard always: on a screen for the bottom line, on the canvas for the folders, which open under it (until 2026-12-13 the canvas heard it only while pressed)
        # As Testolomew's window (../testolomew/xwin.cpp): no window manager's, the whole screen, raised once. deskd.py's Light
        # skin takes such a window for an app that has the screen, and leaves only its arrow, in the corner.
        self.win = win = screen.root.create_window(0, 0, W, H, 0, self.depth, X.InputOutput, X.CopyFromParent, background_pixel=0, override_redirect=True, event_mask=self.masks[False])
        win.set_wm_name("Paint")
        win.set_wm_class("paint", "Paint")
        self.small, self.mid = d.open_font("5x7"), d.open_font("6x10")
        self.gc = win.create_gc(foreground=WHITE, cap_style=X.CapRound, join_style=X.JoinRound, graphics_exposures=False)  # all that is drawn: its colour and width as ink() sets them
        self.copy = win.create_gc(graphics_exposures=False)  # all that is copied
        self.words = win.create_gc(foreground=WHITE, font=self.small, graphics_exposures=False)
        self.inked = (WHITE, 0)
        # The canvas and the pictures undo goes back to are the server's: a stroke is one request, undo one copy.
        self.canvas, self.base = win.create_pixmap(W, H, self.depth), win.create_pixmap(W, H, self.depth)  # (base: the picture the replay begins from)
        self.kept = [win.create_pixmap(W, H, self.depth) for _ in range(LEVELS + 1)]
        self.field_pix = None  # the Colours screen's field, made when it is first shown
        self.rule = b"".join(struct.pack("<I", RAINBOW[min(x * len(RAINBOW) // W, len(RAINBOW) - 1)]) for x in range(W))  # the bar's rule, a row of pixels (one request to draw, not ten rectangles)
        self.ink(0)
        for p in (self.canvas, self.base, *self.kept):  # (a new pixmap holds whatever the server's memory did)
            p.fill_rectangle(self.gc, 0, 0, W, H)
        try:  # the picture as it stood when the app was last cut off or left
            with open(os.path.join(FOLDER, NOW), "rb") as f:
                self.put(self.canvas, 0, 0, *for_server(fit(*png_read(f.read(4 << 20)), W, H), W, H))
            for p in (self.base, self.kept[0]):
                p.copy_area(self.copy, self.canvas, 0, 0, W, H, 0, 0)
        except (OSError, ValueError):
            pass  # (none, or not a picture: a black canvas)
        try:  # (what a Paint that was cut off in the middle of a write left beside the pictures)
            for name in os.listdir(FOLDER):
                if name.endswith(".part"):
                    os.unlink(os.path.join(FOLDER, name))
        except OSError:
            pass
        self.history, self.log, self.at, self.points = History(LEVELS), [], 0, 0  # the strokes since `base`, how many of them the canvas has (under 0: undone to before them), and their points
        self.saver = Saver(os.path.join(FOLDER, NOW))
        self.saver.start()
        self.unsaved, self.serial, self.saved = False, 0, (-1, 0)  # the canvas is not yet on the card; a count of its changes; (that count, the gallery number) at the last "Save"
        self.tool, self.colour, self.size, self.mirror, self.hue, self.before_pick = "rainbow", CYAN, 3, "off", 0.0, "pen"
        self.screen, self.tiles, self.ring, self.under, self.message = None, [], 0, None, ""  # the screen that shows (None: the canvas)
        self.mark, self.mark_until, self.mark_shown = 0, 0.0, False  # the drum's mark: its place in DRUM, until when it shows, whether it is in the bar as drawn, its tiles, the ringed one, the one the pointer is on
        self.dial, self.dial_at, self.dial_until, self.rolled, self.where = dial_of(self.colour, (0.0, 1.0, False)), None, 0.0, [0, 0, 0], (0, 0)  # the colour wheel: its place; its square's top left while it shows (None: it does not), and until when; the ball's steps right and down and its presses not yet taken (turn()); where the pointer last was
        self.pics, self.page, self.pic, self.sure, self.thumbs, self.was_read = [], 0, None, False, {}, (None, b"")  # the gallery: its files, the page, the picture looked at, "Delete" tapped once; the small pictures made so far; the last file read
        self.armed, self.press_at, self.tap = None, (0, 0, 0), (-1000, 0, 0)  # what a press came down on (listapp.touch); that press's (time, x, y); the same of the last press that was a tap
        self.stroke, self.picking, self.last, self.far, self.shown = None, False, (0, 0), None, None  # the stroke being drawn; the pointer's last believed place and one waiting (steady()); a shape's box as the window shows it
        self.segs, self.seg_ink, self.dirty = [], None, None  # lines not yet sent and their (colour, width); the canvas's box the window has not yet
        self.bar_wanted = self.bar_up = True  # the bar and the column are not hidden (h); they show now (not while a stroke is under them)
        self.fly, self.fly_box, self.fly_open, self.fly_close = None, (0, 0, 0, 0), None, None  # the folder whose panel is open (its tiles are self.tiles) and the panel's box; (a folder, when) it is to open; when the open one is to close
        self.fly_wand, self.fly_seen, self.fly_look = False, 0.0, 0.0  # a wand opened it; when the wand was last there; when that is next looked at
        self.feel = dict(FEEL)  # what the soft brush's opacity, width and hardness follow (the Menu's "Brush feel"; kept in FEEL_FILE)
        try:
            with open(os.path.join(FOLDER, FEEL_FILE)) as f:
                for line in f:
                    name, _, by = line.strip().partition("=")
                    if (name in FEELS and by in BYS) or (name == "reach" and by in REACHES):
                        self.feel[name] = by
        except OSError:
            pass
        self.soft, self.down, self.pointer, self.soft_due, self.soft_near = None, False, (0, 0), 0.0, False  # the soft brush's stroke as it is drawn (soft_tick()); a press is down on the canvas with it; where; when it next looks at the probe; the probe is near
        self.anim, self.anim_due, self.anim_takes, self.spray_due = None, 0.0, False, 0.0  # the replay or the wipe, a generator stepped FPS times a second
        self.seen, self.tilt_due = [None, None], 0.0  # shaken()'s; when the tilt file is next looked at
        self.rest_seen = -REST_S  # when the sensor last read as a thing at rest (at_rest): never yet
        self.viewable, self.focused, self.asked = False, False, 0.0  # the window has shown; the keys are ours; when they were last asked for
        self.alive = True
        self.no_dwell, self.ball_keys = d.intern_atom("_HUBBA_NO_DWELL"), d.intern_atom("_HUBBA_BALL_KEYS")
        self.win.change_property(d.intern_atom("_HUBBA_DRUM_PUSH"), Xatom.CARDINAL, 32, [1])  # (always: the drum's push comes as a tap of KP_Enter, not as the A button: deskd.py, probe.py's drum_push)
        self.dwell(False)
        win.map()
        win.configure(stack_mode=X.Above)  # (once: deskd.py's keyboard tab raises itself over whatever covers it, and two that do would never rest)

    # -- drawing --
    def ink(self, colour, width=0):  # the drawing gc's colour and line width (a request only when they change)
        if (colour, width) != self.inked:
            self.gc.change(foreground=colour, line_width=width)
            self.inked = (colour, width)

    def text(self, to, font, colour, x, y, words):
        self.words.change(font=font, foreground=colour)
        to.draw_text(self.words, x, y, words.encode("latin-1", "replace"))

    def draw(self, to, prims, at):
        """Things to draw (stamp(), icon()) about each of the places `at`."""
        for kind, colour, *rest in prims:
            if kind == "line":
                self.ink(colour, rest[1])
                for ox, oy in at:
                    to.poly_line(self.gc, X.CoordModeOrigin, [(round(ox + x), round(oy + y)) for x, y in rest[0]])
                continue
            self.ink(colour)
            if kind == "poly":  # filled, and its edge drawn: the server's fill leaves the right and bottom edges out
                for ox, oy in at:
                    pts = [(round(ox + x), round(oy + y)) for x, y in rest[0]]
                    to.fill_poly(self.gc, X.Complex, X.CoordModeOrigin, pts)
                    to.poly_line(self.gc, X.CoordModeOrigin, pts + pts[:1])
            elif kind == "disc" and rest[2] >= 1.25:
                x, y, r = rest
                to.poly_fill_arc(self.gc, [(round(ox + x - r), round(oy + y - r), round(2 * r), round(2 * r), 0, 360 * 64) for ox, oy in at])
            elif kind == "disc":  # (the server's smallest circles are nothing, or a cross)
                x, y, r = rest
                to.poly_fill_rectangle(self.gc, [(round(ox + x - r), round(oy + y - r), max(1, round(2 * r)), max(1, round(2 * r))) for ox, oy in at])
            elif kind == "box":
                x, y, w, h = rest
                to.poly_fill_rectangle(self.gc, [(round(ox + x), round(oy + y), max(1, round(w)), max(1, round(h))) for ox, oy in at])
            else:
                to.poly_point(self.gc, X.CoordModeOrigin, [(round(ox + x), round(oy + y)) for ox, oy in at for x, y in rest[0]])

    def put(self, to, x, y, w, h, data):  # an image, in bands: a request holds 262140 bytes at the most
        rows = max(1, 60000 // (4 * w))
        for at in range(0, h, rows):
            n = min(rows, h - at)
            to.put_image(self.copy, x, y + at, w, n, X.ZPixmap, self.depth, 0, data[4 * w * at:4 * w * (at + n)])

    def grow(self, pts, reach=0):  # the canvas has changed at these points, and so far about each
        xs, ys = [p[0] for p in pts], [p[1] for p in pts]
        box = (min(xs) - reach, min(ys) - reach, max(xs) + reach, max(ys) + reach)
        self.dirty = box if self.dirty is None else (min(box[0], self.dirty[0]), min(box[1], self.dirty[1]), max(box[2], self.dirty[2]), max(box[3], self.dirty[3]))

    def lines(self, colour, width, segs):
        """Lines for the canvas, not sent yet: all the pointer's places that came together
        (and their mirrors) go as one request (send()), which is most of what a stroke costs."""
        if (colour, width) != self.seg_ink:
            self.send()
            self.seg_ink = (colour, width)
        self.segs += segs

    def send(self):  # the lines waiting, onto the canvas (before anything else is drawn there, so the order holds)
        if self.segs:
            self.ink(*self.seg_ink)
            self.canvas.poly_segment(self.gc, self.segs)
            self.segs = []

    def show(self, x0, y0, x1, y1):
        """The canvas's box (both ends in it) onto the window. Not over the bar: but a stroke,
        or the replay, that comes into the bar's rows has them, and the bar is gone until it is over."""
        W, H = self.W, self.H
        x0, y0, x1, y1 = max(x0, 0), max(y0, 0), min(x1, W - 1), min(y1, H - 1)
        if self.bar_up and (y0 < BAR or x0 < SIDE):  # it reaches under the bar or the column
            if self.stroke is None and self.anim is None:  # (a soft stroke never takes them away: the wand hovers on its way to them, and they are what it is going to)
                x0, y0 = max(x0, SIDE), max(y0, BAR)
            else:
                self.bar_up = False
                x0, y0, x1, y1 = 0, 0, W - 1, H - 1  # (the canvas as it is where they stood)
        if x1 >= x0 and y1 >= y0:
            self.win.copy_area(self.copy, self.canvas, x0, y0, x1 - x0 + 1, y1 - y0 + 1, x0, y0)
            fx, fy, fw, fh = self.fly_box
            if self.fly is not None and x0 < fx + fw and x1 >= fx and y0 < fy + fh and y1 >= fy:
                self.fly_paint()  # (an open panel is over the canvas, not part of it)
            if self.dial_at is not None and x0 < self.dial_at[0] + DIAL_BOX and x1 >= self.dial_at[0] and y0 < self.dial_at[1] + DIAL_BOX and y1 >= self.dial_at[1]:
                self.dial_paint()  # (so is the colour wheel, while it shows)

    def update(self):  # what has been drawn since the last time, onto the canvas and from it onto the window
        self.send()
        if self.dirty is not None:
            if self.screen is None:
                self.show(*self.dirty)
            self.dirty = None

    def step(self, op, i):
        """What the i-th point of a stroke adds to the canvas: as it is drawn, and again in the replay."""
        W, H, b = self.W, self.H, op.pts[i]
        a = op.pts[i - 1] if i else b
        if op.tool == "brush":  # (only in the replay: as it is drawn, soft_tick() lays its dabs)
            if i == 0:
                self.send()
                op.buf = bytearray(self.canvas.get_image(0, 0, W, H, X.ZPixmap, 0xFFFFFFFF).data)
            box = self.soft_dab(op, op.buf, b, *op.dabs[i])
            if box:
                self.soft_put(op.buf, box)
            if i == len(op.pts) - 1:
                op.buf = None
        elif op.tool in STAMPS:
            self.send()
            r = 4 + 1.5 * op.size
            self.draw(self.canvas, stamp(op.tool, r, op.colour), mirrors(op.mirror, *b, W, H))
            self.grow(mirrors(op.mirror, *b, W, H), math.ceil(r) + 1)
        elif op.tool == "spray":
            if i == 0:
                op.rng = random.Random(op.seed)  # (the same dots again in the replay)
            copies = len(mirrors(op.mirror, 0, 0, W, H))
            dots = [m for p in spray(op.rng, a, b, op.size, 96 // copies) for m in mirrors(op.mirror, *p, W, H)]
            self.send()
            self.ink(op.colour)
            self.canvas.poly_point(self.gc, X.CoordModeOrigin, dots)
            self.grow(dots)
        else:  # the pens and the eraser: a line from the last point, round at both ends (the first point's is from itself: a dot of the brush's size)
            colour, width = op.colour, op.size + 4 if op.tool == "eraser" else op.size
            if op.tool == "rainbow":
                op.h = op.hue if i == 0 else op.h + math.dist(a, b) / TURN
                colour = hue(op.h)
            to = mirrors(op.mirror, *b, W, H)
            self.lines(colour, 0 if width <= 1 else width, [(*p, *q) for p, q in zip(mirrors(op.mirror, *a, W, H), to)])
            self.grow(mirrors(op.mirror, *a, W, H) + to, width // 2 + 1)

    def soft_dab(self, op, buf, p, r2, hard4, alpha):  # one dab and its mirrors, into the copy of the canvas -> the box that changed
        box = None
        for m in mirrors(op.mirror, *p, self.W, self.H):
            new = lay(buf, self.W, self.H, *m, dab(r2, hard4), op.colour, alpha)
            if new:
                box = new if box is None else (min(box[0], new[0]), min(box[1], new[1]), max(box[2], new[2]), max(box[3], new[3]))
        return box

    def soft_put(self, buf, box):  # that box of the copy, onto the canvas
        x0, y0, x1, y1 = box
        w = x1 - x0 + 1
        self.send()
        self.put(self.canvas, x0, y0, w, y1 - y0 + 1, b"".join(bytes(buf[4 * (y * self.W + x0):4 * (y * self.W + x0 + w)]) for y in range(y0, y1 + 1)))
        self.grow([(x0, y0), (x1, y1)])

    def soft_tick(self, now):
        """The soft brush, forty times a second while the probe is near (five times, to see it come): where the
        probe is, how high, how fast, how far over; what that makes of the brush (feel()); and its dabs from where
        the stroke last was to there, laid into a copy of the canvas and put onto it. A stroke begins when there is
        something to draw (the probe within FAR_MM with the opacity by height, else a press) and ends a quarter
        of a second after there last was: then it is one stroke for undo and the replay, as any tool's."""
        W, H = self.W, self.H
        sample = probe_now(MAGNET, time.time())
        if sample is None and self.down:
            sample = (*self.pointer, 0.0, 0.0)  # a mouse, pressed: on the glass, upright
        far = float(self.feel["reach"])
        self.soft_near = sample is not None and (self.down or sample[2] < 2 * far)
        drawing = sample is not None and (self.down or (self.feel["opacity"] == "height" and sample[2] < far))
        if drawing and self.on(round(sample[0]), round(sample[1])) != "canvas":
            drawing = False  # (nothing under the bar or a column: the wand is over them to choose, and they stay)
        if self.soft is not None and (now - self.soft.seen > 0.25 or len(self.soft.op.pts) >= SOFT_DABS):
            self.soft_end()  # (no dab for a quarter of a second: the wand is up, or still, or over a column. Or the stroke is long enough to be one)
        if not drawing:
            if self.soft is not None:
                self.soft.at = None  # (where it comes back is not joined to where it left)
            return
        x, y, height, lean = sample
        p = (max(-20, min(W + 20, round(x))), max(-20, min(H + 20, round(y))))
        if self.soft is None:
            self.send()
            op = SimpleNamespace(tool="brush", colour=self.colour, size=self.size, mirror=self.mirror, pts=[], dabs=[], seed=0.0, hue=self.hue, h=self.hue)
            self.soft = SimpleNamespace(op=op, buf=bytearray(self.canvas.get_image(0, 0, W, H, X.ZPixmap, 0xFFFFFFFF).data), at=None, t=now, speed=0.0, seen=now)
        s = self.soft
        op, gone = s.op, 0.0 if s.at is None else math.dist(p, s.at)
        if s.at is not None and now > s.t:
            s.speed += 0.4 * (gone / (now - s.t) - s.speed)
        if gone > JUMP:  # (the fit jumped, or the wand came down somewhere else: not joined)
            s.at, s.t = None, now
        alpha, wide, hard = feel(self.feel, height, s.speed, lean)
        r2, hard4 = max(1, min(48, round(1.5 * op.size * wide))), round(4 * hard)
        places = [p] if s.at is None else dabs_between(s.at, p, r2 / 2)
        if not places:
            return  # (not far enough from the last dab for another)
        s.at, s.t = places[-1], now
        each, box = 1 - (1 - min(alpha, 0.999)) ** 0.35, None  # a dab's own share of the colour: a stroke's dabs lie three or four deep, and together make the opacity
        if alpha <= 0.02:
            return
        s.seen = now
        for q in places:
            op.pts.append(q), op.dabs.append((r2, hard4, each))
            new = self.soft_dab(op, s.buf, q, r2, hard4, each)
            if new:
                box = new if box is None else (min(box[0], new[0]), min(box[1], new[1]), max(box[2], new[2]), max(box[3], new[3]))
        if box:
            self.soft_put(s.buf, box)

    def soft_end(self):  # the soft brush's stroke is over (the probe has gone up, or something else is to be done): it is kept, as any stroke
        s, self.soft = self.soft, None
        if s is None:
            return
        self.update()
        if s.op.pts:
            self.done(s.op)

    def keep_feel(self):
        try:
            os.makedirs(FOLDER, exist_ok=True)
            whole(os.path.join(FOLDER, FEEL_FILE), "".join("%s=%s\n" % (name, self.feel[name]) for name in FEELS + ("reach",)).encode())
        except OSError:
            pass  # (not kept: it holds until the app is left)

    def shape(self, to, op):
        """A shape, from where the press came down to where the pointer is, and its mirrors:
        onto the window while it is pulled, onto the canvas when it is let go. -> its box."""
        W, H = self.W, self.H
        copies = list(zip(*[mirrors(op.mirror, x, y, W, H) for x, y in outline(op.tool, *op.pts[0], *op.pts[-1])]))  # each copy's points
        width = 0 if op.size <= 1 or op.tool in ("frect", "foval") else op.size
        if op.tool in ("frect", "foval"):
            self.ink(op.colour)
            for c in copies:
                to.fill_poly(self.gc, X.Complex, X.CoordModeOrigin, list(c))
        self.ink(op.colour, width)
        to.poly_segment(self.gc, [(*p, *q) for c in copies for p, q in zip(c, c[1:])])  # (round ends make round corners: no joins are needed)
        xs, ys = [p[0] for c in copies for p in c], [p[1] for c in copies for p in c]
        return (min(xs) - width - 1, min(ys) - width - 1, max(xs) + width + 1, max(ys) + width + 1)

    def rubber(self):  # the shape being pulled, on the window (move() has put back from the canvas what was shown of it before)
        op = self.stroke
        xs, ys = zip(*[m for x, y in outline(op.tool, *op.pts[0], *op.pts[-1]) for m in mirrors(op.mirror, x, y, self.W, self.H)])
        new = (min(xs) - op.size, min(ys) - op.size, max(xs) + op.size, max(ys) + op.size)
        if self.bar_up and (new[1] < BAR or new[0] < SIDE):
            self.show(0, 0, self.W - 1, 0)  # (it reaches under the bar or a column: they go first)
        self.shown = self.shape(self.win, op)

    def fill(self, op):  # the patch under the first point, filled -> whether anything changed
        W, H = self.W, self.H
        self.send()
        data = bytearray(self.canvas.get_image(0, 0, W, H, X.ZPixmap, 0xFFFFFFFF).data)
        rows = flood(data, W, H, *op.pts[0], op.colour)
        if rows:
            self.put(self.canvas, 0, rows[0], W, rows[1] - rows[0] + 1, bytes(data[4 * W * rows[0]:4 * W * (rows[1] + 1)]))
            self.grow([(0, rows[0]), (W - 1, rows[1])])
        return bool(rows)

    def wipe_canvas(self):
        self.send()
        self.ink(0)
        self.canvas.fill_rectangle(self.gc, 0, 0, self.W, self.H)
        self.grow([(0, 0), (self.W - 1, self.H - 1)])

    def done(self, op=None):
        """The canvas has changed and stands: kept for undo, counted, and to be written.
        `op` is what was done, for the replay; None for a picture that was opened, which no
        replay can draw: the replay then begins from it. So it does when undo has gone back
        past its strokes and something new is drawn, and when it holds LOG_POINTS."""
        whole_canvas = (self.copy, self.canvas, 0, 0, self.W, self.H, 0, 0)
        if op is not None and self.at < 0:
            self.base.copy_area(self.copy, self.kept[self.history.slot()], 0, 0, self.W, self.H, 0, 0)
            self.log, self.at, self.points = [], 0, 0
        if op is None or self.points > LOG_POINTS:
            self.base.copy_area(*whole_canvas)
            self.log, self.at, self.points = [], 0, 0
        else:
            del self.log[self.at:]
            self.log.append(op)
            self.at, self.points = self.at + 1, self.points + len(op.pts)
        self.kept[self.history.push()].copy_area(*whole_canvas)
        self.unsaved, self.serial = True, self.serial + 1

    def undo(self, way):  # -1: undo; 1: redo
        slot = None if self.stroke is not None else self.history.step(way)
        if slot is None:
            return
        self.canvas.copy_area(self.copy, self.kept[slot], 0, 0, self.W, self.H, 0, 0)
        self.at, self.unsaved, self.serial = self.at + way, True, self.serial + 1
        self.grow([(0, 0), (self.W - 1, self.H - 1)])

    # -- the replay and the wipe: generators, a step of each a picture --
    def start(self, steps, takes):  # takes: a touch or a key ends it and is nothing more (the replay); or is still itself (the wipe, a third of a second)
        self.fly_to(None)
        self.anim, self.anim_due, self.anim_takes = steps, 0.0, takes

    def replay(self):
        ops = self.log[:max(0, self.at)]
        first = max([i + 1 for i, op in enumerate(ops) if op.tool == "clear"], default=0)  # (from the last clearing: what was before it is not in the picture)
        self.send()
        if first:
            self.wipe_canvas()
        else:
            self.canvas.copy_area(self.copy, self.base, 0, 0, self.W, self.H, 0, 0)
        self.grow([(0, 0), (self.W - 1, self.H - 1)])
        per, n = pace(sum(len(op.pts) if op.tool not in DRAGGED else 8 for op in ops[first:])), 0
        for op in ops[first:]:
            for i in range(len(op.pts) if op.tool not in DRAGGED else 1):  # (a shape is one thing: it comes whole, and stands as long as eight points)
                if op.tool in DRAGGED:
                    self.send()
                    box = self.shape(self.canvas, op)
                    self.grow([box[:2], box[2:]])
                elif op.tool == "fill":
                    self.fill(op)
                else:
                    self.step(op, i)
                n += 8 if op.tool in DRAGGED or op.tool == "fill" else 1
                if n >= per:
                    n = 0
                    yield
        for _ in range(FPS // 2):  # (the finished picture stands a moment before the bar is back over it)
            yield

    def wipe(self, old, gx, gy):
        """The picture that was (`old`: the canvas is black already) sliding off the window,
        the way that is down as the tilt sensor has it (straight down with none, or lying
        flat), faster as it goes."""
        W, H, n = self.W, self.H, math.hypot(gx, gy)
        dx, dy = (gx / n, gy / n) if n > 0.3 else (0.0, 1.0)
        far = W * abs(dx) + H * abs(dy)
        self.bar_up = False
        for k in range(1, 11):
            x, y = round(dx * far * (k / 10) ** 2), round(dy * far * (k / 10) ** 2)
            self.win.copy_area(self.copy, old, 0, 0, W, H, x, y)
            self.ink(0)
            self.win.poly_fill_rectangle(self.gc, [(0 if x > 0 else W + x, 0, abs(x), H), (0, 0 if y > 0 else H + y, W, abs(y))])
            yield

    def end_anim(self):  # over, or ended by a touch: the canvas is the picture as it stands, exactly, and the bar is back
        self.anim, self.dirty, self.segs = None, None, []
        self.canvas.copy_area(self.copy, self.kept[self.history.slot()], 0, 0, self.W, self.H, 0, 0)
        self.bar_up = self.bar_wanted
        self.repaint()

    def clear(self, gx=0.0, gy=1.0):  # the canvas black (undo brings it back), the old picture sliding off
        old = self.kept[self.history.slot()]
        self.wipe_canvas()
        self.dirty = None  # (the wipe shows it)
        self.done(SimpleNamespace(tool="clear", pts=[]))
        self.start(self.wipe(old, gx, gy), False)

    # -- the bar and the screens --
    def dwell(self, allowed):  # the desktop's hold-still-to-click: not on the canvas, where it would plant dots. And the ball with it: on the canvas it is the colour wheel's (deskd.py sends its steps as keys: turn()); on a screen and in a folder's panel it is the pointer, for whoever has no wand in the hand
        for name in (self.no_dwell, self.ball_keys):
            if allowed:
                self.win.delete_property(name)
            else:
                self.win.change_property(name, Xatom.CARDINAL, 32, [1])

    def bar(self):
        if not self.bar_up:
            return
        win, W, lit = self.win, self.W, "menu" if self.screen in ("gallery", "detail") else self.screen
        self.ink(0)
        win.fill_rectangle(self.gc, 0, 0, W, BAR - 1)
        self.put(win, 0, BAR - 1, W, 1, self.rule)  # the rule under it, as under the Light skin's line
        for name, (x, y, w, h) in bar_boxes(W).items():
            mid = [(x + w // 2, (BAR - 1) // 2)]
            if name == "leave":
                if not self.light:  # (deskd.py's arrow, drawn as it draws it: the same thing in the same place in both skins)
                    self.ink(WHITE)
                    win.poly_line(self.gc, X.CoordModeOrigin, [(6, 2), (2, 6), (6, 10)])
            elif name == "tools":
                self.draw(win, icon(self.tool, 11), mid)
            elif name == "colours":  # the colour, as a chip (black: its edge)
                self.draw(win, [("box", self.colour, -8, -5, 16, 10)] + ([("line", WHITE, [(-8, -5), (7, -5), (7, 4), (-8, 4), (-8, -5)], 0)] if self.colour == 0 else []), mid)
            elif name == "brush":  # a dot of the brush's size, on the mirror's lines
                self.draw(win, axes(self.mirror, 7) + [("disc", WHITE, 0, 0, self.size / 2)], mid)
            else:
                self.draw(win, icon(name, 11), mid)
            if name in (self.armed, lit) or (self.mark_shown and self.screen is None and name == DRUM[self.mark]):  # pressed, the drum's mark, or the screen that shows: boxed
                self.ink(WHITE if name == lit and name != self.armed else YELLOW)
                win.rectangle(self.gc, x, 0, w - 1, BAR - 2)
        if self.screen is None:
            self.sides()

    def sides(self):  # the column under the bar: five folders, each with a picture of what it holds now; a box round the open one (white) or a pressed one (yellow)
        win, H = self.win, self.H
        self.ink(0)
        win.fill_rectangle(self.gc, 0, BAR, SIDE, H - BAR)
        for what, (x, y, w, h) in side_boxes(self.W, H).items():
            name, mid = what[1], [(x + w // 2, y + h // 2)]
            if name == "tools":
                self.draw(win, icon(self.tool, 11), mid)
            elif name == "colours":  # the colour, as a chip (black: its edge)
                self.draw(win, [("box", self.colour, -4, -5, 8, 10)] + ([("line", WHITE, [(-4, -5), (3, -5), (3, 4), (-4, 4), (-4, -5)], 0)] if self.colour == 0 else []), mid)
            elif name == "brush":  # a dot of the brush's size, on the mirror's lines
                self.draw(win, axes(self.mirror, 6) + [("disc", WHITE, 0, 0, min(self.size, 11) / 2)], mid)
            else:
                self.draw(win, icon(name, 11), mid)
            if what == self.armed or name == self.fly:
                self.ink(YELLOW if what == self.armed else WHITE)
                win.rectangle(self.gc, x, y, w - 1, h - 1)

    # -- the folders: a panel beside the column while the pointer is on a folder or in its panel --
    def fly_to(self, name):
        """That folder's panel open, or with None none. The one that was open goes first, the canvas back where it
        stood. While one is open its tiles are self.tiles, as a screen's are, and the desktop's hold-still-to-click
        is let through: over a tile it chooses."""
        self.fly_open = self.fly_close = None
        if name == self.fly:
            return
        if self.fly is not None:
            x, y, w, h = self.fly_box
            self.fly, self.tiles, self.under, self.message = None, [], None, ""
            self.send()
            self.show(x, y, x + w - 1, y + h - 1)
        if name is not None:
            self.soft_end()
            self.fly, now = name, time.monotonic()
            self.fly_box, self.tiles = fly(name, self.W, self.H)
            self.fly_wand, self.fly_seen, self.fly_look = probe_now(MAGNET, time.time()) is not None, now, now + 0.5
            chosen = {"tools": ("tool", self.tool), "colours": ("colour", self.colour), "brush": ("size", min(SIZES, key=lambda n: abs(n - self.size)))}.get(name)
            self.ring = next((i for i, (what, _) in enumerate(self.tiles) if what == chosen), -1)  # the ring begins on what is chosen now (none in a folder of things to do)
            self.fly_paint()
        self.dwell(name is not None)
        self.sides()

    def fly_paint(self):  # all of the open panel: its edge, a row's name over each of the Feel's rows, its tiles, its top line
        x, y, w, h = self.fly_box
        self.ink(0)
        self.win.fill_rectangle(self.gc, x, y, w, h)
        self.ink(WHITE)
        self.win.rectangle(self.gc, x, y, w - 1, h - 1)
        if self.fly == "feel":
            for r, name in enumerate(FEELS + ("reach",)):
                self.text(self.win, self.small, CYAN, x + 3, self.tiles[4 * r][1][1] - 2, {"opacity": "Opacity follows", "width": "Width follows", "hardness": "Hardness follows", "reach": "Height: begins at"}[name])
        for i in range(len(self.tiles)):
            self.tile(i)
        self.fly_note()

    def fly_note(self):  # the panel's top line: what was just done; else the name of what the pointer is on; else the folder's own
        x, y, w, _ = self.fly_box
        words = self.message or (title(self.under) if isinstance(self.under, tuple) else SCREENS[self.fly])
        self.ink(0)
        self.win.fill_rectangle(self.gc, x + 1, y + 1, w - 2, FLY_NOTE)
        self.text(self.win, self.small, YELLOW if isinstance(self.under, tuple) or self.message else WHITE, x + 3, y + FLY_NOTE - 1, words[:(w - 5) // 5])

    def hover(self, x, y, now):
        """The pointer has moved over the canvas's window with nothing pressed. On a folder: that one is to open, if
        it stays there FLY_OPENS_S (tick()). In the open panel: the tile under it is ringed and named. Off both: the
        panel is to close, FLY_CLOSES_S on."""
        if not self.bar_up or self.anim is not None:
            return
        what = self.on(x, y)
        if isinstance(what, tuple) and what[0] == "folder":
            self.fly_close = None
            if what[1] == self.fly:
                self.fly_open = None
            elif self.fly_open is None or self.fly_open[0] != what[1]:
                self.fly_open = (what[1], now + FLY_OPENS_S)
            return
        self.fly_open = None
        if self.fly is None:
            return
        if isinstance(what, str):  # off it: the canvas, or the bar
            what = None
            if self.fly_close is None:
                self.fly_close = now + FLY_CLOSES_S
        else:
            self.fly_close = None
        if what != self.under:
            self.under, self.message = what, ""
            at = next((i for i, (t, _) in enumerate(self.tiles) if t == what), None)
            if at is not None and at != self.ring:
                self.ring_to(at)
            else:
                self.fly_note()

    def tile(self, i):  # one tile of the screen, in its own room: what it shows, then its ring
        what, (x, y, w, h) = self.tiles[i]
        win, kind, mid = self.win, what[0], [(x + w // 2, y + h // 2)]
        if kind == "field":
            win.copy_area(self.copy, self.field_pix, x, y - self.tiles[len(PALETTE)][1][1], w, h, x, y)
        else:
            self.ink(0)
            win.fill_rectangle(self.gc, x, y, w, h)
        if kind == "tool":
            self.draw(win, icon(what[1], 21), mid)
        elif kind == "colour":  # a chip smaller than its tile: the screen is not all lit
            self.draw(win, [("box", what[1], 4 - w // 2, 4 - h // 2, w - 8, h - 8)] + ([("line", WHITE, [(4 - w // 2, 4 - h // 2), (w // 2 - 4, 4 - h // 2), (w // 2 - 4, h // 2 - 4), (4 - w // 2, h // 2 - 4), (4 - w // 2, 4 - h // 2)], 0)] if what[1] == 0 else []), mid)
        elif kind == "size":
            self.draw(win, [("disc", WHITE, 0, 0, what[1] / 2)], mid)
        elif kind == "sym":
            self.draw(win, icon("sym-" + what[1], 21), mid)
        elif kind == "do" and w < 60:  # (in the menu's folder: the picture alone, its name on the panel's top line)
            self.draw(win, icon(what[1], 15), mid)
        elif kind == "do":
            self.draw(win, icon(what[1], 15), [(x + 13, y + h // 2)])
            self.text(win, self.mid, WHITE, x + 25, y + h // 2 + 4, title(what))
        elif kind == "any":
            self.draw(win, icon("any", 15), mid)
        elif kind == "feel":  # what it follows, in a word; the one that holds in yellow, underlined
            words, holds = {"none": "same", "height": "height", "speed": "speed", "tilt": "lean"}.get(what[2], what[2] + "mm"), self.feel[what[1]] == what[2]
            self.text(win, self.small, YELLOW if holds else WHITE, x + max(0, (w - 5 * len(words) + 1) // 2), y + h // 2 + 3, words)
            if holds:
                self.ink(YELLOW)
                win.fill_rectangle(self.gc, x + 4, y + h // 2 + 6, w - 8, 1)
        elif kind == "page":
            self.text(win, self.mid, WHITE, x + (w - 42) // 2, y + h // 2 + 4, "< newer" if what[1] < 0 else "older >")
        elif kind == "pic":
            small = self.thumb(what[1], 3)
            if small:
                self.put(win, x + (w - small[0]) // 2, y + (h - small[1]) // 2, *small)
            else:
                self.text(win, self.mid, WHITE, x + w // 2 - 3, y + h // 2 + 4, "?")
        elif kind != "field":  # the picture's three: words in a box
            words, colour = {"open": "Open", "delete": "Sure?" if self.sure else "Delete", "back": "Back"}[kind], 0xFF3030 if kind == "delete" and self.sure else WHITE
            self.ink(colour)
            win.rectangle(self.gc, x + 2, y + 3, w - 5, h - 7)
            self.text(win, self.mid, colour, x + (w - 6 * len(words)) // 2, y + h // 2 + 4, words)
        if what == self.armed or i == self.ring:  # pressed: yellow; the ringed one (the wheel's, and Return's): white
            self.ink(YELLOW if what == self.armed else WHITE)
            win.rectangle(self.gc, x, y, w - 1, h - 1)
            if what == self.armed:
                win.rectangle(self.gc, x + 1, y + 1, w - 3, h - 3)

    def note(self):  # the bottom line: what was just done; else the name of what the pointer is on; else of the ringed tile
        if self.screen is None:  # (the canvas has no bottom line: an open folder's panel says it on its own top line)
            return self.fly_note() if self.fly is not None else None
        W, H, words = self.W, self.H, self.message
        if not words and self.tiles:
            words = title(self.under if isinstance(self.under, tuple) else self.tiles[self.ring][0], self.sure)
        self.ink(0)
        self.win.fill_rectangle(self.gc, 0, H - NOTE, W, NOTE)
        self.text(self.win, self.small, WHITE, 2, H - 3, (words or SCREENS[self.screen])[:(W - KEYS_TAB[0] - 2) // 5])

    def say(self, words):
        self.message = words
        self.note()

    def read(self, name):
        """A gallery file as a picture of the screen's size, three bytes a pixel; OSError or
        ValueError if it cannot be read. The last one read is kept: its small picture, its
        half and the opening of it are one reading (another program's PNG of 1024 a side is
        seconds of undoing its filters here)."""
        if self.was_read[0] != name:
            with open(os.path.join(FOLDER, name), "rb") as f:
                self.was_read = (name, fit(*png_read(f.read(4 << 20)), self.W, self.H))
        return self.was_read[1]

    def thumb(self, name, k):  # a gallery picture at one k-th of its size, as the server takes it (made once); None if it cannot be read
        if (name, k) not in self.thumbs:
            try:
                self.thumbs[name, k] = for_server(self.read(name), self.W, self.H, k)
            except (OSError, ValueError):
                self.thumbs[name, k] = None
        return self.thumbs[name, k]

    def repaint(self):  # all of the window
        W, H = self.W, self.H
        if self.screen is None:
            self.show(0, 0, W - 1, H - 1)
        else:
            self.ink(0)
            self.win.fill_rectangle(self.gc, 0, BAR, W, H - BAR)
            if self.screen == "colours":
                if self.field_pix is None:  # the field: every hue across, 23 shades down, each drawn two rows high (3105 colours worked out once)
                    (x, y, w, h), rows = self.tiles[len(PALETTE)][1], self.tiles[-1][1][1] + self.tiles[-1][1][3] - self.tiles[len(PALETTE)][1][1]
                    self.field_pix = self.win.create_pixmap(W, rows, self.depth)
                    lines = [b"".join(struct.pack("<I", field(u / W, v / (rows // 2))) for u in range(W)) for v in range(rows // 2)]
                    self.put(self.field_pix, 0, 0, W, rows // 2 * 2, b"".join(line + line for line in lines))
            if self.screen == "detail":
                half = self.thumb(self.pic, 2)  # the picture at half its size, and its name under it
                if half:
                    self.put(self.win, 2, BAR + 4, *half)
                self.text(self.win, self.small, WHITE, 2, BAR + 4 + H // 2 + 10, title(("pic", self.pic))[:(W // 2) // 5] if half else "cannot be read")
            if self.screen == "feel":  # each row's name over it
                for r, name in enumerate(FEELS + ("reach",)):
                    self.text(self.win, self.small, CYAN, 2, BAR + r * ((H - BAR - NOTE) // 4) + 8, {"opacity": "Opacity follows", "width": "Width follows", "hardness": "Hardness follows", "reach": "Height: it begins at"}[name])
            if self.screen == "gallery" and not self.pics:
                for n, words in enumerate(("No pictures yet.", "Menu, then Save,", "keeps this one.")):
                    self.text(self.win, self.mid, WHITE, (W - 6 * len(words)) // 2, BAR + 50 + 14 * n, words)
            for i in range(len(self.tiles)):
                self.tile(i)
            self.note()
        self.bar()

    def go(self, screen):
        """Another screen, or with None the canvas. The bar stays where it is; a screen's
        tiles come under it."""
        self.soft_end()
        self.fly_to(None)
        was, self.screen = self.screen, screen
        self.armed = self.under = None
        if was is None and screen is None:
            return  # (the canvas, from the canvas: nothing to draw)
        if (was is None) != (screen is None):
            self.win.change_attributes(event_mask=self.masks[screen is not None])
            self.dwell(screen is not None)
            self.seen = [None, None]  # (a shake while a screen showed is not answered when the canvas is back)
        self.bar_up = self.bar_wanted or screen is not None
        if screen == "gallery":
            self.page = max(0, min(self.page, (len(self.pics) - 1) // 6))
        self.tiles = tiles(screen, self.W, self.H, self.pics, self.page)
        now = {"tools": ("tool", self.tool), "colours": ("colour", self.colour), "brush": ("size", min(SIZES, key=lambda n: abs(n - self.size)))}.get(screen)
        self.ring = next((i for i, (what, _) in enumerate(self.tiles) if what == now), 0)  # the ring begins on what is chosen now
        self.message = ""
        self.dirty = None
        self.repaint()

    def on(self, x, y):  # the thing at a place: one of the bar's (its name), a tile (what it is), "canvas", or None
        if self.bar_up and y < BAR:
            name = next((name for name, (bx, _, bw, _) in bar_boxes(self.W).items() if bx <= x < bx + bw), None)
            return None if name == "leave" and self.light else name
        if self.screen is None:
            fx, fy, fw, fh = self.fly_box
            if self.fly is not None and fx <= x < fx + fw and fy <= y < fy + fh:  # in the open folder's panel: a tile of it (None on its top line and its edge)
                return next((what for what, (tx, ty, tw, th) in self.tiles if tx <= x < tx + tw and ty <= y < ty + th), None)
            if self.bar_up and x < SIDE:  # one of the column's folders (None under the last)
                return next((what for what, (bx, by, bw, bh) in side_boxes(self.W, self.H).items() if bx <= x < bx + bw and by <= y < by + bh), None)
            return "canvas"
        return next((what for what, (tx, ty, tw, th) in self.tiles if tx <= x < tx + tw and ty <= y < ty + th), None)

    def arm(self, what):  # what the press is on now (None: it has left what it came down on), shown
        was, self.armed = self.armed, what
        if was != what:
            if isinstance(was, str) or isinstance(what, str) or self.screen is None:  # (on the canvas a tuple is a column's thing)
                self.bar()
            for i, (t, _) in enumerate(self.tiles):
                if t in (was, what):
                    self.tile(i)

    def ring_to(self, i):
        was, self.ring, self.message = self.ring, i, ""
        for j in {was, i} - {-1}:  # (-1: no ring, in a folder with nothing chosen)
            self.tile(j)
        self.note()

    # -- what a tap does --
    def act(self, what, x=None, y=None):
        if what != ("delete",):
            self.sure = False
        self.message = ""
        if what in DRUM:
            self.mark = DRUM.index(what)  # (the drum goes on from what was last taken)
        if what == "leave":
            return self.back()
        if what == "undo":
            self.go(None)
            return self.undo(-1)
        if what in ON_BAR:  # the bar's lit thing is the way back to the canvas
            return self.go(None if what == ("menu" if self.screen in ("gallery", "detail") else self.screen) else what)
        kind = what[0]
        if kind == "folder":  # (a tap on a folder opens it at once)
            return self.fly_to(what[1])
        if kind != "feel":
            self.fly_to(None)  # chosen in a folder's panel: the panel goes (the Feel's stays: its four are set one after another)
        if kind == "do":
            return self.do(what[1])
        if kind == "any":  # any colour: the picker every app has, over this window until it is done
            import picker
            chosen = picker.pick(self.colour, "Colour")
            if chosen is not None:
                self.colour = chosen
                if self.tool in ("rainbow", "eraser", "pick"):
                    self.tool = "pen"
            return self.repaint()
        if kind == "feel":  # the screen stays: the three are set one after another
            self.feel[what[1]] = what[2]
            self.keep_feel()
            if self.tool != "brush":  # (only the soft brush has a feel: whoever sets one means to draw with it, as whoever picks a colour means the pen)
                self.tool = "brush"
                self.bar()
            for i in range(len(self.tiles)):
                self.tile(i)
            return self.say(title(what))
        if kind == "pic":
            self.pic = what[1]
            return self.go("detail")
        if kind == "page":
            self.page += what[1]
            return self.go("gallery")
        if kind == "back":
            return self.back()
        if kind == "open":
            return self.open_pic()
        if kind == "delete":
            if not self.sure:  # the first tap only asks
                self.sure = True
                self.tile(1)
                return self.say(title(what, True))
            try:
                os.unlink(os.path.join(FOLDER, self.pic))
            except OSError:
                pass
            if number(self.pic) == self.saved[1]:
                self.saved = (-1, 0)  # (the copy "Save" made of the canvas as it stands is the one that went: it is not saved any more)
            self.sure, self.pics, self.was_read = False, listing(FOLDER), (None, b"")
            self.thumbs = {key: small for key, small in self.thumbs.items() if key[0] != self.pic}  # (a later picture may get its number)
            return self.go("gallery")
        if kind == "tool":
            if what[1] == "pick" and self.tool != "pick":
                self.before_pick = self.tool
            self.tool = what[1]
        elif kind in ("colour", "field"):
            if kind == "field":  # where it was tapped; by the wheel and Return, the cell's middle
                (fx, fy, fw, fh), top = next(box for t, box in self.tiles if t == what), self.tiles[len(PALETTE)][1][1]
                x, y = (fx + fw // 2, fy + fh // 2) if x is None else (x, y)
                self.colour = field(x / self.W, (y - top) / (2 * fh))
            else:
                self.colour = what[1]
            if self.tool in ("rainbow", "eraser", "pick"):
                self.tool = "pen"  # (those have no use for a colour: whoever chooses one means to draw with it)
        elif kind == "size":
            self.size = what[1]
        elif kind == "sym":
            self.mirror = what[1]
        if self.screen is None:  # (chosen in a column: the canvas is there already)
            self.soft_end()
            return self.bar()
        self.go(None)

    def do(self, name):  # the menu's things (and their keys)
        if name in ("undo", "redo"):
            self.go(None)
            self.undo(-1 if name == "undo" else 1)
        elif name == "clear":
            self.go(None)
            self.clear()
        elif name == "save":
            if self.screen != "menu":
                self.go("menu")  # (its bottom line says what came of it)
            self.say(self.save())
        elif name == "gallery":
            self.pics, self.page = listing(FOLDER), 0
            self.go("gallery")
        elif name == "replay":
            if self.at > 0:
                self.go(None)
                self.start(self.replay(), True)
            else:
                if self.screen != "menu":
                    self.go("menu")
                self.say("Nothing to replay yet")
        elif name == "feel":
            self.go("feel")
        else:
            self.alive = False

    def save(self):  # a copy into the gallery -> what to say of it
        if self.saved[0] == self.serial:
            return "Already saved as %d" % self.saved[1]
        try:
            os.makedirs(FOLDER, exist_ok=True)
            name = next_name(FOLDER)
            whole(os.path.join(FOLDER, name), png_bytes(self.W, self.H, from_server(self.canvas.get_image(0, 0, self.W, self.H, X.ZPixmap, 0xFFFFFFFF).data)))
        except OSError:
            return "Could not save it"
        self.saved = (self.serial, number(name))
        return "Saved: picture %d" % number(name)

    def open_pic(self):  # the gallery's picture onto the canvas (undo brings the old one back)
        try:
            data = for_server(self.read(self.pic), self.W, self.H)
        except (OSError, ValueError):
            return self.say("This one cannot be read")
        self.put(self.canvas, 0, 0, *data)
        self.done()
        if number(self.pic) is not None:
            self.saved = (self.serial, number(self.pic))
        self.go(None)

    def back(self):  # Escape, and the corner: the screen before; from the canvas, out
        if self.screen is None:
            self.alive = False
        else:
            self.go(UP.get(self.screen))

    def resize(self, by):
        self.size = max(1, min(12, self.size + by))
        self.bar()

    # -- events --
    def press(self, x, y, t):
        if self.anim is not None:  # a touch ends the replay, and is nothing else
            self.end_anim()
            if self.anim_takes:
                return
        if t - self.tap[0] < 400 and abs(x - self.tap[1]) + abs(y - self.tap[2]) < 12:
            return  # the second press of a double tap, or the probe bouncing where it tapped: not a tap more, nor a dot on the canvas the tap brought back
        self.press_at, what = (t, x, y), self.on(x, y)
        self.fly_open = None
        if what != "canvas":
            return self.arm(what)
        self.fly_to(None)  # (a touch on the canvas beside an open panel draws, and the panel is gone)
        if self.tool == "pick":
            self.picking = True
            return self.pick(x, y)
        if self.tool == "brush":  # (its stroke is soft_tick()'s: this only says a press is down, which is all a mouse has)
            self.down, self.pointer, self.soft_due = True, (x, y), 0.0
            return
        op = SimpleNamespace(tool=self.tool, colour=0 if self.tool == "eraser" else self.colour, size=self.size, mirror=self.mirror, pts=[(x, y)], seed=random.random(), hue=self.hue, h=self.hue)
        if op.tool == "fill":  # at once, and whole
            if self.fill(op):
                self.done(op)
            return
        self.stroke, self.last, self.far, self.shown, self.spray_due = op, (x, y), None, None, time.monotonic() + 1 / FPS
        if op.tool in DRAGGED:
            op.pts.append((x, y))
        else:
            self.step(op, 0)

    def move(self, x, y):
        op = self.stroke
        if self.down:
            self.pointer = (x, y)
            return
        if op is None:
            if self.picking:
                self.pick(x, y)
            elif self.armed is not None or self.screen is not None:
                what = self.on(x, y)
                self.arm(touch(self.armed, "move", what)[0])
                if what != self.under and self.screen is not None:  # the bottom line names what the pointer is on
                    self.under, self.message = what, ""
                    self.note()
            elif self.screen is None:
                self.hover(x, y, time.monotonic())
            return
        if op.tool in DRAGGED:  # (the end jumps with the pointer and comes back with it: nothing is drawn for good until the press is let go)
            op.pts[1], self.last = (x, y), (x, y)
            if self.shown is not None:
                self.show(*self.shown)
                self.shown = None  # (drawn once for all the moves that came together: update())
            return
        through, self.far = steady(self.last, self.far, (x, y))
        for p in through:
            self.last = p
            if p == op.pts[-1] or (op.tool in STAMPS and math.dist(p, op.pts[-1]) < 2 * (4 + 1.5 * op.size)):
                continue  # no further; or a stamp, which wants room beside the last
            op.pts.append(p)
            self.step(op, len(op.pts) - 1)
            self.spray_due = time.monotonic() + 1 / FPS

    def release(self, x, y):
        if self.picking:  # the dropper has its colour: the tool that was is back (the pen, if that one has no use for a colour: the colour was picked to draw with)
            self.picking, self.tool = False, "pen" if self.before_pick in ("rainbow", "eraser") else self.before_pick
            return self.bar()
        if self.down:
            self.down = False
            return
        op = self.stroke
        if op is None:
            what = self.on(x, y)
            tapped = touch(self.armed, "release", what)[1]
            self.arm(None)
            if tapped is not None:
                self.tap = self.press_at
                self.act(tapped, x, y)
            return
        if op.tool not in DRAGGED or math.dist((x, y), self.last) <= JUMP:  # where it was let go counts (a stroke's far place that waited is borne out by it), unless the probe jumped as it lifted
            self.move(x, y)
        if op.tool in DRAGGED:
            box = self.shape(self.canvas, op)
            self.grow([box[:2], box[2:]])
        self.update()
        self.stroke, self.shown, self.hue = None, None, op.h
        self.done(op)
        if self.bar_wanted and not self.bar_up:  # the stroke went into the bar's rows: the bar is back over them
            self.bar_up = True
            self.bar()

    def pick(self, x, y):  # the colour under the dropper, onto the bar as it goes
        x, y = max(0, min(self.W - 1, x)), max(0, min(self.H - 1, y))
        b, g, r = self.canvas.get_image(x, y, 1, 1, X.ZPixmap, 0xFFFFFFFF).data[:3]
        if r << 16 | g << 8 | b != self.colour:
            self.colour = r << 16 | g << 8 | b
            self.bar()

    def wheel(self, way):  # 1: towards the user (X's button 5), as listapp pages
        if self.stroke is not None or self.anim is not None:
            return
        if self.screen is None:  # the canvas: the drum's mark over the bar's things (its push takes: key())
            if self.bar_up:
                self.mark, self.mark_until, self.mark_shown = drum_to(self.mark, way), time.monotonic() + MARK_S, True
                self.bar()
        elif self.tiles:
            self.ring_to((self.ring + way) % len(self.tiles))

    def turn(self, now):
        """The ball's steps and presses that came together (self.rolled), on the colour wheel: taken once for all of
        them, since a roll is a line of them every 4 ms and the bar is many requests to draw. The step that brings
        the wheel up only shows it, where the colour is: nothing changes unseen, and a step nobody rolled (the
        wand's magnet trips the ball's switches: ../fit.h's fit_holder_busy stops most of those, not all) is a
        wheel shown for a second and not another colour, nor the rainbow pen gone. A press counts at once."""
        (dx, dy, pushes), self.rolled = self.rolled, [0, 0, 0]
        if self.screen is not None or self.fly is not None or self.anim is not None or self.picking:
            return  # (on a screen and in a panel deskd.py sends none of the ball's: these were a keyboard's keypad. A replay and the dropper are left to themselves)
        dial = dial_of(self.colour, self.dial)
        if self.dial_at is not None or pushes:
            dial = dial_turn(dial, dx, dy, pushes)
            if dial_colour(dial) != self.colour:  # as a colour from the palette (act()): the pen for the tools that have no use for one, the soft brush's stroke over, the chips
                self.colour = dial_colour(dial)
                if self.tool in ("rainbow", "eraser", "pick"):
                    self.tool = "pen"
                # ponytail: a stroke being drawn keeps the colour it began with, and the soft brush's ends here (a stroke more to undo for
                # each turn that finds one). A colour kept with each point of a stroke would let it change on the way. Not yet worth it:
                # Hubba does not count the ball's steps while the wand moves (../toy.h, fit_holder_busy), so a roll finds the wand still
                self.soft_end()
                self.bar()
        was, self.dial, self.dial_until = self.dial_at, dial, now + DIAL_S
        self.dial_at = dial_place(was, *self.where, self.W, self.H)
        if was not in (None, self.dial_at):  # (the pointer came to where it stood: the canvas is back there)
            self.show(was[0], was[1], was[0] + DIAL_BOX - 1, was[1] + DIAL_BOX - 1)
        self.dial_paint()

    def dial_paint(self):  # the colour wheel in its square, over the canvas: one picture, black where nothing of it is lit (what is drawn under it does not shine through, and adds no light)
        data = bytearray(4 * DIAL_BOX * DIAL_BOX)
        for (x, y), colour in dial_picture(self.dial).items():
            struct.pack_into("<I", data, 4 * (y * DIAL_BOX + x), colour)
        self.put(self.win, *self.dial_at, DIAL_BOX, DIAL_BOX, bytes(data))

    def dial_gone(self, now):  # the wheel has had its second after the last step (or a screen has come over it): the canvas is back where it stood
        if self.dial_at is not None and (now >= self.dial_until or self.screen is not None):
            (x, y), self.dial_at = self.dial_at, None
            if self.screen is None:
                self.show(x, y, x + DIAL_BOX - 1, y + DIAL_BOX - 1)

    def key(self, does):
        if isinstance(does, tuple) and does[0] == "ball":  # the ball's: only counted here, and taken once a turn of run() (turn()). Not a key as the others are: it ends no stroke and shuts nothing
            self.rolled = [a + b for a, b in zip(self.rolled, does[1:])]
            return
        if self.stroke is not None or self.picking:
            return
        self.soft_end()
        self.fly_to(None)
        if self.anim is not None:
            self.end_anim()
            if self.anim_takes:
                return
        if does == "push" and self.screen is None:  # the drum's push on the canvas: the bar's thing its mark is on, as a tap on it
            self.mark_until, self.mark_shown = time.monotonic() + MARK_S, True
            self.act(DRUM[self.mark])
            self.bar()
        elif does in ("enter", "push"):
            if self.screen is None:
                self.go("tools")
            elif self.tiles:
                self.act(self.tiles[self.ring][0])
        elif does == "back":
            self.back()
        elif does == "quit":
            self.alive = False
        elif does in ("tools", "colours", "brush", "menu"):
            self.act(does)
        elif does in ("undo", "redo", "save", "gallery", "replay", "clear"):
            self.do(does)
        elif does == "mirror":
            self.mirror = MIRRORS[([name for name, _ in MIRRORS].index(self.mirror) + 1) % len(MIRRORS)][0]
            self.bar()
        elif does == "hide" and self.screen is None:
            self.bar_wanted = self.bar_up = not self.bar_wanted
            self.repaint()
        elif does in ("smaller", "bigger") and self.screen is None:
            self.resize(1 if does == "bigger" else -1)
        elif isinstance(does, tuple) and self.tiles:
            self.ring_to(toward([box for _, box in self.tiles], self.ring, *does))

    def keys_to_us(self, now):
        """The keys, asked for: when the window first shows, and when they have gone
        elsewhere (the Light skin's deskd.py gives them to whatever the pointer is over each
        time it places the windows, and its on-screen keyboard is then not over us). Twice a
        second at the most, so that two programs that both want them do not chase each other."""
        if self.viewable and not self.focused and now - self.asked > 0.5:
            self.asked = now
            self.win.set_input_focus(X.RevertToPointerRoot, X.CurrentTime)

    def event(self, e):
        if e.type == X.MotionNotify:
            self.where = (e.event_x, e.event_y)
            self.move(e.event_x, e.event_y)
        elif e.type == X.ButtonPress:
            if e.detail == 1:
                self.press(e.event_x, e.event_y, e.time)
            elif e.detail in (4, 5):
                self.wheel(1 if e.detail == 5 else -1)
        elif e.type == X.ButtonRelease:
            if e.detail == 1:
                self.release(e.event_x, e.event_y)
        elif e.type == X.KeyPress:
            does = self.keymap.get(self.d.keycode_to_keysym(e.detail, 0))
            if does is not None:
                self.key(does)
        elif e.type == X.Expose:
            if e.count == 0:
                self.viewable = True
                self.keys_to_us(time.monotonic())
                self.repaint()
        elif e.type in (X.FocusIn, X.FocusOut) and e.detail not in (X.NotifyPointer, X.NotifyPointerRoot, X.NotifyDetailNone):
            self.focused = e.type == X.FocusIn  # (not the ones that only say the pointer is over us while the keys are nobody's: those are not ours to keep)

    def tick(self, now):  # what the clock does, between the events
        if self.mark_shown and now >= self.mark_until:  # the drum's mark has had its half second
            self.mark_shown = False
            self.bar()
        self.dial_gone(now)
        if self.anim is not None and now >= self.anim_due:
            self.anim_due = now + 1 / FPS
            try:
                next(self.anim)
            except StopIteration:
                self.end_anim()
        op = self.stroke
        if op is not None and op.tool == "spray" and now >= self.spray_due:  # the can held still goes on spraying
            self.spray_due = now + 1 / FPS
            op.pts.append(op.pts[-1])
            self.step(op, len(op.pts) - 1)
        if self.tool == "brush" and self.screen is None and op is None and self.anim is None:
            if now >= self.soft_due:
                self.soft_tick(now)
                self.soft_due = now + (0.025 if self.soft_near else 0.2)
        elif self.soft is not None:
            self.soft_end()
        if self.fly_open is not None and now >= self.fly_open[1]:  # the pointer has stayed on a folder: its panel
            name, self.fly_open = self.fly_open[0], None
            if self.screen is None and op is None and not self.down and not self.picking and self.armed is None and self.anim is None and self.bar_up:
                self.fly_to(name)
        if self.fly is not None:
            if self.fly_close is not None and now >= self.fly_close:
                self.fly_to(None)
            elif self.fly_wand and now >= self.fly_look:  # the wand that opened it has gone: a stat and 90 bytes, twice a second
                self.fly_look = now + 0.5
                if probe_now(MAGNET, time.time()) is not None:
                    self.fly_seen = now
                elif now - self.fly_seen > FLY_GONE_S:
                    self.fly_to(None)
        if self.screen is None and op is None and self.anim is None and self.soft is None and self.fly is None:
            if now >= self.tilt_due:  # a shake clears: a stat and 80 bytes, five times a second (once, with no sensor)
                t = tilt(TILT, time.time())
                self.tilt_due = now + (0.2 if t else 1.0)
                if t is None:
                    self.seen = [None, None]
                else:
                    if at_rest(t):
                        self.rest_seen = now
                    if shaken(self.seen, t[3]) and now - self.rest_seen < REST_S:  # (the count is taken either way)
                        self.clear(t[0], t[1])
        self.keys_to_us(now)

    def keep(self):  # the picture as it stands, handed to the saver (4 ms: the pixels fetched)
        self.send()
        self.saver.put(self.W, self.H, self.canvas.get_image(0, 0, self.W, self.H, X.ZPixmap, 0xFFFFFFFF).data)
        self.unsaved = False

    def run(self):
        d = self.d
        self.keymap = {XK.string_to_keysym(name): does for name, does in KEYS.items()}
        while self.alive:
            while d.pending_events():
                self.event(d.next_event())
            now = time.monotonic()
            if any(self.rolled):
                self.turn(now)  # (once for all the ball's steps that came together)
            self.tick(now)
            if self.stroke is not None and self.stroke.tool in DRAGGED and self.shown is None:
                self.rubber()  # (once for all the moves that came together)
            self.update()
            d.flush()
            if self.unsaved and self.stroke is None and self.soft is None and self.anim is None and not self.picking and not d.pending_events():
                self.keep()  # the picture to the card as soon as nothing else waits, and after the screen has what was drawn
            if not d.pending_events():
                spraying = self.stroke is not None and self.stroke.tool == "spray"
                due = self.anim_due if self.anim is not None else self.spray_due if spraying else self.tilt_due if self.screen is None else now + 1.0
                if self.tool == "brush" and self.screen is None and self.anim is None:
                    due = min(due, self.soft_due)
                for when in (self.fly_open and self.fly_open[1], self.fly_close, self.fly_look if self.fly is not None and self.fly_wand else None, self.mark_until if self.mark_shown else None, self.dial_until if self.dial_at is not None else None):
                    if when:
                        due = min(due, when)
                select.select([d], [], [], min(1.0, max(0.0, due - now)))  # asleep until X says something, or the clock has something to do
        self.finish()

    def finish(self):  # leaving: the picture as it stands is on the card first
        try:
            if self.anim is not None:
                self.end_anim()
            if self.unsaved:
                self.keep()
        finally:
            self.saver.wait(5.0)


def main():
    global X, XK, Xatom, display
    from Xlib import X, XK, Xatom, display
    from Xlib.error import ConnectionClosedError
    app = Paint()
    try:
        app.run()
    except ConnectionClosedError:  # cut off: how the Light skin's arrow closes an app, and the X server stopping. What was handed to the saver is still written
        app.saver.wait(5.0)


# ---- the check ----
def check():
    import itertools, re, tempfile
    W, H = 135, 160

    # the drum: its mark goes over the bar's things and round at both ends; its push is a key of its own, which is not OK's nor a tap's
    assert all(name in bar_boxes(W) for name in DRUM) and "leave" not in DRUM and len(DRUM) == 5
    assert drum_to(0, 1) == 1 and drum_to(len(DRUM) - 1, 1) == 0 and drum_to(0, -1) == len(DRUM) - 1
    assert KEYS["KP_Enter"] == "push" and KEYS["Return"] == "enter" and MARK_S == 0.5

    # the palette: bright (a colour at its full strength in at least one of red, green, blue), black among them, none twice, and no grey but white
    colours = [c for c, _ in PALETTE]
    assert len(set(colours)) == len(colours) == 15 and 0 in colours and WHITE in colours
    assert all(max(c >> 16, c >> 8 & 255, c & 255) == 255 for c in colours if c) and all(len({c >> 16, c >> 8 & 255, c & 255}) > 1 for c in colours if c not in (0, WHITE))
    assert hue(0) == 0xFF0000 and hue(1 / 3) == 0x00FF00 and hue(2 / 3) == 0x0000FF and hue(1.5) == hue(0.5) == 0x00FFFF
    assert field(0, 0.5) == 0xFF0000 and field(0, 0) == rgb(1, 0.6, 0.6) and max(field(0.3, 0.99) >> 8 & 255, 0) < 100  # pure in the middle, pale above, dark below
    assert all(max(field(u / 9, v) >> 16, field(u / 9, v) >> 8 & 255, field(u / 9, v) & 255) == 255 for u in range(9) for v in (0, 0.25, 0.5))  # the upper half is all at full strength

    # the colour wheel the ball turns. Its colours: the hues at the rim, red first; white in the middle, or the hue dim there; none a grey (pale and dark at once), none darker than DIAL_DIM
    red = (0.0, 1.0, False)
    assert dial_colour(red) == 0xFF0000 == dial_colour((0.0, 1.0, True)) and dial_colour((1 / 3, 1.0, False)) == 0x00FF00 and dial_colour((0.7, 0.0, False)) == WHITE and dial_colour((0.0, 0.0, True)) == rgb(DIAL_DIM, 0, 0)
    places = [(h / 24, out / 4, dim) for h in range(24) for out in range(5) for dim in (False, True)]
    assert all((max(c) == 255 or min(c) == 0) and max(c) >= round(255 * DIAL_DIM) for c in ((dial_colour(p) >> 16, dial_colour(p) >> 8 & 255, dial_colour(p) & 255) for p in places))
    # a step right is DIAL_DEG on round the hues and a step left back, round again at both ends; a slow roll is fine, and a flick's dozen steps (five each: ../toy.h) cross the wheel
    assert 2 <= DIAL_DEG <= 5 and 12 * 5 * DIAL_DEG >= 180 and abs(dial_turn(red, 1, 0)[0] - DIAL_DEG / 360) < 1e-12 and abs(dial_turn(red, -1, 0)[0] - (1 - DIAL_DEG / 360)) < 1e-12
    assert dial_colour(dial_turn(red, 20, 0)) == hue(20 * DIAL_DEG / 360) != 0xFF0000 and dial_turn(red, 20, 0)[1:] == (1.0, False)
    once = red
    for _ in range(round(360 / DIAL_DEG)):
        once = dial_turn(once, 1, 0)
    assert min(once[0], 1 - once[0]) < 1e-9 and dial_colour(once) == 0xFF0000  # once round: red again
    # a step up is out toward the rim and a step down in toward the middle, and each stops at its end; the hue stays. A press is the other middle, and nothing else moves
    half = (0.2, 0.5, False)
    assert dial_turn(half, 0, -1) == (0.2, 0.5 + DIAL_OUT, False) and dial_turn(half, 0, 1) == (0.2, 0.5 - DIAL_OUT, False) and dial_turn(half, 0, -99)[1] == 1.0 and dial_turn(half, 0, 99)[1] == 0.0
    assert dial_colour(dial_turn(half, 0, 99)) == WHITE and dial_colour(dial_turn(half, 0, -99)) == hue(0.2) and dial_turn(dial_turn(half, 0, 99), 0, 99)[1] == 0.0
    assert dial_turn(half, 0, 0, 1) == (0.2, 0.5, True) and dial_turn((0.2, 0.5, True), 0, 0, 1) == half and dial_turn(half, 0, 0, 2) == half and dial_colour((0.2, 0.5, True)) != dial_colour(half)
    # a colour chosen elsewhere: the wheel goes on from it (the palette's but black, and all the field's, are places of the wheel; black is the dim middle). Its own colour: from where it stood, and white keeps its hue
    assert all(dial_colour(dial_of(c, red)) == c for c in colours if c) and all(dial_colour(dial_of(field(u / 9, v / 22), red)) == field(u / 9, v / 22) for u in range(9) for v in range(23))
    assert dial_of(0, half) == (0.0, 0.0, True) and dial_of(WHITE, (0.4, 0.0, False)) == (0.4, 0.0, False) and dial_of(WHITE, red) == (0.0, 0.0, False) and dial_of(0x00FFFF, red) == (0.5, 1.0, False)
    # where it shows: the corner of the canvas furthest from the pointer, clear of the bar and the column; there while the pointer keeps off it, elsewhere when it comes
    for x, y in ((20, 30), (120, 30), (20, 150), (120, 150), (67, 88), (0, 0), (134, 159)):
        ax, ay = dial_place(None, x, y, W, H)
        assert ax >= SIDE and ay >= BAR and ax + DIAL_BOX <= W and ay + DIAL_BOX <= H and (abs(x - ax - DIAL_BOX // 2) > 40 or abs(y - ay - DIAL_BOX // 2) > 40), (x, y, ax, ay)
    there = dial_place(None, 20, 30, W, H)
    assert there == (W - DIAL_BOX - 2, H - DIAL_BOX - 2) and dial_place(there, 60, 150, W, H) == there and dial_place(there, 110, 140, W, H) == (SIDE + 2, BAR + 2) and dial_place(there, there[0] - DIAL_CLEAR, 150, W, H) != there
    # the light: a wheel no more than 40 pixels across, in dots, in a black square: at the most a hundredth of the screen is lit by it (and under a sixth of its own square), wherever it stands.
    # The white box is about the colour's place, the colour in it, and the chip in the corner is the colour
    assert 2 * DIAL_R + 1 <= DIAL_BOX <= 40
    for p in places:
        pic = dial_picture(p)
        assert all(0 <= x < DIAL_BOX and 0 <= y < DIAL_BOX and c for (x, y), c in pic.items()) and len(pic) <= W * H // 100 and len(pic) < DIAL_BOX * DIAL_BOX / 6, (p, len(pic))
        at = (math.floor((DIAL_BOX - 1) / 2 + p[1] * DIAL_R * math.sin(2 * math.pi * p[0])), math.floor((DIAL_BOX - 1) / 2 - p[1] * DIAL_R * math.cos(2 * math.pi * p[0])))
        assert pic[0, 0] == pic[4, 4] == pic[at] == dial_colour(p) and (dial_colour(p) == WHITE or 16 <= list(pic.values()).count(WHITE) <= 20), p  # (the box's sixteen; a white middle's four where the box is not over them)
    assert len(set(dial_picture(red).values())) > 24 and dial_picture(red) != dial_picture(dial_turn(red, 1, 0))  # (every hue is there; and one step shows)
    rim = {(x, y) for x, y in dial_picture((0.3, 0.0, True)) if math.hypot(x - (DIAL_BOX - 1) / 2, y - (DIAL_BOX - 1) / 2) > 10 and (x > 4 or y > 4)}  # the dots round the rim: 24 of four pixels, the same left as right and up as down
    assert len(rim) == 96 and rim == {(DIAL_BOX - 1 - x, y) for x, y in rim} == {(x, DIAL_BOX - 1 - y) for x, y in rim}
    # the app's part, without a server (a Paint with only what turn() and a press look at; what they would draw is listed). The ball's keys are its own: not the arrows, not the drum's
    assert [KEYS[k] for k in ("KP_Left", "KP_Right", "KP_Up", "KP_Down", "KP_Begin")] == [("ball", -1, 0, 0), ("ball", 1, 0, 0), ("ball", 0, -1, 0), ("ball", 0, 1, 0), ("ball", 0, 0, 1)] and KEYS["Left"] == (-1, 0)
    p, shown = Paint.__new__(Paint), []
    vars(p).update(W=W, H=H, screen=None, fly=None, fly_box=(0, 0, 0, 0), fly_open=None, fly_close=None, anim=None, picking=False, down=False, stroke=None, soft=None, bar_up=False, armed=None, tap=(-1000, 0, 0),
                   tool="rainbow", colour=CYAN, size=3, mirror="off", hue=0.0, segs=[], seg_ink=None, dirty=None, dial=(0.5, 1.0, False), dial_at=None, dial_until=0.0, rolled=[3, 0, 0], where=(20, 30))
    p.dial_paint, p.show = lambda: shown.append(p.dial_at), lambda *box: shown.append(box)
    p.turn(10.0)  # the first steps only bring the wheel up, away from the pointer: the colour and the rainbow pen are as they were
    assert (p.dial_at, p.colour, p.tool, p.rolled, shown, p.dial_until) == (there, CYAN, "rainbow", [0, 0, 0], [there], 10.0 + DIAL_S)
    p.rolled = [10, 0, 0]
    p.turn(10.5)  # the next turn it: ten steps on from cyan, and the pen in the rainbow pen's place
    assert (p.colour, p.tool, p.dial_until, shown) == (hue(0.5 + 10 * DIAL_DEG / 360), "pen", 10.5 + DIAL_S, [there, there]) and p.colour != CYAN
    p.press(60, 80, 5000)  # ...and that is the colour the next stroke has, and the first line sent
    assert p.stroke.colour == p.colour == p.seg_ink[0] and p.stroke.tool == "pen" and len(p.segs) == 1
    for name in ["KP_Down"] * 9 + ["KP_Begin", "KP_Left", "KP_Right"]:
        p.key(KEYS[name])
    assert p.rolled == [0, 9, 1] and p.stroke is not None  # (the ball's keys are counted, and are no key to the stroke)
    p.turn(10.8)  # (a stroke being drawn keeps its colour.) Down and a press: paler, then the other middle: dim
    assert p.dial == (0.5 + 10 * DIAL_DEG / 360, 1 - 9 * DIAL_OUT, True) and p.colour == dial_colour(p.dial) != p.stroke.colour and max(p.colour >> 16, p.colour >> 8 & 255, p.colour & 255) < 255
    p.dial_gone(10.8 + DIAL_S - 0.01)
    assert p.dial_at == there and len(shown) == 3
    p.dial_gone(10.8 + DIAL_S)  # its second over: gone, and the canvas back where it stood
    assert p.dial_at is None and shown[3:] == [(there[0], there[1], there[0] + DIAL_BOX - 1, there[1] + DIAL_BOX - 1)]
    p.rolled, p.colour = [0, 0, 1], 0x8000FF
    p.turn(20.0)  # a press with no wheel showing counts at once, from the colour chosen meanwhile (the palette's violet); on a screen the ball's keys are nothing
    assert abs(p.dial[0] - 0.75) < 0.01 and p.dial[1:] == (1.0, True) and p.colour == 0x8000FF and p.dial_at == there
    p.rolled, p.screen, was = [40, 0, 0], "tools", p.dial
    p.turn(20.1)
    assert p.rolled == [0, 0, 0] and p.colour == 0x8000FF and p.dial == was
    p.dial_gone(20.2)
    assert p.dial_at is None and len(shown) == 5  # (the screen is over it: nothing to put back)

    # the mirrors: the point itself first; each a copy of the others; the kaleidoscope's twelve all as far from the middle
    assert mirrors("off", 3, 4, W, H) == [(3, 4)] and mirrors("lr", 3, 4, W, H) == [(3, 4), (131, 4)] and mirrors("ud", 3, 4, W, H) == [(3, 4), (3, 155)]
    assert mirrors("four", 3, 4, W, H) == [(3, 4), (131, 4), (3, 155), (131, 155)] and mirrors("lr", 67, 9, W, H) == [(67, 9), (67, 9)]
    for name, count in (("off", 1), ("lr", 2), ("ud", 2), ("four", 4), ("kal", 12)):
        for x, y in ((0, 0), (20, 31), (67, 80), (134, 159), (100, 40)):
            got = mirrors(name, x, y, W, H)
            assert len(got) == count and got[0] == (x, y), (name, x, y, got)
            assert all(isinstance(v, int) for p in got for v in p)
            if name != "kal":  # a mirror of a mirrored point is one of the same points
                assert all(set(mirrors(name, *p, W, H)) == set(got) for p in got)
            else:
                assert all(abs(math.dist(p, (67, 79.5)) - math.dist((x, y), (67, 79.5))) < 1.0 for p in got), got
                assert (W - 1 - x, y) in got  # (the left-right mirror is one of the twelve)
    assert mirrors("kal", 67, 20, W, H)[2] == (119, 50)  # a sixth of a turn: 59.5 up becomes 51.5 right, 29.75 up

    # the shapes
    assert outline("line", 1, 2, 30, 40) == [(1, 2), (30, 40)] and outline("rect", 1, 2, 30, 40) == [(1, 2), (30, 2), (30, 40), (1, 40), (1, 2)] == outline("frect", 1, 2, 30, 40)
    for tool in ("oval", "foval"):
        ring = outline(tool, 10, 20, 50, 100)
        assert ring[0] == ring[-1] and len(ring) >= 9 and all(10 <= x <= 50 and 20 <= y <= 100 for x, y in ring)
        assert {min(x for x, _ in ring), max(x for x, _ in ring), min(y for _, y in ring), max(y for _, y in ring)} == {10, 50, 20, 100}  # it touches all four sides
    assert set(outline("oval", 5, 5, 5, 5)) == {(5, 5)}  # (a press let go where it came down: a dot)

    # the stamps and the pictures on the tiles and the bar: none larger than its room
    for kind in STAMPS:
        for r in (5.5, 8.5, 22):
            assert reach_of(stamp(kind, r, 0xFF0000)) <= r + 0.01, (kind, r, reach_of(stamp(kind, r, 0xFF0000)))
        assert any(p[1] == 0x123456 for p in stamp(kind, 9, 0x123456))  # in the colour asked for
    assert any(p[1] == WHITE for p in stamp("smiley", 9, 0)) and all(p[1] != 0 for p in stamp("smiley", 9, 0)[1:])  # a black smiley's face is white-eyed
    names = [n for n, _ in TOOLS] + ["sym-" + n for n, _ in MIRRORS] + [n for n, _ in DOES] + ["menu"]
    for name, s in itertools.product(names, (11, 15, 21)):
        assert icon(name, s) and reach_of(icon(name, s)) <= s / 2 + 1, (name, s, reach_of(icon(name, s)))
    assert len({repr(icon(n, 21)) for n in names}) == len(names)  # each its own
    assert len([p for p in icon("sym-kal", 21) if p[0] == "disc"]) == 12 and len([p for p in icon("sym-off", 21) if p[0] == "disc"]) == 1

    # the spray: the same dots for the same seed, all near the way, and no more than asked
    a, b = (10, 10), (40, 30)
    dots = spray(random.Random(3), a, b, 4)
    assert dots == spray(random.Random(3), a, b, 4) and len(dots) == 13 and len(spray(random.Random(3), a, b, 12, 8)) == 8
    assert all(min(math.dist(p, (a[0] + (b[0] - a[0]) * t / 50, a[1] + (b[1] - a[1]) * t / 50)) for t in range(51)) <= 3 + 1.5 * 4 + 1.5 for p in dots)

    # a jump of the pointer is not drawn until the next place bears it out
    assert steady((10, 10), None, (14, 12)) == ([(14, 12)], None) and steady((10, 10), None, (10, 40)) == ([(10, 40)], None)
    assert steady((10, 10), None, (100, 100)) == ([], (100, 100))  # a jump: it waits,
    assert steady((10, 10), (100, 100), (12, 11)) == ([(12, 11)], None)  # ...the pointer was not there: the stroke goes on where it was, the far place dropped;
    assert steady((10, 10), (100, 100), (103, 98)) == ([(100, 100), (103, 98)], None)  # ...or it is: the stroke goes there, and on
    assert steady((10, 10), (100, 100), (30, 60)) == ([], (30, 60))  # (a second jump elsewhere, nearer where the stroke is: it waits in its turn)

    def drawn(places):  # the points a stroke gets from the pointer's places (the last is where the press is let go)
        pts, last, far = [places[0]], places[0], None
        for p in places[1:] + places[-1:]:
            through, far = steady(last, far, p)
            for q in through:
                pts, last = pts + [q] * (q != pts[-1]), q
        return pts

    flick = [(120, 30), (85, 70), (50, 110), (15, 150)]  # 53 pixels a place: all of it is drawn, joined, to its end
    assert drawn(flick) == flick and drawn([(10, 10), (12, 12), (99, 140), (14, 13), (16, 15)]) == [(10, 10), (12, 12), (14, 13), (16, 15)]  # ...and a jump there and back is not
    assert drawn([(10, 10), (12, 12), (99, 140)]) == [(10, 10), (12, 12), (99, 140)] and drawn([(10, 10), (60, 60), (120, 150), (118, 148)]) == [(10, 10), (60, 60), (120, 150), (118, 148)]

    # the flood fill, against one that goes pixel by pixel
    def slow(data, w, h, x, y, colour):
        want, new, todo = bytes(data[4 * (y * w + x):4 * (y * w + x) + 3]), bytes((colour & 255, colour >> 8 & 255, colour >> 16 & 255)), [(x, y)]
        while todo and want != new:
            x, y = todo.pop()
            if 0 <= x < w and 0 <= y < h and bytes(data[4 * (y * w + x):4 * (y * w + x) + 3]) == want:
                data[4 * (y * w + x):4 * (y * w + x) + 3] = new
                todo += [(x + 1, y), (x - 1, y), (x, y + 1), (x, y - 1)]

    rng = random.Random(1)
    for trial in range(40):
        w, h = rng.choice(((1, 1), (7, 5), (16, 16), (31, 9), (135, 20)))
        ink = [bytes((rng.randrange(256), 0, rng.randrange(2) * 255, rng.randrange(2) * 255)) for _ in range(3)]  # (the unused byte is anything: it is not looked at)
        picture = bytearray(b"".join(ink[0] if rng.random() < 0.62 else rng.choice(ink[1:]) for _ in range(w * h)))
        x, y, colour = rng.randrange(w), rng.randrange(h), rng.choice((0xFF8000, 0, int.from_bytes(ink[0][:3], "little")))
        mine, theirs = bytearray(picture), bytearray(picture)
        rows = flood(mine, w, h, x, y, colour)
        slow(theirs, w, h, x, y, colour)
        assert mine[0::4] == theirs[0::4] and mine[1::4] == theirs[1::4] and mine[2::4] == theirs[2::4], (trial, w, h, x, y)
        changed = [i // (4 * w) for i in range(0, 4 * w * h, 4) if mine[i:i + 3] != picture[i:i + 3]]
        assert (rows is None and not changed) or rows == (min(changed), max(changed)), (trial, rows)
    blank = bytearray(4 * W * H)
    assert flood(blank, W, H, 60, 80, 0x00FF80) == (0, H - 1) and blank == bytearray(b"\x80\xff\x00\x00" * (W * H)) and flood(blank, W, H, 0, 0, 0x00FF80) is None
    ringed = bytearray(4 * 9 * 9)  # a ring of red on black: the inside fills, the ring and the outside stay
    for i in range(2, 7):
        for at in ((i, 2), (i, 6), (2, i), (6, i)):
            ringed[4 * (at[1] * 9 + at[0]):4 * (at[1] * 9 + at[0]) + 3] = b"\x00\x00\xff"
    assert flood(ringed, 9, 9, 4, 4, 0x0000FF) == (3, 5) and [bytes(ringed[i:i + 3]) for i in range(0, len(ringed), 4)].count(b"\xff\x00\x00") == 9 and [bytes(ringed[i:i + 3]) for i in range(0, len(ringed), 4)].count(b"\x00\x00\xff") == 16

    # PNG: out and back; other programs' filters; alpha; what is not one
    pixels = bytes(rng.randrange(256) for _ in range(3 * 7 * 5))
    assert png_read(png_bytes(7, 5, pixels)) == (7, 5, pixels) and png_bytes(7, 5, pixels)[:8] == PNG
    night = png_bytes(W, H, bytes(3 * W * H))
    assert png_read(night) == (W, H, bytes(3 * W * H)) and len(night) < 400

    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))

    def filtered(w, h, bpp, rows, f):  # a PNG whose rows are all put through filter f, as another program would write it
        out, prior = b"", bytes(w * bpp)
        for row in rows:
            left = lambda i: row[i - bpp] if i >= bpp else 0
            corner = lambda i: prior[i - bpp] if i >= bpp else 0
            paeth = lambda a, b, c: a if abs(b - c) <= abs(a - c) and abs(b - c) <= abs(a + b - 2 * c) else b if abs(a - c) <= abs(a + b - 2 * c) else c
            guess = [lambda i: 0, left, lambda i: prior[i], lambda i: (left(i) + prior[i]) // 2, lambda i: paeth(left(i), prior[i], corner(i))][f]
            out, prior = out + bytes([f]) + bytes((row[i] - guess(i)) & 255 for i in range(w * bpp)), row
        return PNG + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 2 if bpp == 3 else 6, 0, 0, 0)) + chunk(b"tEXt", b"by\0another") + chunk(b"IDAT", zlib.compress(out)[:20]) + chunk(b"IDAT", zlib.compress(out)[20:]) + chunk(b"IEND", b"")

    rows3 = [pixels[y * 21:(y + 1) * 21] for y in range(5)]
    for f in range(5):
        assert png_read(filtered(7, 5, 3, rows3, f)) == (7, 5, pixels), f
    rows4 = [bytes(v for x in range(7) for v in (*pixels[y * 21 + 3 * x:y * 21 + 3 * x + 3], 128)) for y in range(5)]
    assert png_read(filtered(7, 5, 4, rows4, 4)) == (7, 5, pixels)
    good = png_bytes(7, 5, pixels)
    for bad in (b"", b"hello", good[:30], good[:-20], PNG + chunk(b"IEND", b""), good.replace(b"IDAT", b"IDAX"), PNG + chunk(b"IHDR", struct.pack(">IIBBBBB", 7, 5, 8, 3, 0, 0, 0)) + good[33:],
                PNG + chunk(b"IHDR", struct.pack(">IIBBBBB", 7, 9, 8, 2, 0, 0, 0)) + good[33:], PNG + chunk(b"IHDR", struct.pack(">IIBBBBB", 70000, 5, 8, 2, 0, 0, 0)) + good[33:]):
        try:
            png_read(bad)
            assert False, bad[:40]
        except ValueError:
            pass

    # a picture of another size: whole, in the middle, on black. The server's bytes and back. The small pictures
    assert fit(7, 5, pixels, 7, 5) is pixels
    red = fit(2, 2, b"\xff\x00\x00" * 4, W, H)  # 2 x 2 becomes 135 x 135, twelve rows down
    assert len(red) == 3 * W * H and red[:3] == b"\0\0\0" and red[3 * 12 * W:3 * 12 * W + 3] == b"\xff\0\0" and red[3 * (146 * W + 134):3 * (146 * W + 135)] == b"\xff\0\0" and red[3 * 147 * W:3 * 147 * W + 3] == b"\0\0\0"
    wide = fit(400, 100, b"\x00\xff\x00" * 40000, W, H)  # 400 x 100 becomes 135 x 33
    assert len(wide) == 3 * W * H and wide.count(b"\x00\xff\x00") >= 135 * 33 and wide[:3] == b"\0\0\0"
    assert for_server(b"\x01\x02\x03" + b"\x04\x05\x06", 2, 1) == (2, 1, b"\x03\x02\x01\x00\x06\x05\x04\x00") and from_server(b"\x03\x02\x01\x00\x06\x05\x04\xff") == b"\x01\x02\x03\x04\x05\x06"
    whole_picture = bytes(rng.randrange(256) for _ in range(3 * W * H))
    assert from_server(for_server(whole_picture, W, H)[2]) == whole_picture
    dot = bytearray(3 * W * H)  # one pixel lit, at 16, 7: at a third of the size it is the pixel 5, 2 (and at a half 8, 3), and nothing else is lit
    dot[3 * (7 * W + 16):3 * (7 * W + 16) + 3] = b"\xff\x80\x10"
    w3, h3, small = for_server(bytes(dot), W, H, 3)
    assert (w3, h3, len(small)) == (45, 53, 4 * 45 * 53) and small[4 * (45 * 2 + 5):4 * (45 * 2 + 5) + 4] == b"\x10\x80\xff\x00" and small.count(0) == len(small) - 3
    w2, h2, half = for_server(bytes(dot), W, H, 2)
    assert (w2, h2) == (67, 80) and half[4 * (67 * 3 + 8):4 * (67 * 3 + 8) + 3] == b"\x10\x80\xff" and half.count(0) == len(half) - 3

    # undo: as many levels as asked, redo until something new is drawn
    hist = History(3)
    assert hist.slot() == 0 and hist.step(-1) is None and hist.step(1) is None
    assert [hist.push() for _ in range(3)] == [1, 2, 3] and hist.step(1) is None
    assert [hist.step(-1) for _ in range(4)] == [2, 1, 0, None] and [hist.step(1) for _ in range(4)] == [1, 2, 3, None]
    assert hist.step(-1) == 2 and hist.push() == 3 and hist.step(1) is None  # something new: what was undone cannot be redone
    assert [hist.push() for _ in range(5)] == [0, 1, 2, 3, 0]  # the slots go round,
    assert [hist.step(-1) for _ in range(4)] == [3, 2, 1, None]  # ...and three levels back is all there is
    assert LEVELS >= 10

    # a tap (listapp's): a press and its release on one thing; a press that slid off is nothing, there or back
    assert touch(touch(None, "press", ("tool", "pen"))[0], "release", ("tool", "pen")) == (None, ("tool", "pen"))
    armed = touch(touch(None, "press", "undo")[0], "move", "canvas")[0]
    assert armed is None and touch(armed, "release", "canvas")[1] is None and touch(touch(armed, "move", "undo")[0], "release", "undo")[1] is None
    assert touch(None, "release", "menu") == (None, None)  # (a release whose press was not ours)

    # the tilt sensor's file, and the shakes
    with tempfile.TemporaryDirectory() as t:
        path, now = t + "/tilt", time.time()
        assert tilt(path, now) is None
        open(path, "w").write("0.02 0.98 -0.11 7\n")
        assert tilt(path, time.time()) == (0.02, 0.98, -0.11, 7) and tilt(path, time.time() + 0.6) is None  # (not written for 0.6 s: no sensor)
        for text in ("", "0.02 0.98", "a b c d", "0.02 0.98 -0.11 7.5"):
            open(path, "w").write(text)
            assert tilt(path, time.time()) is None, text
        os.mkfifo(t + "/pipe")
        began = time.time()
        assert tilt(t + "/pipe", time.time()) is None and time.time() - began < 0.5  # (a pipe with no writer: it does not wait)

        assert at_rest((0.02, 0.99, -0.05, 7)) and not at_rest((-0.13, 2.0, 0.67, 7)) and not at_rest((0.0, 0.1, 0.2, 7))  # lying still; an axis stuck; falling
        seen = [None, None]
        assert [shaken(seen, n) for n in (5, 5, 5, 6, 6, 6, 9, 5, 9, 9, 2, 2, 3, 3)] == [False, False, False, False, True, False, False, False, False, True, False, False, False, True]
        # (5 twice: believed, no shake. 6 twice: a shake. 9 once and then 5: a bad read, nothing. 9 twice: a shake. Down to 2: taken, nothing. 3: a shake)
        seen = [None, None]
        assert [shaken(seen, n) for n in (0, 12, 1, 12, 12)] == [False] * 5 and seen == [12, None]  # at the start no count is a shake

        # the gallery's files: numbered, the newest first, others after; a save is whole
        folder = t + "/pictures"
        os.mkdir(folder)
        assert listing(folder) == [] and listing(t + "/none") == [] and next_name(folder) == "paint-0001.png" and next_name(t + "/none") == "paint-0001.png"
        for name in ("paint-0002.png", "paint-0010.png", "Cat.PNG", "paint-0003.png", ".paint-now.png", "paint-0004.png.part", "notes.txt", "paint-x.png"):
            open(os.path.join(folder, name), "w").close()
        assert listing(folder) == ["paint-0010.png", "paint-0003.png", "paint-0002.png", "Cat.PNG", "paint-x.png"] and next_name(folder) == "paint-0011.png"
        assert (number("paint-0012.png"), number("Cat.PNG"), number("paint-.png")) == (12, None, None)
        whole(folder + "/a.png", good)
        whole(folder + "/a.png", night)
        assert open(folder + "/a.png", "rb").read() == night and not [n for n in os.listdir(folder) if n.startswith("a.png.")]
        saver = Saver(folder + "/deep/now.png")  # the picture as it stands: the thread makes the folder, and the last one handed over is the one on the card
        saver.start()
        for n in range(3):
            saver.put(2, 1, bytes((n, 0, 0, 0, 0, 0, n, 0)))
        saver.wait(5)
        assert png_read(open(folder + "/deep/now.png", "rb").read()) == (2, 1, bytes((0, 0, 2, 2, 0, 0)))

    # where things are: the bar, and every screen's tiles
    boxes = bar_boxes(W)
    assert list(boxes) == ["leave", *ON_BAR] and boxes["leave"] == (0, 0, CORNER, BAR) and all(w >= 20 and h == BAR and x + w <= W for n, (x, y, w, h) in boxes.items() if n != "leave")
    assert all(a[0] + a[2] <= b[0] for a, b in zip(list(boxes.values()), list(boxes.values())[1:]))  # side by side, the corner (deskd.py's arrow in the Light skin) left to itself
    many = ["paint-%04d.png" % n for n in range(14, 0, -1)]
    for screen, extra in (("tools", {}), ("colours", {}), ("brush", {}), ("menu", {}), ("gallery", dict(pics=many, page=0)), ("gallery", dict(pics=many, page=1)), ("gallery", dict(pics=many, page=2)), ("gallery", dict(pics=many[:2])), ("detail", {}), ("feel", {})):
        got = tiles(screen, W, H, **extra)
        assert got and len({what for what, _ in got}) == len(got), screen
        for what, (x, y, w, h) in got:
            assert x >= 0 and x + w <= W and y >= BAR and y + h <= H - NOTE, (screen, what, x, y, w, h)  # under the bar, over the bottom line (and so clear of both corners that are deskd.py's)
            assert (w >= 20 and h >= 20) or what[0] == "field", (screen, what, w, h)
            assert title(what) and len(title(what, True)) <= (W - KEYS_TAB[0] - 2) // 5, (what, title(what, True))  # its name fits the bottom line, beside the keyboard tab
        for (_, a), (_, b) in itertools.combinations(got, 2):
            assert a[0] + a[2] <= b[0] or b[0] + b[2] <= a[0] or a[1] + a[3] <= b[1] or b[1] + b[3] <= a[1], (screen, a, b)  # none over another
    assert [what for what, _ in tiles("tools", W, H)] == [("tool", n) for n, _ in TOOLS] and len(TOOLS) == 17
    assert [what for what, _ in tiles("feel", W, H)] == [("feel", f, by) for f in FEELS for by in BYS] + [("feel", "reach", mm) for mm in REACHES] and title(("feel", "width", "speed")) == "Width: by speed"
    assert [what[0] for what, _ in tiles("colours", W, H)] == ["colour"] * 15 + ["field"] * 18 and tiles("colours", W, H)[15][1][1] == tiles("colours", W, H)[14][1][1] + 30
    assert [what for what, _ in tiles("gallery", W, H, many, 0)] == [("pic", n) for n in many[:6]] + [("page", 1)]
    assert [what for what, _ in tiles("gallery", W, H, many, 1)][6:] == [("page", -1), ("page", 1)] and [what for what, _ in tiles("gallery", W, H, many, 2)] == [("pic", many[12]), ("pic", many[13]), ("page", -1)]
    assert tiles("gallery", W, H, [], 0) == [] and tiles("menu", W, H)[-1] == (("do", "leave"), (67, 115, 67, 33)) and len(tiles("menu", W, H)) == 8
    assert title(("pic", "paint-0012.png")) == "Picture 12" and title(("pic", "Cat.PNG")) == "Cat" and title(("delete",), True) != title(("delete",))
    assert all(len(words) <= (W - KEYS_TAB[0] - 2) // 5 for words in list(SCREENS.values()) + ["Already saved as 9999", "Saved: picture 9999", "Nothing to replay yet", "This one cannot be read"])

    # the column: five folders down the left under the bar, none over another, each named as a screen is. A folder's panel: beside the
    # column, under the bar, clear of the keyboard's tab, a strip of canvas to its right, and level with its folder (the pointer goes
    # straight across into it); its tiles 20 pixels or more each way, none over another, inside it under its top line; every name fits that line
    sides = side_boxes(W, H)
    assert [w[1] for w in sides] == list(FOLDERS) and set(FOLDERS) <= set(SCREENS) and len(set(sides.values())) == 5 and title(("folder", "feel")) == SCREENS["feel"]
    assert all(x == 0 and w == SIDE and h == SIDE_H and y >= BAR and y + h <= H for x, y, w, h in sides.values())
    assert all(reach_of(icon(name, 11)) <= 6.5 for name in [n for n, _ in TOOLS] + ["feel", "menu"]), [(name, reach_of(icon(name, 11))) for name, _ in TOOLS]  # each one's picture stays in its cell
    for name in FOLDERS:
        (fx, fy, fw, fh), got = fly(name, W, H)
        cx, cy, cw, ch = sides["folder", name]
        assert fx == SIDE and fy >= BAR and fx + fw <= W - 3 and fy + fh <= H - KEYS_TAB[1] and fy < cy + ch and fy + fh > cy, (name, fx, fy, fw, fh)
        assert got and len({what for what, _ in got}) == len(got) and all(w >= 20 and h >= 20 and x > fx and x + w < fx + fw and y >= fy + 1 + FLY_NOTE and y + h < fy + fh for _, (x, y, w, h) in got), name
        assert len(SCREENS[name]) <= (fw - 5) // 5 and all(title(what) and len(title(what)) <= (fw - 5) // 5 for what, _ in got), (name, [title(what) for what, _ in got if len(title(what)) > (fw - 5) // 5])
        for (_, a), (_, b) in itertools.combinations(got, 2):
            assert a[0] + a[2] <= b[0] or b[0] + b[2] <= a[0] or a[1] + a[3] <= b[1] or b[1] + b[3] <= a[1], (name, a, b)
    assert [what for what, _ in fly("tools", W, H)[1]] == [("tool", n) for n, _ in TOOLS] and [what for what, _ in fly("feel", W, H)[1]] == [what for what, _ in tiles("feel", W, H)]
    assert [what for what, _ in fly("colours", W, H)[1]] == [("colour", c) for c, _ in PALETTE] + [("any",)] and [what for what, _ in fly("menu", W, H)[1]] == [("do", n) for n, _ in DOES]
    assert [what for what, _ in fly("brush", W, H)[1]] == [("size", n) for n in SIZES] + [("sym", n) for n, _ in MIRRORS]
    # the soft brush. What it follows: on the glass, still and upright it is full, of its own width and hard; high up it is nothing (and
    # wider, if the width is by height); fast it is thin; leant over it is soft. With nothing followed it is always the same
    assert feel(FEEL, 0, 0, 0) == (1.0, 2.0, 1.0) and feel(FEEL, FAR_MM, 0, 0)[0] == 0.0 and feel(FEEL, FAR_MM / 2, 0, 0)[0] == 0.5 and feel(FEEL, 99, 0, 0)[0] == 0.0
    assert float(FEEL["reach"]) == FAR_MM and FEEL["reach"] in REACHES and feel(dict(FEEL, reach="40"), 20, 0, 0)[0] == 0.5 and feel(dict(FEEL, reach="8"), 8, 0, 0)[0] == 0.0  # the reach is the Feel screen's
    # (a hand's own range is enough to show: Kevin's wand's half and nine-in-ten speeds, 35 and 131 pixels a second, and leans, 10 and 18 degrees)
    assert feel(FEEL, 0, 35, 0)[1] - feel(FEEL, 0, 131, 0)[1] > 0.5 and feel(FEEL, 0, 0, 10)[2] - feel(FEEL, 0, 0, 18)[2] > 0.2
    assert abs(feel(FEEL, 0, SPEED_TOP, 0)[1] - 0.4) < 1e-9 and abs(feel(FEEL, 0, 9 * SPEED_TOP, 0)[1] - 0.4) < 1e-9 and feel(FEEL, 0, 0, LEAN_TOP)[2] == 0.0 and feel(FEEL, 0, 0, LEAN_TOP / 2)[2] == 0.5
    same = dict(opacity="none", width="none", hardness="none", reach="15")
    assert feel(same, 20, 300, 40) == (1.0, 1.0, 1.0) and feel(dict(same, width="height"), FAR_MM, 0, 0)[1] == 2.5 and feel(dict(same, opacity="tilt"), 0, 0, LEAN_TOP) == (0.0, 1.0, 1.0)
    # a dab: round, whole in its middle; a hard one whole nearly to its edge, a soft one falling away from its middle; never wider than its radius
    hard, soft = dab(12, 4), dab(12, 0)
    assert dict(((dx, dy), w) for dx, dy, w in hard)[(0, 0)] == 256 and dict(((dx, dy), w) for dx, dy, w in hard)[(5, 0)] == 256 and dict(((dx, dy), w) for dx, dy, w in soft)[(0, 0)] == 256
    assert dict(((dx, dy), w) for dx, dy, w in soft)[(3, 0)] < 128 and all(math.hypot(dx, dy) < 6.5 and 0 < w <= 256 for dx, dy, w in hard + soft) and len(dab(1, 4)) == 1 and (6, 0) in {(dx, dy) for dx, dy, _ in hard}
    assert sum(w for _, _, w in soft) < 0.5 * sum(w for _, _, w in hard)
    # laid over a picture: all of the colour where the dab is whole and the opacity 1, half way there at a half, nothing changed outside it; and a dab half off the picture is the half that is on
    buf = bytearray(4 * 20 * 20)
    assert lay(buf, 20, 20, 10, 10, dab(6, 4), 0xFF8040, 1.0) == (7, 7, 13, 13) and bytes(buf[4 * (10 * 20 + 10):4 * (10 * 20 + 10) + 3]) == bytes((0x40, 0x80, 0xFF)) and buf[4 * (10 * 20 + 15) + 2] == 0
    lay(buf, 20, 20, 10, 10, dab(2, 4), 0x000000, 0.5)
    assert 0x7E <= buf[4 * (10 * 20 + 10) + 2] <= 0x80 and buf[4 * (10 * 20 + 12) + 2] == 0xFF
    assert lay(buf, 20, 20, 0, 0, dab(6, 4), 0xFFFFFF, 1.0) == (0, 0, 3, 3) and lay(buf, 20, 20, -30, 5, dab(6, 4), 0xFFFFFF, 1.0) is None
    for _ in range(40):  # (toward the colour and never past it, however often)
        lay(buf, 20, 20, 5, 15, dab(4, 0), 0x102030, 0.3)
    assert bytes(buf[4 * (15 * 20 + 5):4 * (15 * 20 + 5) + 3]) == bytes((0x30, 0x20, 0x10))
    # a stroke's dabs: half a radius apart on its way, none for a move shorter than that
    assert dabs_between((0, 0), (10, 0), 4) == [(2, 0), (4, 0), (6, 0), (8, 0), (10, 0)] and dabs_between((0, 0), (1, 0), 4) == [] and len(dabs_between((0, 0), (0, 9), 1)) == 9
    # the probe, from Hubba's file: where, how high, how far over; none if the file is old or says no fit
    with tempfile.TemporaryDirectory() as folder:
        m = os.path.join(folder, "magnet")
        with open(m, "w") as f:
            f.write("20.00 -10.00 30.00 1 0.5 59.00 95.50 12.00 0.000 0.500 0.866 9460 0 0 12.0\n")
        got = probe_now(m, time.time())
        assert got[:3] == (59.0, 95.5, 12.0) and abs(got[3] - 30.0) < 0.1 and probe_now(m, time.time() + 1) is None and probe_now(m + "x", time.time()) is None
        with open(m, "w") as f:
            f.write("20.00 -10.00 30.00 0 0.5 59.00 95.50 -3.00 0 0 1 9460\n")
        assert probe_now(m, time.time()) is None

    # the arrow keys: to the nearest tile that way; none that way, and the ring stays
    tools = [box for _, box in tiles("tools", W, H)]
    assert (toward(tools, 0, 1, 0), toward(tools, 0, 0, 1), toward(tools, 6, -1, 0), toward(tools, 6, 0, -1), toward(tools, 0, -1, 0), toward(tools, 16, 0, 1)) == (1, 5, 5, 1, 0, 16)  # (five across)
    brush = [box for _, box in tiles("brush", W, H)]
    assert toward(brush, 4, 0, 1) == 8 and toward(brush, 7, 0, 1) == 12 and toward(brush, 10, 0, -1) in (5, 6)  # from the sizes down to the mirrors and back

    # the keys that were asked for are there; the replay's pace
    assert all(KEYS[name] == does for name, does in (("Escape", "back"), ("Return", "enter"), ("space", "enter"), ("F1", "undo"), ("F2", "redo"), ("F3", "colours"), ("z", "undo"), ("y", "redo"), ("s", "save")))
    assert pace(0) == 1 and pace(60) == 1 and pace(300) == 5 and pace(100000) == math.ceil(100000 / (8 * FPS))
    assert all(1.5 <= n / pace(n) / FPS <= 8.01 for n in (200, 1000, 5000, 50000))  # some 2 to 8 seconds (whole points a picture: a little under, for a short one)

    # the icon and the starter, as deskd.py reads them (its read_xpm, word for word: a picture it cannot read stops the desktop's start)
    def read_xpm(path):
        rows = re.findall(r'"([^"]*)"', open(path).read())
        w, h, n, cpp = (int(v) for v in rows[0].split()[:4])
        colour = {}
        for r in rows[1 : 1 + n]:
            spec = r[cpp:].split()
            c = spec[spec.index("c") + 1]
            colour[r[:cpp]] = None if c.lower() == "none" else int(c[1:7], 16)
        return w, h, [[colour[r[i : i + cpp]] for i in range(0, w * cpp, cpp)] for r in rows[1 + n : 1 + n + h]]

    here = os.path.dirname(os.path.abspath(__file__))
    w, h, rows = read_xpm(here + "/apps/paint.xpm")
    assert (w, h, len(rows)) == (16, 16, 16) and all(len(r) == 16 for r in rows) and all(re.fullmatch(r'"(\d+ \d+ \d+ \d+|. c (None|#[0-9A-Fa-f]{6})|[^"]{16})",?', line) for line in open(here + "/apps/paint.xpm").read().splitlines()[2:-1])
    assert os.access(here + "/apps/paint", os.X_OK) and "paint.py" in open(here + "/apps/paint").read()
    print("paint.py: all of it passed")


if __name__ == "__main__":
    check() if "--check" in sys.argv else main()
