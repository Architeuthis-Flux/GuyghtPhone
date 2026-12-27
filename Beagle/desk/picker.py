#!/usr/bin/env python3
"""The colour picker: one for every app (Kevin, 2026-12-13: "a general os level color picker").

It takes the whole 135 x 160 screen while a colour is chosen and gives the colour back:

    the field      every hue across; down from pale, through the pure colour in the middle, to dark.
                   A touch takes the colour where it is, and may slide: the colour follows
    the chips      two rows of colours ready made: the bright ones of the LEDs, white, the greys that
                   still show, black, and the dark ones a desktop wants
    the bottom     what the colour was and what it is now, side by side; OK; Cancel

A Python app asks with pick(), which shows the picker over the app's own window, waits, and returns
the colour (0xRRGGBB) or None for Cancel:

    import picker
    colour = picker.pick(0xFF8000, "Brush")

Any other program runs it and reads the answer:

    python3 picker.py FF8000 Brush     prints the colour chosen, as RRGGBB; nothing, and exit status 1, for Cancel

Escape, q and the desktop's corner arrow are Cancel; Return is OK. The window has _HUBBA_NO_DWELL (a
probe held still over the field clicks nothing). The screen is LEDs on a modest supply, so the field
is 80 rows and not the whole screen, and every other pixel of it is dark: all of the picker together is
about a sixth of a white screen's light (check()).

    python3 picker.py --check   the field, the chips, where a touch lands and the light, without a display
"""
import colorsys, select, struct, sys

W, H = 135, 160
TOP = 16                 # the field's first row: over it the title (and in the Light skin the desktop's arrow)
FIELD_H = 80
CHIPS = [0xFF0000, 0xFF8000, 0xFFFF00, 0x80FF00, 0x00FF00, 0x00FFFF, 0x0080FF, 0x8000FF, 0xFF00FF,
         0xFFFFFF, 0xB4B4B4, 0x808080, 0x000000, 0x336699, 0x008080, 0x662D91, 0x00A776, 0xB41E8E]  # (the last five: the desktop's own colours, settings.py)
CHIP_W, CHIP_H, CHIPS_TOP = W // 9, 13, TOP + FIELD_H + 3
BOTTOM_TOP = CHIPS_TOP + 2 * CHIP_H + 4
THIRD = W // 3
WHITE = 0xFFFFFF


def rgb(r, g, b):  # three shares of 1 as 0xRRGGBB
    return round(r * 255) << 16 | round(g * 255) << 8 | round(b * 255)


def field(u, v):
    """The colour at a place of the field, u across and v down, each 0 to 1: the hue across; down from
    pale, through the pure colour in the middle, to dark. (Paint's Colours screen has the same field.)"""
    return rgb(*colorsys.hsv_to_rgb(u % 1.0, min(1.0, 0.4 + 1.2 * v), 1.0 if v < 0.5 else 1.65 - 1.3 * v))


