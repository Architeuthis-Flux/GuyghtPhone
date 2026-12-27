#!/usr/bin/env python3
"""Buttons: a test page for every control (Kevin, 2026-12-19: "make a button test page").

Press, turn or roll a thing and its row lights. What shows is what Hubba itself reads on each pin, from its table
`controls` in its run folder (../toy.h writes it four times a second, a row a control: name, pins, what the line
reads, a count), so a joint can be tried here whether or not the desktop does anything with the key:

    OK  Back  Next     the box is filled while the line reads closed. Their presses are counted together.
    A  B               filled while held; its own count of presses. "=ball down" in red in place of the count: the
                       button's line does what that line of the ball does, so the two are one wire somewhere, and
                       Hubba takes no press from it (../toy.h)
    Drum A, B          its two outer legs, each filled while it is joined to another leg: B alone, A alone, the two
                       together (A to B), a detent each, and round again (../toy.h); and the clicks counted
    Ball up, down, left, right           the steps that way: the row lights as the ball rolls (a line's level says nothing: it rests either way)
    Ball press         filled while pressed; its presses
    Clicker            the clicks played
    Tilt               the motion sensor: its chip, or "none"; "WRONG" when Hubba says its readings make no sense

A row flashes white for half a second when its count goes up, so a press shorter than the table's quarter second
shows too. A key that reaches this window (Return, Escape, F3, F1, F2, the wheel) flashes its row at once.

Nothing here leaves the page, since Back is one of the things tried: hold Back (the desktop's "home"), hold A and B
together, tap the desktop's line at the top, or type q.

    python3 buttons.py           DISPLAY; HUBBA_RUN for the table; -geometry WxH+X+Y as any X program
    python3 buttons.py --check   the table's reading, without a display
"""
import os, re, select, sys, time

RUN = os.environ.get("HUBBA_RUN", "/run/hubba")
RAINBOW = [0xED1C24, 0xEC008C, 0x92278F, 0x2E5BFF, 0x00AEEF, 0x00A651, 0x8DC63F, 0xFFF200, 0xF7941D, 0xF15A22]  # deskd.py's
FLASH_S = 0.5
# the page's rows: (what it says, the table's row, which word of that row's reading it shows (the drum's two rows: its leg A, its leg B))
ROWS = [("OK", "OK", 0), ("Back", "Back", 0), ("Next", "Next", 0), ("A", "A", 0), ("B", "B", 0), ("Drum A", "drum", 0), ("Drum B", "drum", 1),
        ("Ball up", "ball up", 0), ("Ball down", "ball down", 0), ("Ball left", "ball left", 0), ("Ball right", "ball right", 0), ("Ball press", "ball push", 0)]
DOWN = {"closed", "low", "in"}  # a line's reading that fills its box


def read_controls(text):
    """The table's text -> {row's name: (the words its line reads, its count or None)}. A row cut short is passed over."""
    out = {}
    for line in text.splitlines():
        cells = line.split("\t")
        if len(cells) >= 3 and cells[0]:
            count = re.match(r"\d+", cells[3]) if len(cells) > 3 else None
            out[cells[0]] = (cells[2].split(), int(count.group()) if count else None)
    return out


def tilt_word(reads):
    """The tilt row's reading in a few letters: its chip, "none", and WRONG when Hubba says so."""
    words = " ".join(reads)
    if "no chip" in words or not words:
        return "none"
    return words.split(" at ")[0] + (" WRONG" if "READS WRONG" in words else " ok")


def copied(reads):
    """The ball's line a button's line copies ("copies ball down" -> "ball down"), or None for a button on a wire of its own."""
    return " ".join(reads[1:]) if reads[:1] == ["copies"] and len(reads) > 1 else None


def gone_up(before, now):
    """The rows whose count is higher than it was (a count gone down is Hubba begun again: nothing)."""
    return {name for name, (_, count) in now.items() if count is not None and name in before and before[name][1] is not None and count > before[name][1]}


BUTTONS = ("OK", "Back", "Next", "A", "B", "ball push")


def any_held(c):
    """Whether one of the buttons reads as held in Hubba's table (read_controls). One whose line copies the ball's
    reads "copies ...": nobody's press."""
    return any(c.get(name, ([], None))[0] == ["closed"] for name in BUTTONS)


