#!/usr/bin/env python3
"""Glow: nothing on the screen but the probe's own light. A black screen to play the wand over (Kevin,
2026-12-13: "an app that's just nothing displayed where you can just play with the probe").

What there is to touch hides. Bring the pointer into a corner of the screen and a mark shows in that
corner; a touch on it, once it has shown for a moment, is taken. The two corners at the left show an X:
the way out. The two at the right show three sliders: the light's own settings (Settings' LEDs page,
alone and over this), and its way back is to here, so a lever can be moved and tried and moved again
(Kevin, 2026-12-13: "have 2 of the corners in glow bring you to the led settings directly and exit back
into them"). Anywhere else a touch does nothing, and nothing but the probe's light is ever drawn. The
desktop's own arrow is not there over this app (the window's _HUBBA_NO_ARROW: deskd.py). Escape and q
leave too (the Back button); OK, Next, A and B open the light's settings, as the right-hand corners do.

It can be the dream (Settings, Desktop, Dream: glow). The desktop then does not end it when someone
comes, as it ends any other app that is dreamt: it is for the one who comes, until the X is found
(deskd.py: STAYS). There is only ever one of it (a lock in the run folder), so a dream of it over one
that is open is nothing.

    python3 glow.py           DISPLAY, and HUBBA_RUN for its lock
    python3 glow.py --check   the corners, what each does, the mark's place and when a touch counts, without a display
"""
import fcntl, os, select, sys, time

W, H = 135, 160
RUN = os.environ.get("HUBBA_RUN", "/run/hubba")
REACH = 22     # pixels from both of a corner's edges within which the pointer is "in" it: its mark shows, and a touch there is on it
BOX = 15       # the mark's box in its corner
SHOWN_S = 0.3  # the mark has to have shown this long before a touch on it counts: a touch that lands in a corner in play does nothing
DOES = ("leave", "leds", "leave", "leds")  # a touch on each corner's mark (corner_of's numbers): the left ones leave, the right ones open the light's settings
INK = 0xB4B4B4


def corner_of(x, y):
    """-> the corner the pointer is in: 0 top left, 1 top right, 2 bottom left, 3 bottom right; None for none."""
    left, right, top, bottom = x < REACH, x >= W - REACH, y < REACH, y >= H - REACH
    return (0 if left else 1) + (0 if top else 2) if (left or right) and (top or bottom) else None


def box_of(corner):  # -> the top left of the mark's box in that corner
    return (W - BOX) * (corner & 1), (H - BOX) * (corner >> 1)


def counts(corner, shown_since, now):  # a touch with the pointer there: is it on a mark that has shown long enough
    return corner is not None and shown_since is not None and now - shown_since >= SHOWN_S


def mark(corner):
    """-> (the lines, the boxes) of a corner's mark, on the screen: an X, or three sliders with their knobs."""
    x, y = box_of(corner)
    if DOES[corner] == "leave":
        return [(x + 3, y + 3, x + BOX - 4, y + BOX - 4), (x + BOX - 4, y + 3, x + 3, y + BOX - 4)], []
    return [(x + 3, y + row, x + BOX - 4, y + row) for row in (4, 7, 10)], [(x + knob, y + row - 1, 2, 3) for row, knob in ((4, 8), (7, 4), (10, 9))]


