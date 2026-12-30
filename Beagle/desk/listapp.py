#!/usr/bin/env python3
"""A list of rows in a small window: what the desktop's own little apps are made of
(settings.py, files.py). A row is a word on the left and, if it has one, a value on the
right. Rows that do not fit are paged with a slot at the top or bottom that says so. On the
Light skin a paged list also has its pages marked down its right-hand side (page_marks()):
a dot a page, the showing page's filled, which is how Kevin describes the Light Phone's.

The pointer is mostly the magnet probe, and the probe is not precise: its place jitters by a
pixel or two, it slides a little as it lands, and it is held close over the glass. So
nothing here is changed by where the pointer is, nor by a press alone.

A row acts on a TAP: a press and its release on the same row (touch(), below). A press that
has left its row is nothing, wherever it is let go. What the tap does is the app's
(tap(row, 1)): something done, somewhere gone, a value of two turned over. A row whose value
is one of more than two has an EDITOR instead, a screen of its own in the same window, and
the tap only opens it. Nothing changes until something is done there:

    the slider     for values in an order (numbers). "< Back" and the row's word; the value,
                   large; a track with a knob where the value is; "-" and "+"; "Cancel".
                   The track is slid along, not pointed at: a press on it changes nothing,
                   and while the press is held the value is the one it was at the press and
                   as many on as the pointer has moved along since (pace(), slid(): the
                   whole track is the whole range, but a step is never under FINEST pixels,
                   so a long range takes more than one stroke). "-" and "+" are one value a
                   tap, and held they repeat (after REPEAT_AFTER_S, then every
                   REPEAT_EVERY_S): the one place where a press alone does something.
                   "Cancel" puts the value back to what it was when the editor opened, and
                   leaves; "< Back" leaves with the value as it is.
    only - and +   where the app alone knows how the value steps: no track, and no Cancel
                   (which is so many values back, and their number is not known here).
    the chooser    for named values: a list of them, the one it is now marked "now". A tap
                   on one chooses it and leaves.

The app has each change as it is made (tap(row, steps)), so what it does shows at once.

A row can have words about it (its help), which its editor shows: under the slider's
controls as many lines as there is room for, the last marked "v more" when there are more
(a tap there is the words on a page of their own, paged like any list, its "< Back" the way
back to the controls); under the chooser's values, in the same list. A row with words and
no values opens just the words.

What the pointer is on shows: it is lettered in the rainbow (as the Light skin's list of
apps is). What is pressed is shown the other way round, a bar of the skin's one colour
(white on the Light skin, black on the Mac) with the words in the background's, from the
press until STRUCK_S after it is let go: the press was taken. Nothing is ever drawn larger
or elsewhere than it stands. Only the parts of the window that are not as they show are
drawn again (picture(), paint()): the pointer on another row is two rows, not the list.

The buttons work every list too, with no pointer at all (Kevin, 2026-12-18: "make sure all the
buttons do something in every screen and app"; ../TOOLS.md has the table for every app):

    the drum, Up, Down     the mark a thing up or down (what is marked shows as what the pointer is on
                           does); past the last row of a page, the next page. In an editor that shows
                           "-" and "+" the drum is the value instead, a click a step: up is more, down
                           less (Kevin, 2026-12-26: "allow the drum to change values when we;re on a
                           setting"; drum_sign()). The mark stays where it was: OK taps it, as before.
                           A chooser's list and a help's page are lists: there the drum is the mark
    OK (Return, space)     a tap on what is marked: the buttons' mark, or with none what the pointer is on
    Back (Escape, q)       out of an editor; else a tap on the page's first row, "< Back": every list has
                           one, the app's own or, on a list that has none (an app's first), one put over
                           its rows here that leaves the app (backed(); Kevin, 2026-12-28)
    Next (F3), Tab         the next page (after the last, the first)
    A, B                   OK and Back: since 2026-12-19 deskd.py sends them as Return and Escape (held
                           together they are still the way home). A keyboard's F1 and F2: in a list the
                           page before and the next; in an editor nothing
    A held                 only in an app that gives run() a `held` (settings.py: its favorites. Kevin,
                           2026-12-26: "make holding A add remove from favorites"). A down for HOLD_S on
                           a marked row is the app's, once, and its letting go is then nothing; let go
                           sooner it is the tap, done there as A is let go and not as it goes down
                           (hold_or_tap()). deskd.py's Return for A is a tap made when A is let go,
                           however long it was held, so such a window asks for A and B as they are held
                           (_HUBBA_OWN_AB: the keys F1 and F2, down for as long as each is). There F1 is
                           A and F2 is B (Back, once a press), and they page nothing; a keyboard's Return
                           can be held as A; space and KP_Enter tap at once, as everywhere. Another key
                           down with A (B: the two are the way home; the drum) and that press is nothing
    Left, Right            in an editor "-" and "+" (a keyboard's)

The pointer moved takes the mark back to itself.

The look follows the skin (DESK_SKIN, as diag.py): grey and black on the mac skin, white on
black on the light one. -geometry WxH+X+Y as any X program; the light skin's deskd.py makes
the window fill the screen, and the rows and the editor follow its size.

    python3 listapp.py --check     the paging, the way back on every list, the tap, A held, the drum in an editor, the editor's places and the slider's sums, without an X server
"""
import os, re, select, sys, time

SKINS = {"mac": dict(bg=0xDDDDDD, fg=0x000000), "light": dict(bg=0x000000, fg=0xFFFFFF)}  # (no greys: on the LEDs they go under)
FONTS = ("-adobe-helvetica-medium-r-normal--11-*-*-*-p-*-iso8859-1", "6x10")  # the first the server has
# An editor's value: the first of these that the server has and the value fits in. (The board's server has this face at 17 pixels and
# scales it to any other: 34 is each pixel doubled, the one larger size that stays sharp.)
BIG = ("-adobe-helvetica-medium-r-normal--34-*-*-*-p-*-iso8859-1", "-adobe-helvetica-medium-r-normal--17-*-*-*-p-*-iso8859-1", "10x20", "7x13")
ROW, EDGE = 13, 4  # a row's height; the room left and right of the words
BAND, BUTTON, GAP = 16, 19, 4  # the editor: its slider's height, its "-" and "+"'s, and the room between its things
RAINBOW = [0xED1C24, 0xEC008C, 0x92278F, 0x2E5BFF, 0x00AEEF, 0x00A651, 0x8DC63F, 0xFFF200, 0xF7941D, 0xF15A22]  # deskd.py's: the row under the pointer, a colour a letter
STRUCK_S = 0.6  # how long a thing let go of stays the other way round
REPEAT_AFTER_S, REPEAT_EVERY_S = 0.5, 0.25  # a press held on "-" or "+": a step after this long, then this often
HOLD_S = 0.6  # A down this long on a row is the app's (run(): `held`), where it has a use for that; let go sooner, a tap
FINEST = 2  # pixels of sliding to a value, at the least: the probe's place is not surer than that
GUTTER, DOT, PITCH = 8, 5, 9  # the Light skin's paged lists: the room kept at the right for the pages' marks, a dot's size, from one dot's top to the next's