def held_long(since, now, down, after=5.0):
    """A hold's clock, a look at a time, for deskd.py (any button held five seconds sets the panel up again) ->
    (the `since` to keep, whether this is the look at which the hold has lasted `after` seconds: once a hold).
    since: None with nothing held, the time the hold began, False once it has been answered."""
    if not down:
        return None, False
    if since is None:
        return now, False
    if since is not False and now - since >= after:
        return False, True
    return since, False


def check():
    table = ("drum\tP1.34 P1.35\tA C\t4 clicks\nOK\tP2.10\tclosed\t\nBack\tP2.19\topen\t\nNext\tP1.08\topen\t\n(those three)\t\t\t3 presses\n"
             "clicker\tP2.30\tout\t306 clicks\nA\tP2.29\topen\t281 presses\nB\tP2.01\topen\t0 presses\nball up\tP2.03\thigh\t0 steps\n"
             "tilt\tP2.09 P2.11\tMPU-6500 at 0x68: down is +0.22 +1.96 +0.69 g (READS WRONG: its 3.3 V and ground?)\t0 shakes\nhalf a ro")
    c = read_controls(table)
    assert c["drum"] == (["A", "C"], 4) and c["OK"] == (["closed"], None) and c["(those three)"] == ([], 3) and c["A"][1] == 281 and "half a ro" not in c
    assert tilt_word(c["tilt"][0]) == "MPU-6500 WRONG" and tilt_word("no chip answers".split()) == "none" and tilt_word("MPU-9250 at 0x68: down is 0 0 -1 g".split()) == "MPU-9250 ok"
    later = read_controls(table.replace("281 presses", "282 presses").replace("306 clicks", "5 clicks"))
    assert gone_up(c, later) == {"A"} and gone_up(c, c) == set() and gone_up({}, c) == set()  # A pressed; the clicker's count gone down is not a click
    assert copied(read_controls("A\tP2.29\tcopies ball down\t271 presses\n")["A"][0]) == "ball down" and copied(c["A"][0]) is None and copied([]) is None
    assert any_held(c) and not any_held(read_controls("A\tP2.29\tcopies ball down\t271 presses\nOK\tP2.10\topen\t\n")) and not any_held({})  # (the table above has OK closed)
    since, looks = None, []
    for now, down in ((0.0, True), (4.9, True), (5.0, True), (9.0, True), (9.1, False), (9.2, True), (14.3, True)):
        since, long = held_long(since, now, down)
        looks.append(long)
    assert looks == [False, False, True, False, False, False, True]  # once a hold, at five seconds; let go and held again: once more
    assert read_controls("") == {} and all(row in c or row in ("ball down", "ball left", "ball right", "ball push") for _, row, _ in ROWS)
    print("buttons.py: all of it passed")