def check():
    assert corner_of(0, 0) == 0 and corner_of(W - 1, 0) == 1 and corner_of(0, H - 1) == 2 and corner_of(W - 1, H - 1) == 3
    assert corner_of(REACH - 1, REACH - 1) == 0 and corner_of(REACH, 5) is None and corner_of(5, REACH) is None and corner_of(W // 2, H // 2) is None and corner_of(W // 2, 2) is None
    assert [box_of(c) for c in range(4)] == [(0, 0), (W - BOX, 0), (0, H - BOX), (W - BOX, H - BOX)] and BOX < REACH
    assert not counts(None, None, 5.0) and not counts(1, None, 5.0) and not counts(1, 4.9, 5.0) and counts(1, 4.6, 5.0) and not counts(None, 1.0, 5.0)
    # a way out and a way to the light's settings on each side of the panel's height, and every mark inside its own box
    assert sorted(DOES[:2]) == sorted(DOES[2:]) == ["leave", "leds"]
    for corner in range(4):
        (x, y), (lines, boxes) = box_of(corner), mark(corner)
        assert len(lines) == (2 if DOES[corner] == "leave" else 3) and len(boxes) == (0 if DOES[corner] == "leave" else 3)
        assert all(x <= a < x + BOX and y <= b < y + BOX for x0, y0, x1, y1 in lines for a, b in ((x0, y0), (x1, y1)))
        assert all(x <= x0 and x0 + w <= x + BOX and y <= y0 and y0 + h <= y + BOX for x0, y0, w, h in boxes)
    print("glow.py: all of it passed")


def main():
    from Xlib import X, display

    lock = open(os.path.join(RUN if os.access(RUN, os.W_OK) else "/tmp", "glow.lock"), "w")
    try:
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except OSError:
        return  # one is there already
    d = display.Display()
    screen = d.screen()
    win = screen.root.create_window(0, 0, W, H, 0, screen.root_depth, X.InputOutput, X.CopyFromParent, background_pixel=0, override_redirect=True,
                                    event_mask=X.ExposureMask | X.ButtonPressMask | X.KeyPressMask | X.PointerMotionMask)
    win.set_wm_name("Glow")
    for name in ("_HUBBA_NO_DWELL", "_HUBBA_NO_ARROW"):  # a probe held still clicks nothing; the desktop's arrow is not shown over it
        win.change_property(d.intern_atom(name), d.intern_atom("CARDINAL"), 32, [1])
    nothing = win.create_pixmap(1, 1, 1)  # no arrow of the pointer's either: the light is the pointer
    nothing.fill_rectangle(nothing.create_gc(foreground=0), 0, 0, 1, 1)
    win.change_attributes(cursor=nothing.create_cursor(nothing, (0, 0, 0), (0, 0, 0), 0, 0))
    win.map()
    win.set_input_focus(X.RevertToPointerRoot, X.CurrentTime)
    gc = win.create_gc(foreground=INK)
    corner, since, page = None, None, 0  # the corner whose mark shows, and since when; the settings' page that is open over this (its process; 0: none)

    def draw():
        win.clear_area()
        if corner is not None:
            lines, boxes = mark(corner)
            win.poly_segment(gc, lines)
            if boxes:
                win.poly_fill_rectangle(gc, boxes)

    while True:
        d.flush()
        select.select([d.fileno()], [], [], 0.2 if page else 5)
        if page and os.waitpid(page, os.WNOHANG)[0]:  # the settings' page has gone: this again, with no mark
            page, corner, since = 0, None, None
            if os.environ.get("DESK_SKIN") != "light":  # (the Mac skin's menu bar came up with the page, and stayed: dream.py)
                win.configure(stack_mode=X.Above)
                win.set_input_focus(X.RevertToPointerRoot, X.CurrentTime)
            draw()
        while d.pending_events():
            e = d.next_event()
            if e.type == X.KeyPress and d.keycode_to_keysym(e.detail, 0) in (0xFF1B, ord("q")):
                return
            if e.type == X.KeyPress and d.keycode_to_keysym(e.detail, 0) in (0xFF0D, 0xFFC0, 0xFF09, 0xFFBE, 0xFFBF) and not page:  # OK, Next, A, B: the light's settings, as the right-hand corners
                import probe
                page = probe.settings_page("LEDs", (d.fileno(), lock.fileno()))
                corner, since = None, None
                draw()
                continue
            if e.type in (X.MotionNotify, X.ButtonPress) and not page:  # (with the page open, what of this shows beside it is not to be touched)
                at = corner_of(e.event_x, e.event_y)
                if e.type == X.ButtonPress and e.detail == 1 and at == corner and counts(corner, since, time.monotonic()):
                    if DOES[corner] == "leave":
                        return
                    import probe
                    page = probe.settings_page("LEDs", (d.fileno(), lock.fileno()))
                    corner, since = None, None
                    draw()
                    continue
                if at != corner:
                    corner, since = at, None if at is None else time.monotonic()
                    draw()
            elif e.type == X.Expose and e.count == 0:
                draw()


if __name__ == "__main__":
    if "--check" in sys.argv:
        check()
    else:
        try:
            main()
        except Exception as gone_away:  # the X server stopped under it: that is the end, and nothing to say
            if type(gone_away).__name__ != "ConnectionClosedError":
                raise