def slots(n, top, room):
    """What each of the window's `room` slots holds when n rows are shown from row `top`:
    a row's number, or "up" / "down" where a tap pages."""
    if n <= room:
        return list(range(n))
    out = ["up"] if top > 0 else []
    more = room - len(out)
    return out + (list(range(top, top + more - 1)) + ["down"] if top + more < n else list(range(top, n)))


def paged(n, top, room, way):
    """The first row after paging down (way 1) or up (-1)."""
    if way > 0:
        shown = [s for s in slots(n, top, room) if isinstance(s, int)]
        return shown[-1] + 1 if shown and shown[-1] + 1 < n else top
    back = top - max(1, room - 2)
    return back if back > 1 else 0  # (one row under an "up" slot is no page: the top instead)


def pages(n, room):
    """The first row of each page that paging down from the top passes: [0] when the rows fit."""
    tops = [0]
    while paged(n, tops[-1], room, 1) != tops[-1]:
        tops.append(paged(n, tops[-1], room, 1))
    return tops


def page_marks(n, top, room, height):
    """The marks down the right of a paged list, after the Light Phone as Kevin describes it (the dots are in no
    source read here; the scroll bar is the SDK's): -> (the page showing, counted from 0,
    [(kind, y, h)]). A dot a page, the showing one's filled ("dot") and the others rings; where the pages are too
    many for dots, the Light SDK's scroll bar instead (its LightScrollView): a hairline the list's height ("rail")
    and on it a thumb as long as the share of the rows that shows (its 0.1 and 0.85 the least and the most),
    as far down as the pages are through."""
    tops = pages(n, room)
    page = max(i for i, first in enumerate(tops) if first <= top)
    if len(tops) * PITCH - (PITCH - DOT) <= height - 2 * DOT:
        first = (height - len(tops) * PITCH + PITCH - DOT) // 2
        return page, [("dot" if i == page else "ring", first + i * PITCH, DOT) for i in range(len(tops))]
    thumb = round(height * min(max(room / n, 0.1), 0.85))
    return page, [("rail", 0, height), ("thumb", round((height - thumb) * page / (len(tops) - 1)), thumb)]


def stepped_to(order, chosen, way):
    """The buttons' way through what can be tapped. `order`: the things as they stand, top to bottom (the paging
    slots "up" and "down" and the slider's track among them); `chosen`: the one the buttons are on (None: none
    yet); way: 1 down, -1 up. -> (the thing to be on, the page to turn: 1, -1 or 0). The paging slots and the
    track are stepped over: past a page's last row the page turns, if there is another."""
    rows = [t for t in order if t not in ("up", "down", "slide")]
    if not rows:
        return None, 0
    if chosen not in rows:
        return (rows[0] if way > 0 else rows[-1]), 0
    i = rows.index(chosen) + way
    if 0 <= i < len(rows):
        return rows[i], 0
    turn = way if ("down" if way > 0 else "up") in order else 0
    return chosen, turn


def touch(armed, what, on):
    """A press, from coming down to being let go. `armed` is the thing it came down on, for
    as long as it has not left it (None: no press, or one that has left); `what` is "press",
    "move" or "release", and `on` the thing the pointer is on as that happens.
    -> (armed after it, the thing just tapped or None). Only a release on the thing the
    press came down on and never left is a tap."""
    if what == "press":
        return on, None
    if what == "move":
        return (armed if on == armed else None), None
    return None, (armed if on == armed else None)