def at(x, y):
    """What a touch at a place of the screen is on -> ("field", colour), ("chip", colour), ("ok",),
    ("cancel",), or None: the title's row, the gaps, the two colours shown side by side."""
    if TOP <= y < TOP + FIELD_H and 0 <= x < W:
        return "field", field(x / (W - 1), (y - TOP) / (FIELD_H - 1))
    if CHIPS_TOP <= y < CHIPS_TOP + 2 * CHIP_H and 0 <= x < 9 * CHIP_W:
        return "chip", CHIPS[(y - CHIPS_TOP) // CHIP_H * 9 + x // CHIP_W]
    if BOTTOM_TOP <= y < H and x >= THIRD:
        return ("ok",) if x < 2 * THIRD else ("cancel",)
    return None


def light(c):  # what the panel makes of a colour, in thousandths of a white pixel's (the square, as sand.h reckons it: never less than the panel's gamma gives)
    r, g, b = c >> 16 & 255, c >> 8 & 255, c & 255
    return (r * r + g * g + b * b) * 1000 // (3 * 255 * 255)


def picture(was, now):
    """All of the picker but its words, as rows of colours -> [[0xRRGGBB] * W] * H: the field, the chips
    (each with a dark edge, so that two alike are two), the colour that was and the one that is now."""
    rows = [[0] * W for _ in range(H)]
    for y in range(FIELD_H):  # (every other pixel of it, in a chequer: half the light, and on LEDs a field all the same)
        rows[TOP + y] = [field(x / (W - 1), y / (FIELD_H - 1)) if (x + y) & 1 == 0 else 0 for x in range(W)]
    for n, c in enumerate(CHIPS):
        x0, y0 = n % 9 * CHIP_W, CHIPS_TOP + n // 9 * CHIP_H
        for y in range(y0 + 1, y0 + CHIP_H - 1):
            rows[y][x0 + 1:x0 + CHIP_W - 1] = [c] * (CHIP_W - 2)
        if c == 0:  # black: its edge, in grey
            for x in range(x0 + 1, x0 + CHIP_W - 1):
                rows[y0 + 1][x] = rows[y0 + CHIP_H - 2][x] = 0x808080
            for y in range(y0 + 1, y0 + CHIP_H - 1):
                rows[y][x0 + 1] = rows[y][x0 + CHIP_W - 2] = 0x808080
    for y in range(BOTTOM_TOP + 2, H - 2):
        rows[y][2:THIRD // 2] = [was] * (THIRD // 2 - 2)
        rows[y][THIRD // 2:THIRD - 2] = [now] * (THIRD - 2 - THIRD // 2)
    return rows


def check():
    assert field(0, 0.5) == 0xFF0000 and field(1 / 3, 0.5) == 0x00FF00 and field(0, 0) == rgb(1, 0.6, 0.6) and field(0, 1) == rgb(0.35, 0, 0)
    assert at(0, TOP) == ("field", field(0, 0)) and at(W - 1, TOP + FIELD_H - 1) == ("field", field(1, 1)) and at(5, TOP - 1) is None and at(5, TOP + FIELD_H) is None
    assert at(1, CHIPS_TOP) == ("chip", CHIPS[0]) and at(8 * CHIP_W + 3, CHIPS_TOP + CHIP_H) == ("chip", CHIPS[17]) and at(9 * CHIP_W, CHIPS_TOP) is None and len(CHIPS) == 18
    assert at(THIRD + 2, H - 3) == ("ok",) and at(W - 2, BOTTOM_TOP) == ("cancel",) and at(3, H - 3) is None and at(THIRD + 2, BOTTOM_TOP - 1) is None
    assert CHIP_W >= 13 and CHIP_H >= 13 and H - BOTTOM_TOP >= 24 and THIRD >= 40  # nothing to touch is small
    rows = picture(0xFF8000, 0x00FFFF)
    assert len(rows) == H and all(len(r) == W for r in rows) and rows[TOP][0] == field(0, 0) and rows[TOP][1] == 0 and rows[TOP + 1][1] == field(1 / (W - 1), 1 / (FIELD_H - 1)) and rows[H - 5][5] == 0xFF8000 and rows[H - 5][THIRD - 5] == 0x00FFFF and rows[2][2] == 0
    assert rows[CHIPS_TOP + 3][3] == CHIPS[0] and rows[CHIPS_TOP][3] == 0 and rows[CHIPS_TOP + CHIP_H + 1][3 * CHIP_W + 1] == 0x808080  # a chip in its edge; black's edge
    lit = sum(light(c) for row in picture(WHITE, WHITE) for c in row) // (W * H)
    assert 100 < lit < 200, lit  # about a sixth of a white screen, with both colours white
    print("picker.py: all of it passed (%d thousandths of a white screen's light at the most)" % lit)


def pick(colour=WHITE, title="Colour"):
    """The picker, over whatever shows: -> the colour chosen (0xRRGGBB), or None."""
    from Xlib import X, Xatom, display

    d = display.Display()
    screen = d.screen()
    depth = screen.root_depth
    win = screen.root.create_window(0, 0, W, H, 0, depth, X.InputOutput, X.CopyFromParent, background_pixel=0, override_redirect=True,
                                    event_mask=X.ExposureMask | X.KeyPressMask | X.ButtonPressMask | X.ButtonReleaseMask | X.Button1MotionMask)
    win.set_wm_name(title)
    win.change_property(d.intern_atom("_HUBBA_NO_DWELL"), Xatom.CARDINAL, 32, [1])
    gc = win.create_gc(foreground=WHITE, font=d.open_font("6x10"), graphics_exposures=False)
    was, now, held = colour, colour, False  # the colour it came with; the one chosen so far; a touch is down on the field

    def draw(part=None):  # all of it, or only the two colours side by side (while a touch slides over the field: that is all that changes)
        rows = picture(was, now)
        y0, y1 = (BOTTOM_TOP, H) if part else (0, H)
        for y in range(y0, y1, 40):  # (a request holds 262140 bytes at the most)
            n = min(40, y1 - y)
            win.put_image(gc, 0, y, W, n, X.ZPixmap, depth, 0, b"".join(struct.pack("<%dI" % W, *row) for row in rows[y:y + n]))
        gc.change(foreground=WHITE)
        for x, words in ((THIRD, "OK"), (2 * THIRD, "Cancel")):
            win.rectangle(gc, x + 2, BOTTOM_TOP + 2, THIRD - 5, H - BOTTOM_TOP - 5)
            win.draw_text(gc, x + (THIRD - 6 * len(words)) // 2, BOTTOM_TOP + (H - BOTTOM_TOP) // 2 + 4, words.encode())
        if not part:
            win.draw_text(gc, 18, 11, title[:18].encode("latin-1", "replace"))

    win.map()
    win.configure(stack_mode=X.Above)
    win.set_input_focus(X.RevertToPointerRoot, X.CurrentTime)
    try:
        while True:
            d.flush()
            select.select([d], [], [], 1.0)
            while d.pending_events():
                e = d.next_event()
                if e.type == X.Expose and e.count == 0:
                    win.set_input_focus(X.RevertToPointerRoot, X.CurrentTime)
                    draw()
                elif e.type == X.KeyPress:
                    key = d.keycode_to_keysym(e.detail, 0)
                    if key in (0xFF1B, ord("q")):
                        return None
                    if key in (0xFF0D, 0xFF8D):
                        return now
                elif e.type in (X.ButtonPress, X.MotionNotify, X.ButtonRelease) and (e.type == X.MotionNotify or e.detail == 1):
                    on = at(e.event_x, e.event_y)
                    if e.type == X.ButtonRelease:
                        held = False
                    elif on and on[0] == "field" and (held or e.type == X.ButtonPress):
                        held = True
                        if on[1] != now:
                            now = on[1]
                            draw("now")
                    elif e.type == X.ButtonPress and on:
                        if on[0] == "chip":
                            now = on[1]
                            draw("now")
                        else:
                            return now if on[0] == "ok" else None
    finally:
        win.destroy()
        d.close()


if __name__ == "__main__":
    if "--check" in sys.argv:
        check()
    else:
        words = [a for a in sys.argv[1:] if not a.startswith("-")]
        try:
            chosen = pick(int(words[0], 16) if words else WHITE, words[1] if len(words) > 1 else "Colour")
        except ValueError:
            sys.exit("picker.py: a colour is six hex digits, as FF8000")
        if chosen is None:
            sys.exit(1)
        print("%06X" % chosen)
