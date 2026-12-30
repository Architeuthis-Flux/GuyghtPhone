#!/usr/bin/env python3
"""The panel as a window on a PC's own screen, for want of the LEDs and the wand (tablet.sh starts it; Kevin,
2026-12-21: "use the installed display as the led panel and the touch panel as the probe for now").

It shows what Hubba has in its framebuffer, asked for through Hubba's port with the byte tools/grab.py and
tools/desk.py use: so Hubba's patterns, its menu and the probe's light show as well as the desktop.

A finger on the picture is THE PROBE, not a mouse (Kevin, the same evening: "instead of the finger being the mouse
make it the probe with all the sparkly stuff"). Hubba on a PC has its sixteen sensors made of software, and a magnet
can be put over them through the file `pretend` (../fit.cpp): this writes the place under the finger there, turned
back through the fit's own map and plane, so the fit, the tap by height, the pointer and the probe's light are all
Hubba's and the desktop's own, as with the wand. Hubba has to run with `--fit tmag` (tablet.sh does).
HEIGHT: tablet_touch.py reads the touch chip itself and says where a finger is while it is still OVER the glass and
how high (Kevin: "we should try to get hover readings from the capacitive panel"). It is root's (the chip's bus), so
it is started through `sudo -n`. It only reads: THE TOUCH ITSELF IS X's, from the kernel's driver, as on any PC (a
press is the pointer's button), and what the reader says counts only while that button is up. A finger hovering over
this window takes the screen's pointer along (XTEST), so X can say whether the window is in view there.
Without the reader (no root without a password, or another PC: it is only ever started where that tablet's touch chip
is, main() below) a finger on the glass is the wand on the glass and that is all. A mouse hovers either way: moved with no button it is the wand held
25 mm over the glass, and its button is the touch. Its wheel is the drum, and keys typed at the window are the
desktop's keys ("b N 1|0", "k 0xKEYSYM 1|0" to the input program's socket, as tools/desk.py's events: desk/deskd.py).
THE PHONE'S OWN BUTTONS (Kevin, the same evening: "add the physical buttons on the guyght phone with keyboard keys
and a little visual window with tappable buttons"): a second small window, "guyghtOS buttons", with Back, OK, Next,
A, B and the drum's two ways, each with its key written on it (BUTTONS below). A tap there or that key does what the
real button does: the same lines Hubba sends the desktop for it, the holds too (pressed(), held_on()).

  python3 tablet_view.py          the window (HUBBA_RUN: Hubba's folder; VIEW_DISPLAY: the screen it opens on)
  python3 tablet_view.py --check  its sums against tools/desk.py's, no window

Why not tools/desk.py's page: that is a browser, a PNG for every picture and twenty of them a second at the most; this
is one small window, five screen pixels to an LED.
"""
import os
import re
import select
import socket
import subprocess
import sys
import time
import tty

W, H = 160, 135  # the panel, as the patterns see it (tools/desk.py)
SW, SH = H, W  # the screen: the panel on its side
RUN = os.environ.get("HUBBA_RUN", "/run/hubba")
PICTURES = 30  # looks at Hubba's picture a second, at the most
# ...AND ONLY WHEN THERE IS A NEW ONE: Hubba's picture comes through its port, 65 kB through a pseudo-terminal each
# time, which is work for this, for Hubba and for the kernel (on the tablet, 2026-12-22: the three at a core and a
# half between them with nothing on the screen moving, and Kevin: "we need to reduce the load so it can run
# faster"). Hubba writes the time into its file `shown` whenever a new picture of the desktop is up (desk.h): the
# picture is asked for when that has changed, for LIVELY_S after any picture that differed from the last (what
# Hubba shows of its own, its start and its patterns, has no such word), and every IDLE_S whatever.
LIVELY_S, IDLE_S = 1.0, 0.5
# A finger that lifts is gone at once, and a magnet that vanishes off the glass is held where it was for the tracker's
# `far_hold` (half a second: the button came up 0.77 s after the finger, measured). A wand leaves upward first. So a
# lifted finger is the probe held over that place for this long, which lets the button go at once, and then away.
LIFT_S = 0.15
# A TAP IS KEPT ON THE GLASS THIS LONG AT THE LEAST. A fingertip's tap is 0.02 to 0.13 s on a touch screen, and the
# desktop's button goes down 0.05 to 0.23 s after the touch begins (Hubba's fit and desk/probe.py steady the magnet
# first: a wand is pushed down for longer than that). Measured on the tablet, 2026-12-22, Kevin's own taps: 14 of 46
# pressed nothing.
TAP_S = 0.25