def middle(things, what):
    """Where the pointer is taken when the buttons' mark comes onto a thing: its middle, or None when it is not
    there. (Kevin, 2026-12-20: "when we move the cursor after highlighting with the probe or drum, the cursor
    should start from the highlighted item". The drum marks, the pointer goes with the mark unseen, deskd.py hides
    the arrow at the drum and shows it at the ball's next move: from there.)"""
    return next(((x + w // 2, y + h // 2) for it, x, y, w, h in things if it == what), None)


def marked(chosen, pointed):
    """What OK, or A, taps: the buttons' mark, and with none the thing the pointer is on, which shows lit just the
    same (Kevin, 2026-12-19: "clicking A while highlighted with the mouse should work too"). Not the slider's
    track: that is slid, not tapped."""
    it = chosen if chosen is not None else pointed
    return None if it == "slide" else it


def hold_or_tap(down, lasted, spent):
    """What a press of A comes to in an app that has a use for A held (run(): `held`), asked while its key is down
    and again once it is up. down: the key is still down; lasted: for how many seconds it has been, or was (0 when
    it is up and no release of it came here: a pretend press sent to the window alone, which the server's keys
    never show, or one let go over another window; a tap at once, as every press was before); spent: the hold has
    been done, or another key went down with it. -> "hold" once it has lasted HOLD_S (found out only after it is
    up, too: that was no tap), "tap" when it is let go sooner, None for nothing, or nothing yet."""
    if spent:
        return None
    return "hold" if lasted >= HOLD_S else None if down else "tap"


def key_down(keys, code):  # is the key of this code down, by the server's own account (QueryKeymap's 32 bytes: key N is bit N % 8 of byte N // 8)
    return bool(keys[code >> 3] >> (code & 7) & 1)


def drum_sign(step):
    """The sign a click of the drum is in an editor that shows "-" and "+" (step: 1 down, -1 up, as stepped_to()'s
    way): up is more, as he asked the same evening for up to be elsewhere. Kevin, 2026-12-26: "allow the drum to
    change values when we;re on a setting"."""
    return "-" if step > 0 else "+"


def fitted(left, right, room, width):
    """A row's word and its value as they fit in `room` pixels (`width`: a text's): too long, the longer of the
    two loses its end, and a word that lost some ends in ".." (Kevin's film of 2026-12-30: in Files
    "hubba-calibrate-res" and "hubba-calibrate-s" were two cut names with nothing to say so)."""
    whole = left
    while (left or right) and width(left) + width(right) + (6 if right else 0) > room:
        left, right = (left[:-1], right) if width(left) >= width(right) else (left, right[:-1])
    if left != whole:
        while left and width(left + "..") + width(right) + (6 if right else 0) > room:
            left = left[:-1]
        left = left.rstrip() + ".." if left else left
    return left, right


def editor(W, H, known, under=0):
    """Where an editor's things are in a window W by H: {name: (x, y, w, h)}. From the top:
    "back", a row; "value", the room that is left, for the value; "slide", the slider's
    band; "-" and "+", half the width each; "cancel", a row; "help", `under` rows for the
    words about the setting. `known`: how many values there are and which it is; without
    that there is no slider and no cancel. All that is tapped is a row high at the least,
    and the buttons 40 across (check()): the probe is not precise."""
    out, y = {"back": (0, 0, W, ROW)}, H - under * ROW
    if under:
        out["help"] = (0, y, W, under * ROW)
    if known:
        y -= ROW
        out["cancel"] = (0, y, W, ROW)
    y -= GAP + BUTTON
    half = (W - 2 * EDGE - GAP) // 2
    out["-"], out["+"] = (EDGE, y, half, BUTTON), (W - EDGE - half, y, half, BUTTON)
    if known:
        y -= GAP + BAND
        out["slide"] = (EDGE, y, W - 2 * EDGE, BAND)
    out["value"] = (0, ROW, W, y - GAP - ROW)
    return out


def rail(band):  # a slider's track in its band: the first and the last pixel across that the knob's middle stands at
    return band[0] + 3, band[0] + band[2] - 4


def pace(count, length):
    """The pixels of sliding that are one value on, for `count` values and a track `length`
    long: the whole track is the whole range, but never under FINEST a value. (Then the
    range is longer than the track: lift, and slide again.)"""
    return max(FINEST, length / (count - 1))


def slid(k, dx, per):
    """How many values on (back, when under 0) a slide has come to: it was k, and the
    pointer is now dx pixels from where it was pressed, at `per` pixels a value. The value
    under the pointer, but one more pixel is asked of it before it leaves the value it has:
    a pointer that jitters at the border of two does not flip between them, and a press
    alone, or one that slides a pixel as it lands, is nothing."""
    return round(dx / per) if abs(dx - k * per) >= per / 2 + FINEST / 2 else k


def backed(rows, tap, held=None):
    """Every list has a way back as its first row (Kevin, 2026-12-28: "put a back button at the top of settings (and
    anything where back isn't in the list)"). A list whose own first row is "< Back" is left as it is; one with none
    (an app's first list: Settings' categories, Files, Help's pages, Tools, a tool's first screen) gets one over its
    rows, and that one leaves the app, as Back's button does there. -> (rows, tap, held) with it: the app's own rows
    keep the numbers the app knows them by."""
    own = [True]  # whether the rows as they were last asked for had a way back of their own (a tap is on those rows)

    def all_rows():
        got = list(rows())
        own[0] = bool(got) and got[0][0].startswith("< Back")
        return got if own[0] else [("< Back", "")] + got

    def a_tap(row, steps):
        if not own[0] and row == 0:
            sys.exit(0)
        tap(row - (not own[0]), steps)

    def a_hold(row):  # (A held on the row made here: nothing. Never the app's row -1, which in Python is its last)
        if own[0] or row:
            held(row - (not own[0]))

    return all_rows, a_tap, a_hold if held else None


def run(title, rows, tap, every=1.0, held=None):
    """Show rows() until the window is closed. rows() -> [(left, right)], asked again after
    each tap and every `every` seconds. A tap on a row is tap(row, 1): its one thing done.
    A row with a third thing has an editor instead (above), which the tap opens:
        (the value's place among its values, how many there are)   the slider; with fewer than two, only "-" and "+"
        (the value's place, [every value's name])                  the chooser
    and either with a third thing, the words about the row (its help), shown in the editor.
    What is done in the editor is tap(row, steps): the value so many places on, or back
    (under 0); the row is then asked for again, for where the value has got to.
    held(row), if the app gives one: A held for HOLD_S on a row of the list (no editor open, no paging slot) is
    that, once, and the rows are asked for again; A is then a tap only as it is let go (above: "A held")."""
    from Xlib import X, XK, Xutil, display
    rows, tap, held = backed(rows, tap, held)  # (no list without its "< Back")
    look = SKINS.get(os.environ.get("DESK_SKIN"), SKINS["mac"])
    light = look is SKINS["light"]  # the Light skin: its paged lists have the pages' marks, its slider is the Light SDK's bar
    W, H, x, y = 125, 118, 2, 22  # (mlvwm's frame is a few pixels each side: 125 fits the 135 screen)
    m = re.search(r"-geometry[ =](\d+)x(\d+)(?:\+(-?\d+)\+(-?\d+))?", " ".join(sys.argv[1:]))
    if m:
        W, H, x, y = (int(v) if v else was for v, was in zip(m.groups(), (W, H, x, y)))
    d = display.Display()
    screen = d.screen()
    win = screen.root.create_window(x, y, W, H, 0, screen.root_depth, X.InputOutput, X.CopyFromParent, background_pixel=look["bg"],
                                    event_mask=X.ExposureMask | X.StructureNotifyMask | X.KeyPressMask | X.ButtonPressMask | X.ButtonReleaseMask | X.PointerMotionMask | X.LeaveWindowMask | (X.KeyReleaseMask if held else 0))
    win.set_wm_name(title)
    win.set_wm_class(title.lower(), title)
    win.set_wm_normal_hints(flags=Xutil.USPosition | Xutil.USSize)  # (the window manager puts it where it was asked)
    delete = d.intern_atom("WM_DELETE_WINDOW")
    win.set_wm_protocols([delete])
    win.change_property(d.intern_atom("_HUBBA_DRUM_KEYS"), d.intern_atom("CARDINAL"), 32, [1])  # (deskd.py: the drum's clicks come as Up and Down, to the window that has the keys: as the wheel they went to whatever the pointer was on, and with it on the line above, to nobody)
    if held:  # A held is the app's: A and B are asked for as they are held, the keys F1 and F2 (deskd.py; buttons.py asks the same). Its Return for A is made when A is let go, a tap however long A was down
        # ponytail: deskd.py looks for this on the Light skin only (its `apps` is empty on the Mac skin, where the drum comes as the wheel for the same reason): there A stays that tap, and only OK's own button and a keyboard's Return can be held. The Mac skin's is deskd.py's to pass on, by the window that has the keys
        win.change_property(d.intern_atom("_HUBBA_OWN_AB"), d.intern_atom("CARDINAL"), 32, [1])
    font = d.open_font(next(name for name in FONTS if d.list_fonts(name, 1)))
    gcs = {c: win.create_gc(foreground=look[c], font=font, graphics_exposures=False) for c in look}
    hots = [win.create_gc(foreground=c, font=font, graphics_exposures=False) for c in RAINBOW]  # the rainbow's, one a colour (made once: a letter is then one request, not two)
    bigs, extents, wraps = [], {}, {}  # BIG's faces that the server has, each with its gc, opened with the first editor; what each text measures; a help's lines

    def extent(face, text):  # (asking the server is a round trip: once for each text in each face)
        if (face.id, text) not in extents:
            extents[face.id, text] = face.query_text_extents(text.encode("latin-1", "replace"))
        return extents[face.id, text]

    def width(text):
        return extent(font, text).overall_width

    win.map()
    top, shown, due, now_rows, pressed = 0, [], 0.0, rows(), -1000  # (shown: the picture's parts as they were last painted)
    where = None  # the pointer's place in the window, None out of it
    under = None  # what the pointer is on: a row's number, "up" or "down", or one of the editor's things by its name
    armed = None  # what a press came down on, while it has not left it (touch())
    struck, struck_until = None, 0.0  # what was last let go of, and until when it is still shown the other way round
    edit = None  # the editor that is open: [its row, that row's word, the value's place and its text when it opened, its list's first row, whether the slider's help has the window]
    step_at, stepped = 0.0, False  # a press held on "-" or "+": when it steps next, and whether it has (then letting go is no step more)
    drag = None  # a slide along the track: [the pointer's x at the press, the value's place then, the values slid so far, the pointer's x if it has moved since]
    chosen = None  # what the buttons have marked (stepped_to()); None: the pointer says what is marked
    carried, carried_at = None, None  # the mark the pointer was last taken to, and where that was (middle()): its own move there is not the hand's
    down = {}  # with `held`: A's keys (F1, Return) and B's (F2) that are down: {the key's code: [when it went down by the server's clock (ms), by ours, how long it had lasted at its last release (a repeat's too; 0: none yet), whether it is spent (hold_or_tap())]}
    let_go = (0, 0)  # ...and the key last let go, with when (the server's clock): a press of the same key at that moment is a held key's repeat

    def editing():  # the open editor's row's third thing (the value's place, how many or their names); None with none open
        nonlocal edit
        if edit and not (edit[0] < len(now_rows) and now_rows[edit[0]][0] == edit[1] and len(now_rows[edit[0]]) > 2):
            edit = None  # (its row has gone from under it: the list again)
        return now_rows[edit[0]][2] if edit else None

    def wrapped(e):  # an editor's help in lines that fit the window ([] with none); each word is measured once
        text = e[2] if e[2:] else ""
        if (text, W) not in wraps:
            lines = [""]
            for word in text.split():
                both = (lines[-1] + " " + word).strip()
                if lines[-1] and sum(width(w) for w in both.split()) + both.count(" ") * width(" ") > W - 2 * EDGE - GUTTER * light:  # (short of the pages' marks, which a help of more than a screen has)
                    lines.append(word)
                else:
                    lines[-1] = both
            wraps[text, W] = [line for line in lines if line]
        return wraps[text, W]

    def under_it(e):  # how many rows of its help a slider's editor shows under its controls (the value is then the 17-pixel face's)
        return max(1, (H - 105) // ROW) if wrapped(e) else 0

    def listed():  # the rows that show: the app's, or an editor's list (the way back, then each value, the one it is marked, then its help)
        e = editing()
        if e and (isinstance(e[1], list) or edit[5]):
            names = e[1] if isinstance(e[1], list) else []
            return [("< Back", edit[1])] + [(name, "now" if n == e[0] else "") for n, name in enumerate(names)] + [("", "")] * bool(names and wrapped(e)) + [(line, "") for line in wrapped(e)]
        return now_rows

    def things():  # all that can be tapped as the window stands: [(what, x, y, w, h)]
        e = editing()
        if e and not isinstance(e[1], list) and not edit[5]:  # (the help under the controls is tapped only when there is more of it)
            return [(what, *box) for what, box in editor(W, H, e[1] > 1, under_it(e)).items() if what != "value" and (what != "help" or len(wrapped(e)) > under_it(e))]
        return [(slot, 0, i * ROW, W, ROW) for i, slot in enumerate(slots(len(listed()), edit[4] if edit else top, max(1, H // ROW)))]

    def on(place):  # the thing at a place, or None
        return next((what for what, x, y, w, h in things() if place and x <= place[0] < x + w and y <= place[1] < y + h), None)

    def page(way):
        nonlocal top
        if edit:
            edit[4] = paged(len(listed()), edit[4], max(1, H // ROW), way)
        else:
            top = paged(len(now_rows), top, max(1, H // ROW), way)

    def do(what):  # a tap on `what` (or "-" or "+" held)
        nonlocal top, edit, now_rows, struck_until, chosen
        e, was = editing(), (edit and (edit[0], edit[4], edit[5]), top, [r[0] for r in now_rows])
        if what in ("up", "down"):
            page(1 if what == "down" else -1)
        elif e is None and len(now_rows[what]) > 2:
            edit = [what, now_rows[what][0], now_rows[what][2][0], now_rows[what][1], 0, False]  # (opened, and nothing changed)
        elif e is None:
            tap(what, 1)
        elif what in ("-", "+"):
            tap(edit[0], 1 if what == "+" else -1)
        elif what == "help":
            edit[4:] = 0, True  # the words about it, on a page of their own
        elif edit[5]:
            if what == 0:
                edit[4:] = 0, False  # that page's first row: back to the controls
        elif isinstance(what, int) and what > len(e[1]):
            pass  # (a line of the help under a chooser's values)
        else:  # the ways out: "back", "cancel", and of the chooser's rows the first (back) or a value
            steps = edit[2] - e[0] if what == "cancel" else what - 1 - e[0] if isinstance(what, int) and what else 0
            if steps:
                tap(edit[0], steps)
            edit = None
        now_rows = rows()
        if not edit and [r[0] for r in now_rows] != was[2]:
            top = 0  # another list (a folder entered) starts at its top
        if (edit and (edit[0], edit[4], edit[5]), top, [r[0] for r in now_rows]) != was:
            struck_until = 0.0  # another screen: what is under the pointer there was not pressed
            chosen = None if chosen is None else "afresh"  # ...and the buttons' mark begins at its top

    def okay():  # OK: a tap on what is marked (marked())
        nonlocal struck, struck_until
        it = marked(chosen, on(where))
        if it is not None and it in [t[0] for t in things()]:
            struck, struck_until = it, time.monotonic() + STRUCK_S
            do(it)

    def slide():  # the slide's pointer has moved: the value to where that takes it
        nonlocal now_rows
        e = editing()
        if drag and drag[3] is not None and e:
            x0, x1 = rail(editor(W, H, True)["slide"])  # (the track is as long whatever stands under it)
            drag[2:] = slid(drag[2], drag[3] - drag[0], pace(e[1], x1 - x0)), None
            to = min(max(drag[1] + drag[2], 0), e[1] - 1)  # (its ends hold)
            if to != e[0]:
                tap(edit[0], to - e[0])
                now_rows = rows()

    def picture(inverse):
        """What the window is to show, in parts that are each painted by themselves:
        [(x, y, w, h, the kind of part, how it shows, what it shows...)]. How: "pressed" for
        `inverse`, "under" for what the pointer is on."""
        def how(what):
            return "pressed" if what == inverse else "under" if what == under else ""

        e = editing()
        if e and not isinstance(e[1], list) and not edit[5]:  # the editor
            n, words = under_it(e), wrapped(e)
            at = editor(W, H, e[1] > 1, n)
            parts = [(*at["back"], "row", how("back"), "< Back", edit[1]), (*at["value"], "value", "", now_rows[edit[0]][1])]
            parts += [(*at[sign], "sign", how(sign), sign) for sign in "-+"]
            if "slide" in at:
                parts += [(*at["slide"], "slide", how("slide"), *e[:2]), (*at["cancel"], "row", how("cancel"), "Cancel (was %s)" % edit[3], "")]  # (all of it at the left: with no help under it this row is the window's last, and the keyboard's tab covers that row's right end, where "was 2 of 5" stood until 2026-12-30 and showed as "was 2 o")
            more = len(words) > n  # the help's first lines, the last of them saying so when there are more
            parts += [(0, at["help"][1] + i * ROW, W, ROW, "row", how("help") if more else "", line, "v more" if more and i == n - 1 else "") for i, line in enumerate(words[:n])]
            return parts
        now_listed, first, room = listed(), edit[4] if edit else top, max(1, H // ROW)
        marked = light and len(now_listed) > room  # (the rows then stop short of the marks)
        return [(0, i * ROW, W - GUTTER * marked, ROW, "row", how(slot), *(now_listed[slot][:2] if isinstance(slot, int) else ({"up": "^  back up", "down": "v  more"}[slot], "")))
                for i, slot in enumerate(slots(len(now_listed), first, room))] + [(W - GUTTER, 0, GUTTER, H, "pages", "", *page_marks(len(now_listed), first, room, H))] * marked

    def paint(x, y, w, h, kind, how, *shows):
        """One part of the picture, straight into the window: its room cleared (to a bar of
        the skin's colour when it is pressed), then what it shows. (No picture drawn beside
        and copied whole, as there was: the pointer gone to another row then cost every row
        again, 44 requests where these are 16, and python-xlib takes a quarter of a
        millisecond over each on this board. What a text measures is asked for before the
        room is cleared, not between: the clearing and the drawing then reach the server
        together, and no picture of the screen has the room empty.)"""
        pressed = how == "pressed"
        ink = gcs["bg"] if pressed else hots[0] if how == "under" else gcs["fg"]  # its marks: the background's colour on the bar, the rainbow's first under the pointer
        marks = []  # the texts to draw: (gc, x, the line they stand on, the words)
        if kind == "row":  # a word at the left, a value at the right
            left, right = fitted(shows[0], shows[1].encode("latin-1", "replace").decode("latin-1"), w - 2 * EDGE, width)
            for at, words in ((x + EDGE, left), (x + w - EDGE - width(right), right)):
                if how != "under":
                    marks.append((ink, at, y + ROW - 3, words))
                for n, letter in enumerate(words if how == "under" else ""):  # under the pointer: a colour a letter
                    marks.append((hots[n % len(hots)], at, y + ROW - 3, letter))
                    at += width(letter)
        elif kind == "value":  # an editor's value, as large as fits
            if not bigs:
                bigs.extend((face, win.create_gc(foreground=look["fg"], font=face, graphics_exposures=False)) for face in [d.open_font(name) for name in BIG if d.list_fonts(name, 1)])
                bigs.append((font, gcs["fg"]))
            for face, gc in bigs:
                size = extent(face, shows[0])
                if size.overall_width <= w - 2 * EDGE and size.font_ascent + size.font_descent <= h or face is font:
                    marks.append((gc, x + (w - size.overall_width) // 2, y + (h + size.font_ascent - size.font_descent) // 2, shows[0]))
                    break
        win.fill_rectangle(gcs["fg" if pressed else "bg"], x, y, w, h)
        for gc, at, line, words in marks:
            if words:
                win.draw_text(gc, at, line, words.encode("latin-1", "replace"))
        if kind == "sign":  # "-" or "+": a frame, and the sign drawn (a face's "-" is a speck)
            if not pressed:
                win.rectangle(gcs["fg"], x, y, w - 1, h - 1)
            win.fill_rectangle(ink, x + w // 2 - 4, y + h // 2 - 1, 9, 3)
            if shows[0] == "+":
                win.fill_rectangle(ink, x + w // 2 - 1, y + h // 2 - 4, 3, 9)
        elif kind == "slide":  # the slider: its track, and the knob where the value is among its values
            x0, x1 = rail((x, y, w, h))
            at = x0 + round(shows[0] / (shows[1] - 1) * (x1 - x0))
            if light:  # as the Light SDK's LightProgressBar: a hairline the track's length, thick as far as the value (and a knob's width there, so the least value shows too)
                win.fill_rectangle(ink, x0, y + h // 2, x1 - x0 + 1, 1)
                win.fill_rectangle(ink, x0, y + h // 2 - 2, at - x0 + 1, 5)
                win.fill_rectangle(ink, at - 1, y + 3, 3, h - 6)
            else:
                win.fill_rectangle(ink, x0, y + h // 2 - 1, x1 - x0 + 1, 2)
                win.fill_rectangle(ink, at - 2, y + 2, 5, h - 4)
        elif kind == "pages":  # the pages' marks (page_marks()): the showing page's in the rainbow's colour for that page, the rest in the skin's
            for mark, top_y, high in shows[1]:
                here = hots[shows[0] % len(hots)] if mark in ("dot", "thumb") else gcs["fg"]
                if mark == "rail":
                    win.fill_rectangle(here, x + DOT // 2, y + top_y, 1, high)
                elif mark == "thumb":
                    win.fill_rectangle(here, x + DOT // 2 - 1, y + top_y, 3, high)
                elif mark == "dot":  # a disc of five: a cross of two bars
                    win.fill_rectangle(here, x + 1, y + top_y, DOT - 2, DOT)
                    win.fill_rectangle(here, x, y + top_y + 1, DOT, DOT - 2)
                else:  # a ring of five: four sides of three
                    for side in ((x + 1, y + top_y, DOT - 2, 1), (x + 1, y + top_y + DOT - 1, DOT - 2, 1), (x, y + top_y + 1, 1, DOT - 2), (x + DOT - 1, y + top_y + 1, 1, DOT - 2)):
                        win.fill_rectangle(here, *side)

    while True:  # (the X connection cut ends this by its exception)
        while d.pending_events():
            e = d.next_event()
            way = 0
            step = 0  # the buttons' mark, a thing down or up
            signs = editing() is not None and not isinstance(editing()[1], list) and not edit[5]  # an editor with "-" and "+" shows
            if e.type == X.KeyRelease:  # (asked for only with `held`. A repeat's release too: whether the key is up is asked of the server, below)
                let_go = (e.detail, e.time)
                if e.detail in down:
                    down[e.detail][2] = (e.time - down[e.detail][0]) / 1000
            elif e.type == X.KeyPress:
                key = d.keycode_to_keysym(e.detail, 0)
                mine = held is not None and key in (XK.XK_F1, XK.XK_Return, XK.XK_F2)  # A's keys and B's, in an app that has a use for A held
                if mine and (e.detail in down or (e.detail == let_go[0] and e.time - let_go[1] < 3)):
                    continue  # a held key's repeat (the server makes them a release and a press at one moment): it is still the one press
                with_it = bool(down)
                for press in down.values():
                    press[3] = True  # another key with A: A's press is nothing more (A and B together are the way home; the drum takes the mark from under it)
                if mine:
                    down[e.detail] = [e.time, time.monotonic(), 0.0, with_it or key == XK.XK_F2]
                    if key != XK.XK_F2:
                        continue  # A: nothing as it goes down. A tap as it is let go, or the app's `held` (below)
                    key = XK.XK_Escape  # B: Back, once a press
                if key in (XK.XK_q, XK.XK_Escape):
                    if edit:
                        edit = armed = drag = None  # (as "< Back": the value stays as it is)
                        chosen = None if chosen is None else "afresh"
                    elif now_rows and now_rows[0][0].startswith("< Back"):
                        do(0)  # the page's own way back
                    else:
                        return
                elif key in (XK.XK_Return, XK.XK_KP_Enter, XK.XK_space):
                    okay()
                elif signs and key in (XK.XK_Left, XK.XK_Right):  # (not A and B: held together they are the way home, and a held key repeats: "+" on the brightness, at the server's rate)
                    do("+" if key == XK.XK_Right else "-")
                elif key in (XK.XK_F3, XK.XK_Tab):  # Next: the next page, and after the last the first
                    before = edit[4] if edit else top
                    page(1)
                    if (edit[4] if edit else top) == before:
                        if edit:
                            edit[4] = 0
                        else:
                            top = 0
                    chosen = None if chosen is None else "afresh"
                step = (key == XK.XK_Down) - (key == XK.XK_Up)
                way = (key in (XK.XK_Next, XK.XK_F2)) - (key in (XK.XK_Prior, XK.XK_F1)) if not signs else 0
            elif e.type == X.ButtonPress and e.detail in (4, 5):
                step = 1 if e.detail == 5 else -1
            elif e.type == X.ButtonPress and e.detail == 1:
                again, pressed = e.time - pressed < 400, e.time
                if again:
                    continue  # (a double click, as the icons ask for, is one tap here: not two steps, nor a folder and what lands under the pointer)
                where = (e.event_x, e.event_y)
                armed, _ = touch(None, "press", on(where))
                step_at, stepped = time.monotonic() + REPEAT_AFTER_S, False
                drag = [e.event_x, editing()[0], 0, None] if armed == "slide" else None
            elif e.type == X.ButtonRelease and e.detail == 1:
                slide()
                was = "slide" if drag else armed
                where = (e.event_x, e.event_y)
                armed, tapped = touch(armed, "release", on(where))
                drag = None
                if was is not None:
                    struck, struck_until = was, time.monotonic() + STRUCK_S
                if tapped is not None and tapped != "slide" and not stepped:
                    do(tapped)
            elif e.type in (X.MotionNotify, X.LeaveNotify):
                chosen = None if e.type == X.MotionNotify and (e.event_x, e.event_y) != carried_at else chosen  # the pointer moved (not by being taken to the mark): the mark is its own again
                where = (e.event_x, e.event_y) if e.type == X.MotionNotify and 0 <= e.event_y < H and 0 <= e.event_x < W else None
                armed, _ = touch(armed, "move", on(where))
                if drag and e.type == X.MotionNotify:
                    drag[3] = e.event_x  # (a slide goes on wherever the pointer gets to, off the track and out of the window: only along counts)
            elif e.type == X.ConfigureNotify:
                W, H = max(1, e.width), max(1, e.height)
            elif e.type == X.Expose and e.count == 0:
                shown = []
            elif e.type == X.DestroyNotify or (e.type == X.ClientMessage and e.data[1][0] == delete):
                return
            if step and signs:  # in an editor that shows "-" and "+" the drum is the value, not the mark: a click a step, up more
                do(drum_sign(step))
                step = 0
            if way:
                page(way)
                chosen = None if chosen is None else "afresh"
            if step:
                chosen, turn = stepped_to([t[0] for t in things()], chosen if chosen is not None else on(where), step)  # (from what the pointer has marked, when the buttons have marked nothing: one takes over from the other)
                if turn:
                    page(turn)
                    order = [t for t in (t[0] for t in things()) if t not in ("up", "down", "slide")]
                    chosen = (order[0] if turn > 0 else order[-1]) if order else None
        if down:  # A's key or B's is down, or was when last asked. The server is asked which keys are down: a held key's repeats come as a release and a press with the key down all the while, and a release may have gone to another window
            keys = d.query_keymap()
            if d.pending_events():
                continue  # (what came with the answer is had first: a key that is up by it has then had its release here, if one is to come)
            for code, (_, ours, lasted, spent) in list(down.items()):
                still = key_down(keys, code)
                does = hold_or_tap(still, time.monotonic() - ours if still else lasted, spent)
                if still:
                    down[code][3] = spent or does == "hold"
                else:
                    del down[code]  # ponytail: let go and pressed again before this asking, it is still the one press, and the first's tap is lost. X's own word for each release (XKB's detectable repeat), if two taps ever come that fast
                if does == "tap":
                    okay()
                elif does == "hold" and not edit and isinstance(it := marked(chosen, on(where)), int):  # (a row of the app's own list: no paging slot, nothing of an editor)
                    held(it)
                    now_rows, due = rows(), time.monotonic() + every
        if armed in ("-", "+") and editing() and time.monotonic() >= step_at:  # held there (and the editor still is): the next step
            do(armed)
            step_at, stepped = time.monotonic() + REPEAT_EVERY_S, True
        slide()  # (once for all the moves that had come: each change is a file written, or Hubba asked)
        if time.monotonic() >= due:
            now_rows, due = rows(), time.monotonic() + every
        if top >= len(now_rows):
            top = 0
        if chosen is not None:  # the buttons' mark: on a thing that is there, or (another screen: "afresh") on the first
            there = [t for t in (t[0] for t in things()) if t not in ("up", "down", "slide")]
            chosen = chosen if chosen in there else there[0] if there else None
        if chosen != carried:  # the buttons' mark is on another thing: the pointer goes there with it (middle())
            carried = chosen
            if (at := middle(things(), chosen)) is not None:
                carried_at = where = at
                win.warp_pointer(*at)
        under = chosen if chosen is not None else on(where)  # (asked for here: a tap or a page may have put something else under a pointer that has not moved)
        inverse = "slide" if drag else armed if armed is not None else struck if time.monotonic() < struck_until else None
        now = picture(inverse)
        if [part[:4] for part in now] != [part[:4] for part in shown]:  # other places (another list's length, an editor, a size): all of it afresh
            win.clear_area()
            shown = []
        for n, part in enumerate(now):  # only the parts that are not as they show: the pointer on another row is two rows, a slide the track and the value
            if shown[n:n + 1] != [part]:
                paint(*part)
        shown = now
        d.flush()
        if not d.pending_events():
            wake = min([due] + ([struck_until] if time.monotonic() < struck_until else []) + ([step_at] if armed in ("-", "+") else []) + [press[1] + HOLD_S for press in down.values() if not press[3]])  # (the bar is taken off when its time is up; a held press steps when its is; A held is the app's when its is)
            select.select([d], [], [], max(0.0, wake - time.monotonic()))


def check():
    assert slots(5, 0, 9) == [0, 1, 2, 3, 4]
    assert slots(20, 0, 9) == [0, 1, 2, 3, 4, 5, 6, 7, "down"]
    assert paged(20, 0, 9, 1) == 8 and slots(20, 8, 9) == ["up", 8, 9, 10, 11, 12, 13, 14, "down"]
    assert paged(20, 8, 9, 1) == 15 and slots(20, 15, 9) == ["up", 15, 16, 17, 18, 19]
    assert paged(20, 15, 9, 1) == 15  # nothing below: it stays
    assert paged(20, 15, 9, -1) == 8 and paged(20, 8, 9, -1) == 0 and paged(20, 0, 9, -1) == 0
    seen, top = [], 0
    for _ in range(40):  # paging down from the top passes every row once
        seen += [s for s in slots(203, top, 9) if isinstance(s, int)]
        if paged(203, top, 9, 1) == top:
            break
        top = paged(203, top, 9, 1)
    assert seen == list(range(203)), seen[:20]
    # every list has its way back: a list's own is left as it is; a list with none gets one over it, which leaves the app, and the app's rows keep their numbers (a tap, an editor's step, A held; A held on the row made here is nothing)
    lists, taps = [[("< Back", ""), ("a", "1")], [("Panel", ">"), ("System", ">")]], []
    r, t, h = backed(lambda: lists[0], lambda row, steps: taps.append((row, steps)), taps.append)
    assert r() == lists[0] and (t(1, 1), t(0, 1), h(1), h(0)) and taps == [(1, 1), (0, 1), 1, 0]
    del lists[0], taps[:]
    assert r() == [("< Back", ""), ("Panel", ">"), ("System", ">")] and (t(2, -3), h(2), h(0)) and taps == [(1, -3), 1]
    try:
        t(0, 1)
        raise AssertionError("a tap on the way back made here did not leave")
    except SystemExit as left:
        assert left.code == 0 and taps == [(1, -3), 1]  # (and the app was told of no tap)
    assert backed(lambda: [], None)[0]() == [("< Back", "")] and backed(lambda: [], None)[2] is None
    # the buttons' way: down and up a thing, the paging slots and the track stepped over, the page turned past its last row
    page_two = ["up", 8, 9, 10, "down"]
    assert stepped_to(page_two, None, 1) == (8, 0) and stepped_to(page_two, None, -1) == (10, 0) and stepped_to(page_two, 9, 1) == (10, 0) and stepped_to(page_two, 9, -1) == (8, 0)
    assert stepped_to(page_two, 10, 1) == (10, 1) and stepped_to(page_two, 8, -1) == (8, -1) and stepped_to([0, 1, 2], 2, 1) == (2, 0) and stepped_to([0, 1, 2], 0, -1) == (0, 0)
    six = lambda text: 6 * len(text)  # (a face six pixels a letter)
    assert fitted("Brightness", "100 %", 127, six) == ("Brightness", "100 %") and fitted("hubba-calibrate-result.txt", "589 B", 127, six) == ("hubba-calibra..", "589 B") and fitted("a" * 40, "", 60, six) == ("a" * 8 + "..", "") and fitted("", "", 5, six) == ("", "")
    assert all(six(l) + six(r) + (6 if r else 0) <= room for room in (30, 60, 127) for l, r in [fitted("a long word here", "and a value", room, six)])
    assert stepped_to(["back", "-", "+", "slide", "cancel"], "+", 1) == ("cancel", 0) and stepped_to([], None, 1) == (None, 0) and stepped_to(page_two, 77, 1) == (8, 0)
    # OK and A: the buttons' mark first, else what the pointer is on; never the track, and nothing with neither
    assert middle([("up", 0, 0, 135, 16), (4, 0, 16, 135, 16), ("down", 0, 130, 135, 16)], 4) == (67, 24) and middle([(4, 0, 16, 135, 16)], 5) is None and middle([], None) is None
    assert stepped_to(page_two, 9, 1) == (10, 0) and stepped_to(page_two, "up", 1)[0] == stepped_to(page_two, None, 1)[0]  # (the drum from the row the pointer has marked; from a paging slot, as from nothing)
    assert marked(None, 3) == 3 and marked(5, 3) == 5 and marked(None, None) is None and marked(None, "slide") is None and marked(0, None) == 0 and marked(None, "+") == "+"
    # A held, where the app has a use for it: down, nothing yet; let go inside HOLD_S, a tap; down for HOLD_S, the hold (found out late, too), once: spent, its letting go is nothing
    assert hold_or_tap(True, 0.2, False) is None and hold_or_tap(False, 0.2, False) == "tap" and hold_or_tap(False, 0.0, False) == "tap" and hold_or_tap(True, HOLD_S, False) == "hold" and hold_or_tap(False, 0.9, False) == "hold"
    assert hold_or_tap(True, 2.0, True) is None and hold_or_tap(False, 2.0, True) is None and hold_or_tap(False, 0.1, True) is None  # the hold done, or B down with it: nothing more
    assert 0.3 <= HOLD_S <= 1  # a hold is longer than a tap, and far under the five seconds of any button that set the panel up again (deskd.py)
    keys = [0] * 32
    keys[36 >> 3] = 1 << (36 & 7)  # the server's keys with Return down alone (its code on the board's server, 36: deskd.py's AWAY)
    assert key_down(keys, 36) and not any(key_down(keys, code) for code in range(256) if code != 36) and key_down([255] * 32, 255)
    assert drum_sign(-1) == "+" and drum_sign(1) == "-"  # the drum in an editor: up is more
    # the pages' marks: a dot a page, the showing page's filled, all of them in the list's height and clear of each other
    assert pages(5, 9) == [0] and pages(20, 9) == [0, 8, 15]
    assert [page_marks(20, at, 9, 118)[0] for at in (0, 8, 15)] == [0, 1, 2] and page_marks(20, 9, 9, 118)[0] == 1  # (a top that paging up left between two pages: the page before it)
    page, marks = page_marks(20, 8, 9, 118)
    assert [kind for kind, _, _ in marks] == ["ring", "dot", "ring"] and marks[0][1] >= DOT and marks[-1][1] + DOT <= 118 - DOT
    assert all(b[1] - a[1] == PITCH for a, b in zip(marks, marks[1:])) and marks[0][1] + marks[-1][1] + DOT in (117, 118, 119)  # (in the middle of the height)
    for at in (0, 100, 197):  # too many pages for dots: the rail and its thumb, which is on the rail at both ends
        page, marks = page_marks(203, at, 9, 118)
        assert [kind for kind, _, _ in marks] == ["rail", "thumb"] and 0 <= marks[1][1] and marks[1][1] + marks[1][2] <= 118 and marks[1][2] == round(118 * 0.1)
    assert page_marks(203, 0, 9, 118)[1][1][1] == 0 and sum(page_marks(203, 197, 9, 118)[1][1][1:]) == 118

    def taps(*events):  # the things tapped by a run of (what happens, the thing the pointer is on)
        armed, out = None, []
        for what, on in events:
            armed, tapped = touch(armed, what, on)
            out += [tapped] if tapped is not None else []
        return out

    # a tap is a press and its release on the same thing (row 0 is a thing too); a press alone is nothing
    assert taps(("press", 3), ("release", 3)) == [3] and taps(("press", 0), ("move", 0), ("release", 0)) == [0] and taps(("press", 3)) == []
    # slid off before it is let go: nothing, there or back where it was pressed
    assert taps(("press", 3), ("move", 4), ("release", 4)) == [] and taps(("press", 3), ("move", 4), ("move", 3), ("release", 3)) == [] and taps(("press", 3), ("release", 4)) == []
    # a release with no press of ours before it (the press started the app, or was a double click's second), and a press on nothing
    assert taps(("release", 3)) == [] and taps(("move", 3), ("release", 3)) == [] and taps(("press", None), ("move", 3), ("release", 3)) == [] and taps(("press", None), ("release", None)) == []
    assert taps(("press", "+"), ("release", "+"), ("press", "+"), ("move", "-"), ("release", "-")) == ["+"]

    for W, H in ((125, 118), (135, 146), (135, 97)):  # the mac skin's window, the light skin's, and the light skin's with the keyboard up
        for known in (True, False):
            at = editor(W, H, known)
            assert ("slide" in at) == ("cancel" in at) == known and at["value"][3] >= 21, (W, H, at)  # (21: the 17-pixel face's height)
            assert all(x >= 0 and y >= 0 and x + w <= W and y + h <= H for x, y, w, h in at.values()), (W, H, at)
            assert all(h >= ROW >= 13 for name, (x, y, w, h) in at.items() if name != "value") and all(at[b][2] >= 40 and at[b][3] >= 16 for b in "-+"), (W, H, at)
            assert at["-"][0] + at["-"][2] <= at["+"][0] and at["-"][1] == at["+"][1]  # side by side
            down = sorted((y, y + h) for name, (x, y, w, h) in at.items() if name != "+")
            assert all(a[1] <= b[0] for a, b in zip(down, down[1:])), (W, H, down)  # none over another
    assert rail(editor(135, 146, True)["slide"]) == (7, 127) and rail(editor(125, 118, True)["slide"]) == (7, 117)
    for W, H, under in ((125, 118, 1), (135, 146, 3)):  # with help under the controls: a row of it on the mac skin, three on the light, and the value still has the 17-pixel face's 21
        at = editor(W, H, True, under)
        assert at["help"] == (0, H - under * ROW, W, under * ROW) and at["cancel"][1] + ROW == at["help"][1] and at["value"][3] >= 21 and rail(at["slide"]) == rail(editor(W, H, True)["slide"]), (W, H, at)

    # the slider's sums. Hold to click's 61 values on the light skin's 120 pixels: 2 each. Five values: 30 each. 201 values: 2 each, and 400 of sliding
    assert pace(61, 120) == 2 and pace(5, 120) == 30 and pace(201, 110) == FINEST == 2
    assert slid(0, 0, 2) == 0 and slid(0, 1, 2) == 0 and slid(0, -1, 2) == 0  # a press, and a pixel slid in landing: nothing
    assert slid(0, 2, 2) == 1 and slid(1, 3, 2) == 1 and slid(1, 1, 2) == 1 and slid(1, 4, 2) == 2 and slid(1, 0, 2) == 0  # a pixel of jitter either way flips nothing
    assert slid(0, 30, 2) == 15 and slid(0, -30, 2) == -15 and slid(0, 120, 2) == 60  # a quarter of the track is a quarter of the range, and all of it all
    assert slid(0, 27, pace(18, 110)) == 4 and slid(0, 28, pace(18, 110)) == 4  # eighteen values on the mac skin's 110: a quarter of the track is 4 of the 17 steps
    assert slid(0, 14, 30) == 0 and slid(0, 16, 30) == 1 and slid(1, 15, 30) == 1 and slid(1, 13, 30) == 0  # wide steps: at the middle between two, and a pixel more
    assert all(slid(k, dx, per) in (k, round(dx / per)) for k in range(-3, 4) for dx in range(-40, 41) for per in (2, 2.5, 6.47, 30))
    print("listapp.py: all of it passed")


if __name__ == "__main__":
    check() if "--check" in sys.argv else print(__doc__)