def main():
    from Xlib import X, XK, Xutil, display
    W, H, x, y = 125, 130, 2, 22
    m = re.search(r"-geometry[ =](\d+)x(\d+)(?:\+(-?\d+)\+(-?\d+))?", " ".join(sys.argv[1:]))
    if m:
        W, H, x, y = (int(v) if v else was for v, was in zip(m.groups(), (W, H, x, y)))
    d = display.Display()
    screen = d.screen()
    win = screen.root.create_window(x, y, W, H, 0, screen.root_depth, X.InputOutput, X.CopyFromParent, background_pixel=0,
                                    event_mask=X.ExposureMask | X.StructureNotifyMask | X.KeyPressMask | X.ButtonPressMask)
    win.set_wm_name("Buttons")
    win.set_wm_class("buttons", "Buttons")
    win.set_wm_normal_hints(flags=Xutil.USPosition | Xutil.USSize)
    delete = d.intern_atom("WM_DELETE_WINDOW")
    win.set_wm_protocols([delete])
    face = lambda *names: d.open_font(next(n for n in names if d.list_fonts(n, 1)))
    small = face("5x7", "fixed")
    gc = win.create_gc(foreground=0xFFFFFF, background=0, font=small, graphics_exposures=False)
    win.change_property(d.intern_atom("_HUBBA_OWN_AB"), d.intern_atom("CARDINAL"), 32, [1])  # (deskd.py: A and B as F1 and F2 here, not as OK's key and Back's: each of the five lights its own row)
    win.map()
    pix = [win.create_pixmap(W, H, screen.root_depth)]
    was, lit = {}, {}  # the table as last read; when each row was last lit by a count or a key
    KEYS = {XK.XK_Return: "OK", XK.XK_Escape: "Back", XK.XK_F3: "Next", XK.XK_F1: "A", XK.XK_F2: "B"}

    def text(colour, at_x, at_y, words):
        gc.change(foreground=colour)
        pix[0].draw_text(gc, int(at_x), int(at_y), words.encode("latin-1", "replace"))

    def box(colour, at_x, at_y, w, h, full=True):
        gc.change(foreground=colour)
        (pix[0].fill_rectangle if full else pix[0].rectangle)(gc, int(at_x), int(at_y), w if full else w - 1, h if full else h - 1)

    def show(c, now):
        box(0, 0, 0, W, H)
        text(0xFFFFFF, 3, 8, "BUTTON TEST")
        pitch = max(8, min(10, (H - 30) // (len(ROWS) + 2)))
        for i, (words, row, which) in enumerate(ROWS):
            at_y = 12 + i * pitch
            reads, count = c.get(row, ([], None))
            down = len(reads) > which and reads[which] in DOWN and not (row.startswith("ball ") and row != "ball push")  # (a ball's line rests high or low: only its steps mean anything)
            if row == "drum" and not {"high", "low"} & set(reads):  # its reading is the two legs that are joined, "B C", "A C", "A B", or "-": this row's leg is one of them (the two lines' levels, as it was, if Hubba had to read it as an encoder: ../toy.h, drum_try)
                down = "AB"[which] in reads
            flash = now - lit.get(row, -9.0) < FLASH_S
            colour = 0xFFFFFF if flash else RAINBOW[i % len(RAINBOW)] if down else 0x777777
            text(colour if (down or flash) else 0xFFFFFF, 3, at_y + 7, words)
            box(colour, 58, at_y, 9, 7, full=down or flash)
            if copied(reads):
                text(0xFF3333, 70, at_y + 7, "=" + copied(reads))
            elif count is not None and not (row == "drum" and which == 1):
                text(0xFFFFFF, 72, at_y + 7, str(count))
            elif row == "Next" and "(those three)" in c:
                text(0xFFFFFF if now - lit.get("(those three)", -9.0) < FLASH_S else 0x777777, 72, at_y + 7, "%s, these 3" % c["(those three)"][1])
            if row not in c:
                text(RAINBOW[0], 72, at_y + 7, "no row")
        at_y = 12 + len(ROWS) * pitch + 7
        if "clicker" in c:
            text(0xFFFFFF if now - lit.get("clicker", -9.0) < FLASH_S else 0x777777, 3, at_y, "Clicker %s" % c["clicker"][1])
        tilt = tilt_word(c["tilt"][0]) if "tilt" in c else "no row"
        text(RAINBOW[0] if "WRONG" in tilt else 0x777777, 3, at_y + pitch, "Tilt " + tilt)
        if not c:
            text(RAINBOW[0], 3, H - 12, "no table from Hubba")
        text(0x777777, 3, H - 2, "leave: hold Back or A+B")
        win.copy_area(gc, pix[0], 0, 0, W, H, 0, 0)

    while True:
        now = time.monotonic()
        try:
            with open(RUN + "/controls") as f:
                c = read_controls(f.read())
        except OSError:
            c = {}
        ups = gone_up(was, c)
        for row in ups:
            lit[row] = now
        if "(those three)" in ups:  # OK, Back and Next are counted together: the one that read closed is the one (a key lights its row too)
            for row in ("OK", "Back", "Next"):
                if "closed" in was.get(row, ([], None))[0] + c.get(row, ([], None))[0]:
                    lit[row] = now
        was = c or was
        show(c, now)
        d.flush()
        select.select([d.fileno()], [], [], 0.08)
        while d.pending_events():
            e = d.next_event()
            if e.type == X.ClientMessage and e.data[1][0] == delete:
                return
            if e.type == X.ConfigureNotify and (e.width, e.height) != (W, H):
                W, H = e.width, e.height
                pix[0] = win.create_pixmap(W, H, screen.root_depth)
            elif e.type == X.ButtonPress and e.detail in (4, 5):
                lit["drum"] = time.monotonic()
            elif e.type == X.KeyPress:
                key = d.keycode_to_keysym(e.detail, 0)
                if key == ord("q"):
                    return
                if key in KEYS:
                    lit[KEYS[key]] = time.monotonic()


if __name__ == "__main__":
    if "--check" in sys.argv:
        check()
    else:
        try:
            main()
        except Exception as gone_away:  # the X server stopped under it: that is the end, and nothing to say
            if type(gone_away).__name__ != "ConnectionClosedError":
                raise