def turned(fb, top="left", light=1.0):
    """Hubba's framebuffer (W x H, RGB) -> a PIL picture the way up the desktop is: tools/desk.py's grab().
    light: how many times the screen's white the probe's light may be (the setting glow_boost, as far as the chips'
    range lets it: Hubba hands the desktop over that much darker, which LEDs take in their stride and an LCD cannot).
    So the screen's white is brought back up, and what is over it bends toward full: a light 8 leaves the desktop's
    white at half and the probe's light at the top, its colours kept. (desk.py brightens each picture by its own
    brightest value instead: with the light coming and going, the desktop under it would pump.)"""
    from PIL import Image

    img = Image.frombytes("RGB", (W, H), fb).transpose(Image.ROTATE_270 if top == "left" else Image.ROTATE_90)
    return img if light <= 1 else img.point([round(255 * light * v / (255 + (light - 1) * v)) for v in range(256)] * 3)


def light_now():
    """How many times the screen's white the probe's light may be just now, as Hubba itself says (its status file)."""
    try:
        return max(1.0, float(re.search(r"light up to ([0-9.]+) times", open("/tmp/hubba-status").read()).group(1)))
    except (OSError, AttributeError, ValueError):
        return 1.0


# The phone's buttons: the name on the pad, the keyboard's key for it (as the pad says it, and X's number for it), and
# what it sends the desktop's input socket: what Hubba sends for the real one (../toy.h; a hold is ../../src/controls.h's
# 700 ms). "tap": the line when it is let go, unless it was held: then the hold's line at 700 ms and nothing after.
# "held": down and up as they happen (A and B: a game holds them). "click": at once, a click of the drum.
BUTTONS = [
    ("Back", "Esc", 0xFF1B, "tap", "k Escape 1;k Escape 0", "home"),
    ("OK", "Enter", 0xFF0D, "tap", "k Return 1;k Return 0", "kbd"),
    ("Next", "F3", 0xFFC0, "tap", "k F3 1;k F3 0", ""),
    ("A", "F1", 0xFFBE, "held", "k F1 %d", ""),
    ("Drum ^", "PgUp", 0xFF55, "click", "b 4 1;b 4 0", ""),
    ("Drum v", "PgDn", 0xFF56, "click", "b 5 1;b 5 0", ""),
    ("Drum push", "End", 0xFF57, "held", "k KP_Enter %d", ""),  # (the drum's own push, 2026-12-25: down while held, as A, and the key KP_Enter: toy.h)
    ("B", "F2", 0xFFBF, "held", "k F2 %d", ""),
]
HOLD_S, BOTH_S = 0.7, 5.0  # a hold; A and B together for the first screen (../toy.h: BOTH_LOOKS)
PAD = (372, 176)  # the buttons' window: Back OK Next over A, the drum's three, B
# (the second row's are as wide as their words: until 2026-12-30 all five were 68, and "Drum push", 90 pixels of letters, ran on over "Drum v")
CELLS = {"Back": (8, 8, 116, 76), "OK": (128, 8, 116, 76), "Next": (248, 8, 116, 76), "A": (8, 92, 46, 76), "Drum ^": (58, 92, 72, 76), "Drum push": (134, 92, 104, 76), "Drum v": (242, 92, 72, 76), "B": (318, 92, 46, 76)}
LETTER, INSET = 10, 10  # the pad's font is 10x20, and a cell's words begin this far in from its left edge


def pressed(down_since, name, down, now):
    """A button goes down or up (its key, or a tap on the pad) -> the lines for the desktop, "" for none.
    down_since: {name: [when it went down, its hold has been said]}, kept here."""
    kind, line = next((b[3], b[4]) for b in BUTTONS if b[0] == name)
    if down == (name in down_since):
        return ""  # (a key that repeats, a release of what never went down)
    was = down_since.pop(name, None) if not down else down_since.setdefault(name, [now, False])
    if kind == "held":
        return line % down
    if kind == "click":
        return line if down else ""
    return line if not down and not was[1] else ""


def held_on(down_since, now):
    """What has been held long enough since the last look -> its lines: Back and OK after HOLD_S, A and B together
    after BOTH_S (Hubba also sets the panel up again then: there is none here)."""
    lines = []
    for name, since in down_since.items():
        hold = next(b[5] for b in BUTTONS if b[0] == name)
        if hold and not since[1] and now - since[0] >= HOLD_S:
            since[1] = True
            lines.append(hold)
    both = [down_since.get("A"), down_since.get("B")]
    if all(both) and not both[1][1] and now - max(both[0][0], both[1][0]) >= BOTH_S:
        both[1][1] = True
        lines.append("main")
    return ";".join(lines)


def height(pressed, over=25.0):
    """How high over the glass the made-up magnet is, mm. On the glass is under desk/probe.py's TOUCH_MM (2); `over`
    is where tablet_touch.py has a hovering finger, and a mouse's 25."""
    return 1.0 if pressed else over


def finger(line, wide, high):
    """One line of tablet_touch.py -> where the finger is on a screen that size: (x, y, mm over the glass, on the
    glass?), or None for `away` and for anything that is not one."""
    try:
        fx, fy, over, down = line.split()
        return round(float(fx) * (wide - 1)), round(float(fy) * (high - 1)), float(over), down == "1"
    except ValueError:
        return None


def levers():
    """The fit's map, plane and strength, as the desktop handed them to Hubba (the file `fit`: desk/probe.py)."""
    found = {"map": [0, -0.8, 67, 0.8, 0, 79.5], "plane": [10, 0, 0], "strength": [0]}
    try:
        for line in open(RUN + "/fit"):
            name, _, value = line.partition("=")
            try:
                numbers = [float(v) for v in value.split()]
            except ValueError:
                continue
            if name in found and len(numbers) == len(found[name]):
                found[name] = numbers
    except OSError:
        pass
    return found["map"], found["plane"], found["strength"][0]


def magnet(px, py, high, place, glass, strength):
    """A place on the picture (pixels) and a height over the glass (mm) -> the line for `pretend`: where a magnet has
    to be, in the fit's frame, for the fit's map (pixel x = A x + B y + C, pixel y = D x + E y + F) and plane (the
    glass at z = Z0 + ZX x + ZY y) to put it there. Straight up, and as strong as the fit is told the probe is."""
    a, b, c, d, e, f = place
    x, y = (e * (px - c) - b * (py - f)) / (a * e - b * d), (a * (py - f) - d * (px - c)) / (a * e - b * d)
    return "%.2f %.2f %.2f 0 0 %g\n" % (x, y, glass[0] + glass[1] * x + glass[2] * y + high, strength or 9460)


def spot(x, y, ox, oy, scale):
    """A place in the window -> the screen's pixel under it, held to the screen."""
    return max(0, min(SW - 1, (x - ox) // scale)), max(0, min(SH - 1, (y - oy) // scale))


def grab(fd, wait=1.0):
    """Hubba's framebuffer through its port, or None: the byte 0x04, answered with "HFB" and W * H * 3 bytes."""
    while select.select([fd], [], [], 0)[0]:  # whatever else was on its way (the menu's page)
        if not os.read(fd, 65536):
            return None
    os.write(fd, b"\x04")
    got, until = b"", time.monotonic() + wait
    while True:
        at = got.find(b"HFB")
        if at >= 0 and len(got) - at - 3 >= W * H * 3:
            return got[at + 3 : at + 3 + W * H * 3]
        if not select.select([fd], [], [], max(0.0, until - time.monotonic()))[0]:
            return None
        more = os.read(fd, 65536)
        if not more:
            return None
        got += more


def port():
    """Hubba's port, opened raw, or None: tablet.sh keeps what Hubba says in hubba.log, and its first line names it."""
    try:
        fd = os.open(re.search(r"The menu and the tools are on (\S+)", open(RUN + "/hubba.log").read()).group(1), os.O_RDWR | os.O_NOCTTY)
    except (OSError, AttributeError):
        return None
    tty.setraw(fd)  # (a pseudo-terminal echoes and turns line ends until told not to)
    return fd


def check():
    import random

    fb = bytearray(random.randrange(256) for _ in range(W * H * 3))
    fb[0] = 255  # (so nothing is brightened)
    for top in ("left", "right"):
        img = turned(bytes(fb), top)
        assert img.size == (SW, SH)
        for sx, sy in ((0, 0), (SW - 1, 0), (0, SH - 1), (SW - 1, SH - 1), (40, 99)):
            at = ((SW - 1 - sx) * W + sy if top == "left" else sx * W + (SH - 1 - sy)) * 3  # tools/desk.py's grab()
            assert img.getpixel((sx, sy)) == tuple(fb[at : at + 3]), (top, sx, sy)
    assert spot(0, 0, 0, 0, 5) == (0, 0) and spot(674, 799, 0, 0, 5) == (134, 159) and spot(-9, 9999, 62, 0, 5) == (0, 159)
    place, glass = [0.1, -0.8, 60, 0.79, 0.05, 81], [9, 0.01, -0.02]  # a calibration's map and a tilted glass
    x, y, z, _, _, s = (float(v) for v in magnet(40.5, 99.5, 3, place, glass, 0).split())
    assert abs(place[0] * x + place[1] * y + place[2] - 40.5) < 0.02 and abs(place[3] * x + place[4] * y + place[5] - 99.5) < 0.02
    assert abs(z - (glass[0] + glass[1] * x + glass[2] * y) - 3) < 0.02 and s == 9460 and magnet(0, 0, 1, place, glass, 7000).split()[5] == "7000"
    assert height(True) < 2 < height(False) and height(False, 9.5) == 9.5 and height(True, 9.5) < 2
    assert finger("0.5000 1.0000 12.5 0", 800, 1280) == (400, 1279, 12.5, False) and finger("0 0 0 1", 800, 1280) == (0, 0, 0.0, True)
    held = {}
    assert pressed(held, "Back", True, 0.0) == "" and held_on(held, 0.5) == "" and pressed(held, "Back", False, 0.6) == "k Escape 1;k Escape 0" and not held  # a tap: said when let go
    assert pressed(held, "Back", True, 1.0) == pressed(held, "Back", True, 1.2) == "" and held_on(held, 1.75) == "home" and held_on(held, 3) == "" and pressed(held, "Back", False, 4) == ""  # a hold: said once, and no tap after
    assert pressed(held, "OK", True, 5) == "" and held_on(held, 6) == "kbd" and pressed(held, "OK", False, 6.1) == "" and pressed(held, "OK", False, 6.2) == ""
    assert pressed(held, "Next", True, 7) == "" and held_on(held, 9) == "" and pressed(held, "Next", False, 9.1) == "k F3 1;k F3 0"  # (Next has no hold: Hubba says its tap whenever it is let go)
    assert pressed(held, "Drum v", True, 10) == "b 5 1;b 5 0" and pressed(held, "Drum v", False, 10.1) == "" and pressed(held, "Drum ^", True, 10.2) == "b 4 1;b 4 0" and pressed(held, "Drum ^", False, 10.3) == ""
    assert pressed(held, "A", True, 11) == "k F1 1" and pressed(held, "A", True, 11.5) == "" and pressed(held, "B", True, 12) == "k F2 1" and held_on(held, 16.9) == "" and held_on(held, 17) == "main" and held_on(held, 18) == ""
    assert pressed(held, "A", False, 19) == "k F1 0" and pressed(held, "B", False, 19) == "k F2 0" and not held
    assert all(b[0] in CELLS and CELLS[b[0]][0] + CELLS[b[0]][2] <= PAD[0] and CELLS[b[0]][1] + CELLS[b[0]][3] <= PAD[1] for b in BUTTONS)
    assert all(INSET + LETTER * max(len(b[0]), len(b[1])) <= CELLS[b[0]][2] for b in BUTTONS)  # a cell's two words end inside it
    cells = sorted(CELLS.values(), key=lambda c: (c[1], c[0]))
    assert all(a[1] != b[1] or a[0] + a[2] <= b[0] for a, b in zip(cells, cells[1:]))  # and no cell lies over the next
    assert finger("away", 800, 1280) is None and finger("", 800, 1280) is None and finger("a b c d", 800, 1280) is None
    dim = turned(bytes([32, 255, 0]) * (W * H), light=8).getpixel((0, 0))
    assert dim == (136, 255, 0) and turned(bytes([32]) * (W * H * 3)).getpixel((0, 0)) == (32, 32, 32)  # an eighth of full is the screen's white there: up to half; full stays full
    print("ok    the picture is turned as tools/desk.py turns it, a touch lands on the pixel under it, and the made-up magnet is where the fit's own map and plane put that pixel")


def main():
    from PIL import Image, ImageChops
    from Xlib import X, Xutil, display
    from Xlib.ext import xtest

    d = display.Display(os.environ.get("VIEW_DISPLAY") or None)
    screen = d.screen()
    if screen.root_depth != 24:
        sys.exit("The screen is %d bits deep, not 24: this draws 24 only." % screen.root_depth)
    size = [SW * 5, SH * 5]
    win = screen.root.create_window(  # in the middle of the screen's width, and clear of the buttons below and of the glass's top edge (tablet_touch.py: the touch grid's outermost rows see a finger late)
        max(0, (screen.width_in_pixels - size[0]) // 2), max(0, min(200, screen.height_in_pixels - size[1] - PAD[1] - 110)), size[0], size[1], 0, screen.root_depth, X.InputOutput, X.CopyFromParent, background_pixel=screen.black_pixel,
        event_mask=X.ExposureMask | X.StructureNotifyMask | X.ButtonPressMask | X.ButtonReleaseMask | X.PointerMotionMask | X.EnterWindowMask | X.LeaveWindowMask | X.KeyPressMask | X.KeyReleaseMask,
    )
    win.set_wm_name("guyghtOS")
    win.set_wm_normal_hints(flags=Xutil.USPosition)
    delete = d.intern_atom("WM_DELETE_WINDOW")
    win.set_wm_protocols([delete])
    gc = win.create_gc()
    win.map()
    # the phone's buttons, to tap: at the foot of the screen to begin with
    pad = screen.root.create_window(
        (screen.width_in_pixels - PAD[0]) // 2, screen.height_in_pixels - PAD[1] - 80, PAD[0], PAD[1], 0, screen.root_depth, X.InputOutput, X.CopyFromParent,
        background_pixel=0x202020, event_mask=X.ExposureMask | X.ButtonPressMask | X.ButtonReleaseMask | X.KeyPressMask | X.KeyReleaseMask,
    )
    pad.set_wm_name("guyghtOS buttons")
    pad.set_wm_protocols([delete])
    pad.set_wm_normal_hints(flags=Xutil.USPosition | Xutil.PMinSize | Xutil.PMaxSize, min_width=PAD[0], min_height=PAD[1], max_width=PAD[0], max_height=PAD[1])
    pad_gc = pad.create_gc(font=d.open_font("10x20"))
    pad.map()
    keys = {d.keysym_to_keycode(b[2]): b[0] for b in BUTTONS}  # the keyboard's keys that are buttons
    held, tapped = {}, None  # pressed()'s table of the buttons that are down; the one a finger has down on the pad

    def draw_pad():
        for name, key, *_ in BUTTONS:
            x, y, w, h = CELLS[name]
            pad_gc.change(foreground=0xFFFFFF if name in held else 0x505050)
            pad.fill_rectangle(pad_gc, x, y, w, h)
            pad_gc.change(foreground=0x000000 if name in held else 0xFFFFFF, background=0xFFFFFF if name in held else 0x505050)
            pad.image_text(pad_gc, x + INSET, y + 32, name)
            pad.image_text(pad_gc, x + INSET, y + 60, key)

    def push(name, is_down):
        say(pressed(held, name, is_down, time.monotonic()))
        draw_pad()
    sock = socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM)

    def say(events):
        try:
            if events:
                sock.sendto(events.encode(), RUN + "/input")
        except OSError:
            pass  # the desktop is not there (yet, or Hubba's own patterns have the panel)

    def place():  # the picture in the window: whole LEDs, as many screen pixels to one as fit, in the middle
        scale = max(1, min(size[0] // SW, size[1] // SH))
        return scale, (size[0] - SW * scale) // 2, (size[1] - SH * scale) // 2

    def pretend(line):  # the made-up magnet for Hubba's fit ("": none). Written whole: the fit reads it a hundred times a second
        with open(RUN + "/pretend.new", "w") as f:
            f.write(line)
        os.replace(RUN + "/pretend.new", RUN + "/pretend")

    fd, tried, shown, top, again, light, looked, grabbed = None, 0.0, None, "left", True, 1.0, 0.0, 0.0
    stamped, asked, lively = None, 0.0, 0.0  # Hubba's `shown` as of the last picture asked for; when that was; every picture until then
    drawn = None  # the picture as it is in the window (one pixel an LED)
    probe = was = None  # the finger or the mouse as the probe: None (away), or the screen's pixel and whether it is on the glass
    lifted = None  # when the finger came off the glass, until LIFT_S later
    # The touch chip itself, for a finger OVER the glass (tablet_touch.py). It ends when this end of its pipe closes.
    # ONLY WHERE THAT CHIP'S DEVICE IS (the tablet's Goodix, by the name the kernel gives it): on any other PC nothing
    # is asked of sudo at all. Somebody who has just typed a password for `sudo apt install` in the same terminal has a
    # sudo that asks for none for some minutes, and a program they never heard of would run as root there.
    try:
        if not os.path.exists("/sys/bus/i2c/devices/i2c-GDIX1001:00"):
            raise OSError("no such touch chip here")
        chip = subprocess.Popen(["sudo", "-n", sys.executable, os.path.join(os.path.dirname(os.path.abspath(__file__)), "tablet_touch.py")], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL).stdout
        os.set_blocking(chip.fileno(), False)
    except OSError:
        chip = None
    said, there, over = b"", False, 25.0  # its unfinished line; a finger is there; ...this high
    on_glass = False  # X's button 1 is down: a finger on the glass (or a mouse's button)
    tap_until = 0.0  # ...and it counts as on the glass until then at the least (TAP_S)
    inside = False  # the screen's pointer is over this window and nothing is over it there (X's word: its enter and leave)
    while True:
        scale, ox, oy = place()
        word = None  # the chip's last word this time round: None (nothing new), "away", or finger()'s
        if chip:
            try:
                more = os.read(chip.fileno(), 65536)
            except BlockingIOError:
                more = None
            if more == b"":  # it has ended (no root, no such chip): the pointer alone from here on
                chip, more = None, b"away\n"
            if more:
                *lines, said = (said + more).split(b"\n")
                for i, line in enumerate(lines):
                    at = finger(line.decode("ascii", "replace"), screen.width_in_pixels, screen.height_in_pixels)
                    if at is None:
                        if there:
                            word = "away"  # (said again every second while nobody is there: only the first counts)
                        there, over = False, 25.0
                        continue
                    word, there, over = at, True, at[2]
                if there and not on_glass and time.monotonic() >= tap_until:  # the screen's pointer goes along with a finger that hovers over this window (not over the rest of the screen: the PC's desktop has no use for that; and not with one on the glass: the kernel's driver moves it then)
                    here = win.translate_coords(screen.root, word[0], word[1])
                    if 0 <= here.x < size[0] and 0 <= here.y < size[1]:
                        xtest.fake_input(d, X.MotionNotify, x=word[0], y=word[1])
                d.sync()  # (what that makes of events is in the queue below before the chip's word is taken)
        ahead = []  # an event taken out of turn (below)
        while ahead or d.pending_events():
            e = ahead.pop() if ahead else d.next_event()
            on_pad = getattr(getattr(e, "window", None), "id", None) == pad.id
            if e.type == X.ClientMessage and e.data[1][0] == delete:
                if on_pad:  # the buttons' window closed: the keys go on working
                    pad.unmap()
                    continue
                return
            if e.type in (X.KeyPress, X.KeyRelease):  # at either window
                if e.detail in keys:
                    if e.type == X.KeyRelease:  # a key held down repeats as a release and a press at the same instant: neither is one
                        d.sync()
                        if d.pending_events():
                            ahead.append(d.next_event())
                            if ahead[0].type == X.KeyPress and ahead[0].detail == e.detail and ahead[0].time == e.time:
                                ahead.clear()
                                continue
                    push(keys[e.detail], e.type == X.KeyPress)
                elif sym := d.keycode_to_keysym(e.detail, 0):
                    say("k 0x%x %d" % (sym, e.type == X.KeyPress))
            elif on_pad:
                if e.type == X.Expose:
                    draw_pad()
                elif e.type == X.ButtonPress and e.detail == 1 and tapped is None:
                    tapped = next((name for name, (x, y, w, h) in CELLS.items() if x <= e.event_x < x + w and y <= e.event_y < y + h), None)
                    if tapped:
                        push(tapped, True)
                elif e.type == X.ButtonRelease and e.detail == 1 and tapped:
                    tapped = push(tapped, False)
            elif e.type == X.ConfigureNotify and [e.width, e.height] != size:
                size[:] = [e.width, e.height]
                scale, ox, oy = place()
                win.clear_area()
                again = True
            elif e.type == X.Expose:
                again = True
            elif e.type == X.MotionNotify:
                on_glass = bool(e.state & X.Button1Mask)
                inside, probe, lifted = True, (*spot(e.event_x, e.event_y, ox, oy, scale), on_glass or time.monotonic() < tap_until), None
            elif e.type == X.ButtonPress and e.detail == 1:
                on_glass, probe, lifted, tap_until = True, (*spot(e.event_x, e.event_y, ox, oy, scale), True), None, time.monotonic() + TAP_S
            elif e.type == X.ButtonPress and e.detail in (4, 5):
                say("b %d 1;b %d 0" % (e.detail, e.detail))  # a mouse's wheel: the drum
            elif e.type == X.ButtonRelease and e.detail == 1:
                on_glass = False  # (the probe comes up below, once the tap has had its TAP_S)
            elif e.type == X.EnterNotify and e.mode == X.NotifyNormal:
                inside = True
            elif e.type == X.LeaveNotify and e.mode == X.NotifyNormal:  # (not the leave a window manager's grab of a click makes: the finger is still there)
                inside, probe, lifted = False, None, None
        if long := held_on(held, time.monotonic()):
            say(long)
        if on_glass or time.monotonic() < tap_until:
            pass  # on the glass: X has the place, and the reader's word waits
        elif probe and probe[2]:
            probe, lifted = (probe[0], probe[1], False), time.monotonic()  # up off the glass first (a mouse that then moves hovers on; a finger the reader still has over the glass, too)
        elif word == "away":
            if lifted is None:  # (a finger that has just lifted is given its LIFT_S above the glass first: the button comes up at once that way)
                probe = None
        elif word:  # the reader's word for where the finger hovers, whatever the pointer's events made of it
            at = win.translate_coords(screen.root, word[0], word[1])
            probe, lifted = ((*spot(at.x, at.y, ox, oy, scale), False) if inside and 0 <= at.x < size[0] and 0 <= at.y < size[1] else None), None  # (`inside`: not through a window that lies over this one)
        if lifted is not None and time.monotonic() - lifted >= LIFT_S:
            probe, lifted = None, None
        if (probe, over) != was:
            try:
                pretend(magnet(probe[0] + 0.5, probe[1] + 0.5, height(probe[2], over), *levers()) if probe else "")
            except OSError:
                pass  # (Hubba's folder is not there: nothing is running)
            was = (probe, over)

        now = time.monotonic()
        if now - grabbed < 1 / PICTURES:  # (the chip wakes this fifty times a second: Hubba's picture is asked for thirty)
            d.flush()
            select.select([d.fileno()] + ([chip] if chip else []), [], [], max(0.0, grabbed + 1 / PICTURES - now))
            continue
        grabbed = now
        if now - looked >= 1:  # (the status file is written once a second)
            looked, before = now, light
            light = light_now()
            again = again or light != before
        if fd is None and now - tried >= 1:
            fd, tried = port(), now
        fb = None
        try:
            stamp = open(RUN + "/shown").read(24)
        except OSError:
            stamp = None
        if fd is not None and (again or stamp != stamped or now < lively or now - asked >= IDLE_S):
            asked = now
            try:
                fb = grab(fd)
            except OSError:
                fb = None
            if fb is None:  # Hubba has gone, or is a new one on another port: look again in a second
                os.close(fd)
                fd, tried = None, now
            else:
                stamped = stamp  # (read before the picture was asked for: one that came in between is asked for again)
        if fb is not None and (fb != shown or again):
            lively = now + LIVELY_S
            try:
                top = open(RUN + "/desk").read().split()[1]  # which way up the desktop is: its second word (../desk.h)
            except (OSError, IndexError):
                pass
            # Only the part that differs from what is in the window: the probe's light moving is a spot of the
            # picture, and the whole of it is 2 MB to the X server each time.
            small = turned(fb, top, light)
            box = (0, 0) + small.size
            if not again and drawn is not None and drawn.size == small.size:
                box = ImageChops.difference(small, drawn).getbbox()
            if box:
                img = small.crop(box).resize(((box[2] - box[0]) * scale, (box[3] - box[1]) * scale), Image.NEAREST)
                rows = max(1, 200000 // (img.size[0] * 4))  # a picture has to fit an X request: in strips
                for y in range(0, img.size[1], rows):
                    strip = img.crop((0, y, img.size[0], min(img.size[1], y + rows)))
                    win.put_image(gc, ox + box[0] * scale, oy + box[1] * scale + y, strip.size[0], strip.size[1], X.ZPixmap, 24, 0, strip.tobytes("raw", "BGRX"))
            drawn = small
            shown, again = fb, False
        d.flush()
        select.select([d.fileno()] + ([chip] if chip else []), [], [], max(0.0, 1 / PICTURES - (time.monotonic() - now)))


if __name__ == "__main__":
    check() if "--check" in sys.argv else main()
