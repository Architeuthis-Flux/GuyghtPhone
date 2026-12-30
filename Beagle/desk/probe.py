#!/usr/bin/env python3
"""The magnet probe as the mouse: what deskd.py makes of Hubba's fit (README.md).

Hubba sends the fit fifty times a second as "f X Y Z OK ERROR PX PY HEIGHT": where the
magnet is, in mm from the middle of the panel seen from the front (x right, y up, z out of
the display), whether the fit holds, the fit's own error bar in mm, and then what Hubba
itself makes of the place: the pixel of the picture it is over and its height over the
glass in mm (../fit.h: by the map and the plane that levers() below hands it, which the
calibration measures: calibrate.py). Hubba draws the probe's light there, so the pointer
must be there too: one owner for the two. Probe.feed() turns each line into things for the
pointer to do:

    ("m", px, py)   the pointer to that pixel of the 135 x 160 screen
    ("b", down)     the left button: the probe has come down on the glass, or left it
    ("click",)      a press and a release: the probe was held still (probe_dwell)

Settings, all in ~/.guyghtos (deskd.py reads the file again when it changes):
    probe=on          off: the fit is ignored
    probe_flip=x      none, x, y or xy: the pointer mirrored left-right, up-down, or both. x is
                      what Kevin's panel needs (2026-12-12: the default since). Until a
                      real magnet has shown which way the sensors' frame lies on the picture
    probe_touch=12    mm: the magnet this near the sensors is the probe on the glass (button
                      down). The glass, the panel and the magnet's place in the probe decide
                      it: read z off the Diagnostics app with the probe resting on the panel.
                      (As a plane for Hubba: the glass is TOUCH_MM nearer than this, everywhere.
                      The calibration's probe_plane, when there is one, is used in its place)
    probe_map=        six numbers, the calibration's: pixel x = a x + b y + c, pixel y =
                      d x + e y + f. None: the nominal place of pixel() below, by top and flip
    probe_plane=      three numbers, the calibration's: the glass is at z = z0 + zx x + zy y
    probe_rezero=20   seconds the probe rests in its taught holder before Hubba takes a zero by itself; 0: never.
                      Unset: Hubba's own 20 (../fit.cpp)
    probe_rezero_again=60  seconds from one such zero to the next, in its holder or with the probe away (which gets
                      one too, half a minute after anything last showed); 0: the first only. Unset: Hubba's own 60
    probe_strength=0  the magnet's strength as the calibration measured it: held, not learned
    glow_NAME=        the probe's light's levers (../fit.cpp: GLOW), as the Settings app set them
    track_NAME=       the tracking's levers (../fit.cpp: TRACK), likewise
    probe_lift=3      mm more than that before the button is up again
    probe_corner=4    mm more at the picture's four corners: there the probe is on the glass from that much
                      higher up, less and less along the edges until 28 pixels from the corner (Kevin,
                      2026-12-18: "so I can always exit an app": the Light skin's way out is its top left
                      corner, and the corners are where the fit reads the height worst). 0: none
    probe_dwell=1.2   seconds held still above the glass that make a click; 0: never
    probe_smooth=3    mm: a move this far is followed at once, a smaller one in proportion.
                      More is steadier and slower. Only for a Hubba that sends no pixel of
                      its own: one that does has steadied the place itself (the Tracking
                      page's levers, ../fit.cpp), and nothing is added to that here: twice
                      smoothed was a third of a second behind the probe
    probe_error=10    mm: a fit surer than this moves the pointer, a vaguer one is as no fit
                      (few sensors wired, or the magnet far off)
    fit_sense=4       1 to 5: how weak a field Hubba's fit takes for a magnet (SENSE below: the
                      field two sensors must read, and how much weak readings are averaged
                      over rounds to make that safe). More reaches farther and lags a little
    fit_present=, fit_smooth=   by hand, in place of what fit_sense gives: mT, and the least
                      share a new round has in the readings (1: no smoothing)
    fit_floor=0       mm, by hand: Hubba refuses a fit lower than this (0: none). Not needed
                      so far: no false fit in sixteen quiet minutes without one, and at 10 it
                      refused real touches (the probe rests at z 7 to 10)
                      These go to Hubba as the file /run/hubba/fit: levers() below, ../fit.cpp

The picture is 1.25 mm a pixel; the panel's long side is the picture's height. With the
picture's top at the panel's left edge, the pixel is (67 + y / 1.25, 79.5 + x / 1.25): that
takes the arrows printed on the back of the panel to point at its top row. ASSUMPTION, not
measured: no sensor was wired when this was written. probe_flip is the correction.
"""
import math, re

W, H, PITCH = 135, 160, 1.25
TOUCH_MM = 2  # the probe is on the glass with its point under this height over it
LOST_S = 0.3  # the fit gone this long with the button down lets the button go
STILL_PX, STICK_PX = 3, 2  # dwell: within this many pixels is still. A press holds the pointer until it has moved this far (a tap is one place)
DEFAULTS = {"probe": "on", "probe_flip": "x", "probe_touch": "12", "probe_lift": "3", "probe_dwell": "1.2", "probe_smooth": "3", "probe_error": "10", "probe_corner": "4"}
CORNER_PX = 28  # how far along each edge a corner's allowance reaches


# fit_sense -> (present mT, smooth). Tried on 2026-12-12 against twelve quiet minutes of the real sensors'
# readings (noise 0.019 mT a reading): 4 took noise for a magnet in 0.16 % of the rounds, 5 in 0.4 %, the
# others in none, and none made a fit of it. A lower field without its smoothing sees magnets all the time.
# (Since Testolomew's locator has the sixteen, later that day: the smoothing is its own, `smooth` goes unused there,
# and Hubba holds the field at 0.025 mT at the least: fit.cpp, PRESENT_LEAST_TMAG. So 5 is 0.025.)
SENSE = {"1": (0.12, 1), "2": (0.08, 0.5), "3": (0.05, 0.25), "4": (0.03, 0.12), "5": (0.02, 0.06)}


# The probe's light while an app has the screen (Kevin, 2026-12-13: "we need settings so apps can super dim the
# probe trails or turn it off entirely"): "full" (as the LEDs page has it), "dim" (the setting `light_dim` of
# that, a fifth unless set: its "bright" times that, with its boost as it is. Until 2026-12-13 15:40 dim was that
# share of the screen's white with no boost, which beside a light boosted seven times was next to nothing:
# Kevin, "the dim in 3 body is too dim") or "off". For each app the setting light_in_APP, where APP is the app's window's
# name in small letters and digits ("3 Body": 3body); with none, what the window itself asks (deskd.py: the
# property _HUBBA_GLOW, 0 off, 1 dim); with neither, what stands here; else full. deskd.py hands Hubba the levers
# anew when the app on the screen changes; Settings' "Light in apps" page is the list.
LIGHT_IN = {"3body": "off"}  # (the probe is a body there, felt and not seen)
# The apps that stand on the Light skin's first list themselves, the rest being in its folders, unless the settings
# say otherwise for one (top_NAME=yes or no: Settings, Desktop, Top menu). Kevin, 2026-12-13: "allow us to pick what
# shows on the top level menu".
TOP = ("tools", "settings", "help")  # (help: since 2026-12-27, with the app itself: help.py)


def on_top(settings, app):
    return settings.get("top_" + app, "yes" if app in TOP else "no") == "yes"


MOST_ICONS = 20  # what the Mac skin's desktop holds with every icon's name whole: four columns of five (deskd.py, make_icons)


def mac_icons(found, inside, alone, folder, folders):
    """The icons that stand on the Mac skin's desktop. found: the apps there are, in order. Up to MOST_ICONS, all of
    them, as ever. More, and their rows come closer than an icon with its name is high (Kevin, 2026-12-26 and again
    2026-12-29 with twenty-two: "the mac desktop has the icon text cut off again"): then the desktop is the Light
    skin's first list (inside, alone: deskd.py's shelves(); folders: their names in order), a folder an icon named
    "/Games", and in a folder the way back, "/", then its apps. -> the names, in order."""
    if len(found) <= MOST_ICONS:
        return list(found)
    if inside.get(folder):
        return ["/"] + list(inside[folder])
    return [inside[f][0] if len(inside[f]) == 1 else "/" + f for f in folders if inside.get(f)] + list(alone)


# The trackball's four lines are four Hall outputs, and which of them is which way is as the ball was soldered and
# sits in the case: the `ball_map` setting, a letter for each line in ../toy_pins.h's order (the lines it calls up,
# down, left, right): u, d, l or r for the way that line really is, - for a line that is no way's. Settings'
# "Ball set-up" finds it out (Kevin's ball, 2026-12-19: the lines called down and right were one roller's two ends).
def rolled(lines, steps):  # each line's steps -> steps across and down the picture
    way = {"u": (0, -1), "d": (0, 1), "l": (-1, 0), "r": (1, 0), "-": (0, 0)}
    return sum(n * way[c][0] for c, n in zip(lines, steps)), sum(n * way[c][1] for c, n in zip(lines, steps))


# The ball's steps come in clumps (Kevin's, recorded 2026-12-19: six in ten within 20 ms of the one before, most of
# them worth 3 to 5 pixels), so paid at once the pointer went in jumps of 3 to 10 pixels a picture. They are paid out
# a picture apart instead: each time all but `keep` of what is still owed, a whole pixel at the least. The setting
# `ball_glide` is `keep`: 0 pays everything at once, as before; 0.5 makes a jump of ten pixels 5, 2, 1, 1, 1.
def glide(owed, keep):  # the pixels still owed across and down -> (those to pay now, what is left)
    pay = [int(o * (1 - keep)) or (o >= 1) - (o <= -1) for o in owed] if keep else [int(o) for o in owed]
    return pay, [o - p for o, p in zip(owed, pay)]


# Hubba's A and B buttons (../toy.h: F1 and F2, down for as long as each is held) are yes and cancel on every screen
# (Kevin, 2026-12-19: "it should enter a highlighted menu or back out"): what OK and Back are, Return and Escape, and
# a tap as theirs are, down and up at once when the button is let go (held down, X would repeat the key). The two
# held together are the way home (../toy.h, five seconds), not a yes and a no: neither is a tap then.
# A keyboard's own F1 and F2 do not come this way: the apps keep their uses for those (Paint's undo and redo). And
# an app whose window has the property _HUBBA_OWN_AB gets the two as F1 and F2, held, as before (deskd.py; buttons.py).
YES_NO = {"F1": "Return", "F2": "Escape"}


def yes_no(name, down, held={}):
    """A key of Hubba's -> (the key the desktop takes it for, down, whether its release follows at once), or None:
    nothing. held: which of A's and B's keys are down -> whether the other was down with it (kept between calls)."""
    if name not in YES_NO:
        return name, down, False
    if down:
        both = bool(held)
        for other in held:
            held[other] = True
        held[name] = both
        return None
    return None if held.pop(name, True) else (YES_NO[name], True, True)  # (let go without having gone down here: nothing)


def ab_key(name, down, own, went={}, *held):
    """A key line of Hubba's -> yes_no's answer, or the key itself, held, where the window in front asks for A and B so
    (`own`: _HUBBA_OWN_AB). A KEY IS LET GO THE WAY IT WENT DOWN, whatever is in front by then (went: how each key that
    is down went). Until 2026-12-29 the letting go went by the window in front at that moment: B down in Settings is
    F2, and closes Settings; its letting go came with the list in front, was yes_no's, and was nothing. F2 stayed down
    in the X server, whose own repeat of it turned Diagnostics' pages and any list's until another key went down
    (Kevin: "it sometimes switches screens repeatedly until I press something")."""
    if down:
        went[name] = own
    else:
        own = went.pop(name, own)
    return (name, down, False) if own else yes_no(name, down, *held)


CHORD_S, CHORD_LEAST_S, CHORD_MOST_S = 0.25, 0.4, 2.5


def chord(name, down, now, held={}):
    """A's and B's keys as Hubba says them (F1, F2: ../toy.h) -> whether this is the two, pressed together, being let
    go: the help page of what has the screen (deskd.py, help.py; Kevin, 2026-12-27: "a help menu from within the
    game"). Together: both down within CHORD_S of each other, then held for CHORD_LEAST_S at the least (a game's
    quick left-right, one button down before the other is up, is far shorter) and for CHORD_MOST_S at the most
    (held on, the two are the way home after five seconds: ../toy.h). True once, at the first of them let go.
    held: when each went down, and since when the two are a chord (kept between calls)."""
    if name not in ("F1", "F2"):
        return False
    if down:
        held[name] = now
        if "F1" in held and "F2" in held and abs(held["F1"] - held["F2"]) <= CHORD_S:
            held["both"] = now
        else:
            held.pop("both", None)
        return False
    began = held.pop("both", None)
    held.pop(name, None)
    return began is not None and CHORD_LEAST_S <= now - began <= CHORD_MOST_S


ZERO_HOLD_S = 1.5


def zero_hold(name, down, now, held={}):
    """A or B held ALONE for ZERO_HOLD_S asks for a new zero of the wand's sensors (Kevin, 2026-12-28: "make holding a
    button for 1.5 seconds rezero the probe (unless its very clearly being held)"; whether the wand is in a hand is
    deskd.py's to say: held_zero). Given each of their keys as Hubba says them (F1, F2), and between them the clock
    alone (name None): -> the key, once, when it has been down that long with the other never down beside it (the two
    together are the help, and the way home). Its letting go says so too, if the clock was not asked in time (a
    desktop busy starting an app: on the board under a build the look came 0.3 s late, 2026-12-28). held: when each
    went down, and what this press has come to (kept between calls)."""
    if name in ("F1", "F2"):
        if down:
            held[name] = now
            if "F1" in held and "F2" in held:
                held["not"] = True  # the two together: not this, for as long as either stays down
        else:
            late = name if name in held and "not" not in held and "done" not in held and now - held[name] >= ZERO_HOLD_S else None
            held.pop(name, None)
            if "F1" not in held and "F2" not in held:
                held.pop("not", None), held.pop("done", None)
            return late
        return None
    alone = [key for key in ("F1", "F2") if key in held]
    if len(alone) == 1 and "not" not in held and "done" not in held and now - held[alone[0]] >= ZERO_HOLD_S:
        held["done"] = True
        return alone[0]
    return None


def spent(name, held=yes_no.__defaults__[0]):
    """That key of A's or B's, which is down, has been used for something of its own (the zero by a hold): its
    letting go is to be no yes and no cancel. (yes_no's own word for it: as if the other had been down beside it.)"""
    if name in held:
        held[name] = True


DRUM_PUSH = "KP_Enter"  # Hubba's key for the drum's own push (../toy.h)


def drum_push(down, own):
    """The drum's push (Kevin, 2026-12-25: "another okay button ... it should mostly act like A"; in Sand, Paint and
    the new ones "the click should select that option"). own: the app in front asks for the push as a key of its own
    (its window's _HUBBA_DRUM_PUSH: those apps). -> what it is taken for:
    ("tap", "KP_Enter") as it goes down in such an app: the key down and up at once, never held (a held key repeats,
    and each repeat would take the marked thing again); None as it is let go there;
    ("as", "F1") everywhere else, down and up alike: it IS the A button then, whatever A is there (a tap of OK's key
    as it is let go, by yes_no; F1 held where a window has _HUBBA_OWN_AB)."""
    if own:
        return ("tap", DRUM_PUSH) if down else None
    return ("as", "F1")


def ball_lines(seen):  # seen[way][line]: each line's steps while the ball was rolled up, down, left, right -> ball_map
    # The largest count first: a line is a way's when it made most of that roll's steps (a roll wobbles on to its
    # neighbours, and the end of one roll runs into the next), and each line and each way is given once.
    lines, done = ["-"] * 4, set()
    for n, way, line in sorted(((seen[w][l], w, l) for w in range(4) for l in range(4)), reverse=True):
        if way not in done and lines[line] == "-" and n >= 8 and n * 5 >= sum(seen[way]) * 3:
            lines[line] = "udlr"[way]
            done.add(way)
    return "".join(lines)


def settings_page(name, close):
    """An app's own page of Settings, over the app (3 Body's corner, Glow's): Settings begun on that page
    alone, as a copy of the app's process, which has Python and the X library loaded already (a third of a
    second; begun from its file it was two, on this board). The copy lets go of what is the app's, `close`:
    its place at the X server and its lock. -> the copy's process, for the app to wait on (os.waitpid)."""
    import os, sys
    path = os.path.join(os.path.dirname(os.path.abspath(__file__)), "settings.py")
    copy = os.fork()
    if copy:
        return copy
    try:
        for fd in close:
            os.close(fd)
        os.setsid()
        sys.argv = [path, "--page", name]
        exec(compile(open(path).read(), path, "exec"), {"__name__": "__main__", "__file__": path})
    except SystemExit:
        pass
    finally:
        os._exit(0)


def light_in(settings, app, asked=None):
    said = settings.get("light_in_" + app)
    return said if said in ("full", "dim", "off") else asked if asked in ("dim", "off") else LIGHT_IN.get(app, "full")


def levers(settings, top="left"):
    """The text of the `fit` file: Hubba's fit's levers (../fit.h's fit_say) from the settings."""

    def number(name, default):
        try:
            return float(settings.get(name, default))
        except ValueError:
            return float(default)

    def numbers(name, count):  # "1,2,3" -> [1.0, 2.0, 3.0], or None if it is not `count` numbers
        try:
            found = [float(v) for v in settings.get(name, "").replace(",", " ").split()]
        except ValueError:
            return None
        return found if len(found) == count else None

    present, smooth = SENSE.get(settings.get("fit_sense"), SENSE["4"])
    lines = "present=%g\nsmooth=%g\nfloor=%g\n" % (number("fit_present", present), number("fit_smooth", smooth), max(number("fit_floor", 0), 0))
    place = numbers("probe_map", 6)
    if not place:  # uncalibrated: pixel() as numbers, for this top and flip
        flip = settings.get("probe_flip", DEFAULTS["probe_flip"])
        c, ax, ay = pixel(0, 0, top, flip), pixel(1, 0, top, flip), pixel(0, 1, top, flip)
        place = [ax[0] - c[0], ay[0] - c[0], c[0], ax[1] - c[1], ay[1] - c[1], c[1]]
    glass = numbers("probe_plane", 3) or [number("probe_touch", DEFAULTS["probe_touch"]) - TOUCH_MM, 0, 0]
    lines += "map=%g %g %g %g %g %g\nplane=%g %g %g\nstrength=%g\n" % (*place, *glass, max(number("probe_strength", 0), 0))
    if "probe_rezero" in settings:  # the probe at rest in its holder: seconds before a zero by itself (../fit.cpp: dock_rezero_s; unset, Hubba's own 20; 0: never)
        lines += "dock rezero=%g\n" % max(number("probe_rezero", 20), 0)
    if "probe_rezero_again" in settings:  # ...and from one such zero to the next, in its holder or with the probe away (../fit.cpp: dock_again_s; unset, Hubba's own 60; 0: the first only)
        lines += "dock again=%g\n" % max(number("probe_rezero_again", 60), 0)
    if "tilt_turn" in settings:  # how the tilt sensor lies behind the panel, 0 to 7 (../tilt.h; unset, Hubba's own 4: on the back, its x to the picture's right)
        lines += "tilt=%d\n" % min(max(int(number("tilt_turn", 4)), 0), 7)
    # the glass as a map of the calibration's rests (Hubba's "tap=": Testolomew's SurfaceMap), where there are three or
    # more and a plane with them (no plane: the calibration was reset, and its taps go with it)
    taps = numbers("probe_taps", len(str(settings.get("probe_taps", "")).replace(",", " ").split())) if numbers("probe_plane", 3) else None
    lines += "taps=0\n" + ("".join("tap=%g %g %g\n" % tuple(taps[i:i + 3]) for i in range(0, len(taps), 3)) if taps and len(taps) >= 9 and len(taps) % 3 == 0 else "")
    lines += grid_lines(settings.get("probe_grid", "")) if numbers("probe_plane", 3) else "grid=0\n"  # (over the rests' surface: without that, none)
    glow = {"on": "on", **{name[5:]: settings[name] for name in sorted(settings) if name.startswith("glow_")}}  # (`on` always: calibrate.py puts the light out while it runs)
    track = {name[6:]: settings[name] for name in sorted(settings) if name.startswith("track_")}
    return lines + "".join("glow %s=%s\n" % item for item in glow.items()) + "".join("track %s=%s\n" % item for item in track.items())


GRID_ROW = 8  # numbers to a line of the grid: a line stays under the 80 letters Hubba's `say` takes (the `fit` file's lines may be 200)


def grid_lines(text):
    """The setting probe_grid, the calibration's slide (calibrate.py): "NX,NY,X0,Y0,STEP" and then NX * NY numbers, row
    by row: how far the glass is over the rests' surface at each point of a grid, mm. -> its lines for Hubba (../fit.cpp,
    "The glass, dense"): the grid begun beside the one in use, its rows, and "grid=on", which puts it to use at one
    stroke. "grid=0", none, if the setting is not there or not whole."""
    try:
        v = [float(w) for w in str(text).replace(",", " ").split()]
        nx, ny = int(v[0]), int(v[1])
        if not (2 <= nx <= 48 and 2 <= ny <= 48 and v[4] > 0 and len(v) == 5 + nx * ny):
            raise ValueError
    except (ValueError, IndexError):
        return "grid=0\n"
    rows = "".join("g=%d %d %s\n" % (iy, ix, " ".join("%g" % round(m, 2) for m in v[5 + iy * nx + ix:5 + iy * nx + min(ix + GRID_ROW, nx)])) for iy in range(ny) for ix in range(0, nx, GRID_ROW))
    return "grid=%d %d %g %g %g\n%sgrid=on\n" % (nx, ny, v[2], v[3], v[4], rows)


def pixel(x, y, top="left", flip="none"):
    """The screen pixel (float) under the magnet at x, y mm."""
    px, py = 67 + y / PITCH, 79.5 + x / PITCH
    if top == "right":  # the picture turned half round on the panel
        px, py = W - 1 - px, H - 1 - py
    if "x" in flip:
        px = W - 1 - px
    if "y" in flip:
        py = H - 1 - py
    return px, py


def half_turn(settings):
    """The picture turned half round on the panel -> the settings to change with it, so that everything still goes the
    same way in the hand. All of them when the whole thing is turned over (deskd.py's Auto rotate); the map alone when
    it is the panel that sits the other way in the case (Settings' Rotation: settings.py's half_turned): the calibration's map (mirrored
    through the picture's middle), the trackball's lines (each the other way) and how the tilt sensor lies (two quarter
    turns on: ../tilt.h's to_picture). An uncalibrated probe needs nothing: pixel() goes by the top. Twice is no change."""
    new = {}
    try:
        a, b, c, d, e, f = (float(v) for v in settings["probe_map"].replace(",", " ").split())
        new["probe_map"] = ",".join("%.10g" % (v + 0.0) for v in (-a, -b, W - 1 - c, -d, -e, H - 1 - f))  # (+ 0.0: no "-0")
    except (KeyError, ValueError):
        pass
    lines = settings.get("ball_map", "udlr")
    new["ball_map"] = (lines if re.fullmatch(r"[udlr-]{4}", lines) else "udlr").translate(str.maketrans("udlr", "durl"))
    try:
        lies = min(max(int(float(settings.get("tilt_turn", "4"))), 0), 7)
    except ValueError:
        lies = 4
    new["tilt_turn"] = str(lies & 4 | (lies + 2) & 3)
    return new


BALL_TOP = "left"  # the picture's top Kevin's ball is right at as it is wired: by his hand (deskd.py has how it was found; the setting `ball_top`)


def ball_map_at(settings, top):
    """The ball's lines while the picture's top is `top`: `ball_map` as it is at the top it is right for (`ball_top`:
    left or right; BALL_TOP as it comes), each line the other way at the other top, so that a roll up goes up the
    picture whichever way up the thing is held. `ball_top=none` (or any other word): never turned."""
    lines = settings.get("ball_map", "udlr")
    lines = lines if re.fullmatch(r"[udlr-]{4}", lines) else "udlr"
    return lines.translate(str.maketrans("udlr", "durl")) if settings.get("ball_top", BALL_TOP) in ("left", "right") and top != settings.get("ball_top", BALL_TOP) else lines


def socket_says(states):
    """What the board's USB device ports say, each its controller's `state` file's text -> "configured" when a
    computer has any of them set up, else "". (There are two since 2026-12-20, the USB-C socket's and the header
    cable's: joined as one word they were "not attachedconfigured", never "configured", and the panel would have
    turned itself off with a computer on it.)"""
    return "configured" if any(s.strip() == "configured" for s in states) else ""


def off_now(after, idle, usb):
    """Whether the board is to power itself off (the setting `off_after`; Kevin, 2026-12-20): nobody has been at it
    for `after` seconds (0: never), and no computer has its USB socket. usb: the socket's state as the kernel words
    it (/sys/class/udc/*/state): "configured" is a computer that has taken the board up, so an ssh login, the web
    editor, a build or a firmware write may be going on, none of which is someone at the panel. A charger alone
    never gets that far."""
    return bool(after) and idle > after and usb != "configured"


# Asleep: the panel off and the board up, before the board powers off (Kevin, 2026-12-25: "we can have a sleep where
# if we don't touch or move it for a settable amount of time, it turns off the panel on its own, then another duration
# shuts down"; 2026-12-26: "it should turn on when it's picked up or plugged in"). The night between, his dream showed
# on the panel for six hours with the Mac on the socket, and the cells were flat by morning.
MOVED_G = 0.08  # the tilt sensor's `down` this far (g, on any one axis: some five degrees of lean) from where it rested is
#                 the device moved. At rest on the bench its last digit wanders by 0.005. `moved_g=` in ~/.guyghtos is
#                 the knob: never tried in a hand yet.
DEAF_S = 3.0  # just put to sleep, nothing wakes it for this long: the wand that tapped "Sleep now" is still leaving the
#               glass, and the panel's relay letting go moves the sensors' field once (HANDOFF.md: the relay's field)


def moved_from(rest, down, least=MOVED_G):
    """Whether the device has been moved -> (moved, the rest from now on). rest: `down` where it last lay, None
    before the first look; down: the tilt sensor's reading in g, None with no sensor (which moves nothing). A lean
    that comes slowly counts too, once it is `least` from the rest: it is measured from where the device LAY."""
    if down is None:
        return False, rest
    if rest is None:
        return False, tuple(down)
    if max(abs(a - b) for a, b in zip(down, rest)) > least:
        return True, tuple(down)
    return False, rest


def uses(table):
    """Hubba's table of the controls (buttons.py: read_controls) -> one number that changes whenever one of them is
    used: the drum's clicks, the presses, the ball's steps and the shakes, added up. Not the clicker's: an app's
    own haptics are nobody's doing. (Hubba keeps the drum and three of the buttons for its own menu while a
    pattern has the panel, and tells the desktop nothing of them: this is how the desktop still knows.)"""
    return sum(count for name, (_, count) in table.items() if count and name != "clicker")


def sleep_now(after, idle, usb, desk_mode):
    """Whether the panel is to be put out (the setting `sleep_after`, 0: never): nobody at it for `after` seconds.
    Not in desk mode with a computer on the socket (`desk_mode`, off unless he sets it; Kevin: "desk mode, where if
    it's plugged in it stays on"). ponytail: "plugged in" is a computer's socket (usb, as off_now's): nothing on the board reads a
    charger. With a wire from the charger's 5 V to a pin, that pin belongs here and in off_now."""
    return bool(after) and idle > after and not (desk_mode and usb == "configured")


# The clicker's two relays (../click.h): which one plays each kind of click, as it comes. Kevin, 2026-12-26: "keep current
# relay on the probe taps and make a menu item to pick for each thing, we can also do doubles where both fire on button
# presses". The settings are click_KIND (main, soft, both, off): Settings' Clicks page (settings.py: clicks; a category of its first page since 2026-12-28).
# The kinds are ../click.h's (its `press`, OK and Next, and its `ab`, an app's, have no setting: no such button is
# fitted, and an app's clicks are `ask`'s to choose), in the Clicks page's order, with the relays that file starts with.
# Kevin, the same evening: "add separate options for A, B, drum click, ball movement, ball click".
CLICK_RELAYS = {"a": "both", "b": "both", "step": "main", "drum": "both", "roll": "off", "ball": "both", "tap": "main", "ask": "main"}  # (nothing on the soft relay alone as it comes: silent on a unit with none. roll: the ball never clicked)
# "softer", a fifth word (Kevin, 2026-12-26: "let's make an even softer click for the ball by pulsing for a shorter
# duration and make it selectable in the menu"): the soft relay, each pulse cut to click_short milliseconds at the
# most (../click.h: short_ms, which starts with the same 4: a guess until he has heard it. The Clicks page's last row).
CLICK_WORDS = ("main", "soft", "softer", "both", "off")
CLICK_SHORT = "3"  # (Kevin's own choice on 2026-12-27; it came as 4)
# The lengths' range (Kevin, 2026-12-27, with Soft at the 6 its row began at: "for soft and softer clicks, let's allow a
# larger range for timing"): both rows have every millisecond to 20 and then steps to ../click.h's MOST_MS, the
# longest the coil is held in. (Until that day Softer was 1 to 10 and Soft 6 to 30.)
CLICK_MS = [str(n) for n in range(1, 21)] + ["24", "30", "40", "50", "60"]
CLICK_SHORTS = CLICK_MS
# ...and "soft" has a length too (Kevin, 2026-12-27, having heard the two: "widen the spread a bit between the 2
# strengths"): click_long, every pulse of a kind on Soft (../click.h: long_ms). The row before "Softer ms".
CLICK_LONG = "12"
CLICK_LONGS = CLICK_MS
# ...and the ball's roll is in for longer the faster it rolls (Kevin, 2026-12-27: "make some speed dependency, so a
# softer ball roll gets longer the faster its moving"): click_fast, the milliseconds MORE that the fastest roll's
# click is in for than a slow one's (../click.h: fast_ms; ../toy.h has what fast is). 0: every roll's click alike.
CLICK_FAST = "6"
CLICK_FASTS = [str(n) for n in range(0, 21)] + ["24", "30"]


def click_relays(settings):
    """-> {kind: its relay, "long": the milliseconds of "soft", "short": those of "softer", "fast": those more of the fastest roll} by the settings, a word that is none of them as it comes."""
    now = {kind: settings.get("click_" + kind) if settings.get("click_" + kind) in CLICK_WORDS else relay for kind, relay in CLICK_RELAYS.items()}
    return {**now, "long": settings.get("click_long") if settings.get("click_long") in CLICK_LONGS else CLICK_LONG, "short": settings.get("click_short") if settings.get("click_short") in CLICK_SHORTS else CLICK_SHORT,
            "fast": settings.get("click_fast") if settings.get("click_fast") in CLICK_FASTS else CLICK_FAST}


def kept_levers(settings, compass=None, iron=None, level=None):
    """What the tilt chip's calibrations found (motion.py's Compass page and its Level, iron.py), as lines of the
    `fit` file after levers()': Hubba takes them off every reading of the chip (../tilt.h), so that every reader of
    its `tilt` and `motion` files has the readings right. All in the CHIP's own axes, which is why they are in files
    of their own and not turned with the picture as the settings' map is. EVERY line each time: nothing kept is
    said as nothing, so that a calibration forgotten is forgotten by a Hubba that is running.
        tilt zero=X Y Z      the force's zero error, g                                  (motion.py --level)
        tilt lean=nine       how the chip lies against the panel beyond quarter turns  (motion.py --level: by the
                             force, with the thing face down. iron.py finds a lean too, by the sixteen, and its part
                             about the way through the panel was +2.2 and then -2.5 degrees on two runs: not used)
        compass own=X Y Z    the compass's own field, microtesla                       (the Compass page, or iron.py)
        compass ball=nine    the matrix that makes a ball of what is left              (iron.py)
        compass fit=0|1      the compass's word on the earth's field in the fit: Settings, Magnets, "Compass in fit"
        compass map=nine, compass size=FIELD RMS    what it needs for that            (iron.py's `common`, the compass
                             as read -> the fit's frame, made here for the compass as Hubba squares it: x lean's other way)
    A file that is not there, does not say "axes chip", or cannot be read is none kept."""
    import json, os
    home = os.path.expanduser("~")
    compass = compass or os.environ.get("HUBBA_COMPASS") or home + "/.guyghtos-compass"
    iron = iron or os.environ.get("HUBBA_IRON") or home + "/.guyghtos-iron"
    level = level or os.environ.get("HUBBA_LEVEL") or home + "/.guyghtos-level"
    one = [1.0, 0.0, 0.0, 0.0, 1.0, 0.0, 0.0, 0.0, 1.0]

    def first_line(path):  # the numbers of a file's first line, if its second says the chip's axes
        try:
            lines = open(path).read().splitlines()
            return [float(v) for v in lines[0].split()] if len(lines) > 1 and lines[1].split() == ["axes", "chip"] else []
        except (OSError, ValueError, IndexError):
            return []

    said = lambda numbers: " ".join("%.6g" % v for v in numbers)
    zero, own = first_line(level)[:3], first_line(compass)
    ball = own[5:14] if len(own) >= 14 else one
    try:  # the level's third line: "lean" and nine
        words = open(level).read().splitlines()[2].split() if len(zero) == 3 else []
        lean = [float(v) for v in words[1:10]] if words[:1] == ["lean"] and len(words) == 10 else []
    except (OSError, ValueError, IndexError):
        lean = []
    lean = lean if len(lean) == 9 else one
    try:
        found = json.load(open(iron))
        found = found if found.get("axes") == "chip" else {}
    except (OSError, ValueError, AttributeError):
        found = {}
    flat = lambda rows: [float(v) for row in rows for v in row] if isinstance(rows, list) and len(rows) == 3 and all(isinstance(row, list) and len(row) == 3 for row in rows) else []
    common, size = flat(found.get("common")), found.get("size")
    fed = settings.get("fit_compass") == "on" and len(common) == 9 and isinstance(size, list) and len(size) == 2
    over = [sum(common[3 * i + k] * lean[3 * j + k] for k in range(3)) / 1000 for i in range(3) for j in range(3)] if fed else []  # (common x lean's other way; mT of the fit's frame for a uT)
    lines = ["tilt zero=" + said(zero if len(zero) == 3 else [0, 0, 0]), "tilt lean=" + said(lean),
             "compass own=" + said(own[:3] if len(own) >= 3 else [0, 0, 0]), "compass ball=" + said(ball), "compass fit=%d" % fed]
    if fed:
        lines += ["compass map=" + said(over), "compass size=" + said(size)]
    return "\n".join(lines) + "\n"


def click_lines(now, said):
    """The lines for Hubba's `say` file when the relays are `now` (click_relays) and it was last told `said` (None:
    never, or it is to be told again whatever it was told): the lengths of "soft" and "softer" and the fast roll's
    more, which play nothing, the relays, all of them in one line, and then a click of each kind that was changed, so that a choice made in the
    menu is felt on the relay chosen; a length changed is heard as 14 ms asked of its word. [] when nothing is to be
    said."""
    if said == now:
        return []
    relays = {kind: relay for kind, relay in now.items() if kind not in ("long", "short", "fast")}
    lines = ["click %s %s" % (length, now[length]) for length in ("long", "short", "fast") if length in now]
    for word in ("%s=%s" % item for item in relays.items()):  # (as many lines as it takes: Hubba's `say` takes 80 letters a line)
        if lines and lines[-1].startswith("click relays ") and len(lines[-1]) + 1 + len(word) < 80:
            lines[-1] += " " + word
        else:
            lines.append("click relays " + word)
    lines += ["click " + kind for kind in relays if said and said.get(kind) != now[kind] and now[kind] != "off"]
    return lines + ["click %s 14" % word for length, word in (("long", "soft"), ("short", "softer")) if said and length in now and said.get(length) != now[length]]


HELD_OFF_S = 2.0  # the case's button held this long: the board powers off, cleanly (deskd.py; the power chip's own cut is at eight)


def button(down, values, now, least=HELD_OFF_S):
    """The case's one button (Kevin, 2026-12-26: "the button is the only power button"; a full shut down: held).
    down: when it went down, None while it is up. values: the key's events since the last look, as they came (1 down,
    0 up; a tap is both in one read). -> (down, as it is now; how many times it went down: each is a sleep or a wake;
    whether it has been down `least` seconds and still is: the power-off)."""
    presses = 0
    for value in values:
        if value == 1:
            down, presses = now, presses + 1
        elif value == 0:
            down = None
    return down, presses, down is not None and now - down >= least


def off_after_sleep(sleep, off):
    """The seconds with nobody at it after which the board powers off: `off_after` counted from the panel going
    out ("then another duration shuts down"), so from the last use it is both. 0: never."""
    return off and sleep + off


AUTO_G, AUTO_S, AUTO_REST = 0.5, 0.7, 1.5  # Auto rotate: things falling UP the picture at this many g or more, for this long, turn it; after a turn, no look for this long


def auto_top(way, down, now, hold=False):
    """Auto rotate's look at the tilt sensor (deskd.py, five times a second). way: "top", the picture's top now; "at",
    when it last turned; "other", since when the sensor has said the other way up (0: it does not). down: which way
    things fall in the PICTURE's axes, in g, y down it (Hubba's `tilt` file), or None with no sensor. -> the top the
    picture should have (way is brought up to date). Lying flat, a shake, a chip that reads nothing like 1 g (this one
    has read 1.6 g at rest with a bad joint): it stays as it is. Just turned: the sensor's own lever is still on its
    way to Hubba, so what it says is not looked at.
    hold: the app that has the screen is one that is tilted on purpose (its window's _HUBBA_NO_TURN: Sand, which is
    turned over to pour, and Motion; Kevin, 2026-12-27: "the auto flip shouldn't happen in things like sand"). The
    picture stays as it is for as long as that app is in front; left while held the other way up, it turns AUTO_S
    after, as ever."""
    if now - way["at"] < AUTO_REST:
        return way["top"]
    if hold or down is None or not (down[1] <= -AUTO_G and 0.8 <= math.hypot(*down) <= 1.25):
        way["other"] = 0.0
    else:
        way["other"] = way["other"] or now
        if now - way["other"] >= AUTO_S:
            way.update(top="left" if way["top"] == "right" else "right", at=now, other=0.0)
    return way["top"]


class Probe:
    def __init__(self, settings=None, top="left"):
        self.top = top
        self.at = None  # the steadied magnet, mm: [x, y, z]
        self.spot = None  # ...and where that is on the picture: [pixel x, pixel y, height over the glass in mm]
        self.px = (W // 2, H // 2)
        self.down = False
        self.seen = self.ok_at = 0.0  # when the last line came; when the fit last held
        self.anchor = None  # where the press began, until the pointer has left it
        self.still = [self.px, 0.0, False]  # dwell: the place, since when, and whether a click is still to be had there
        self.set(settings or {})

    def set(self, settings):
        s = {**DEFAULTS, **{k: v for k, v in settings.items() if k in DEFAULTS}}

        def number(name):
            try:
                return float(s[name])
            except ValueError:
                return float(DEFAULTS[name])

        self.on, self.flip = s["probe"] != "off", s["probe_flip"]
        self.touch, self.lift, self.dwell, self.smooth = number("probe_touch"), max(number("probe_lift"), 0.5), number("probe_dwell"), max(number("probe_smooth"), 0.1)
        self.error, self.corner = number("probe_error"), max(number("probe_corner"), 0.0)

    def feed(self, x, y, z, ok, now, error=0.0, px=None, py=None, height=None):
        """One fit from Hubba -> the events it makes. px, py, height: Hubba's own placing of it
        (a Hubba of before 2026-12-12 evening sends none: the nominal place, the touch height)."""
        out = []
        self.seen = now
        if not self.on:
            return self.release(out)
        if not ok or error > self.error:
            return self.release(out) if self.down and now - self.ok_at > LOST_S else out
        first = self.at is None  # the first sight of it since this program began
        back = first or now - self.ok_at > LOST_S  # the magnet is there again after being away
        self.ok_at = now
        direct = px is not None  # Hubba's own placing, steadied there: taken as it is
        if not direct:
            (px, py), height = pixel(x, y, self.top, self.flip), z - (self.touch - TOUCH_MM)
        if back or direct:
            self.at, self.spot = [x, y, z], [px, py, height]  # (nothing of where it was before is averaged in: an old low height would be a press)
        else:  # a far move is followed at once, jitter is averaged away
            far = math.hypot(px - self.spot[0], py - self.spot[1]) * PITCH
            a = min(1.0, max(0.15, far / self.smooth))
            self.at = [self.at[0] + a * (x - self.at[0]), self.at[1] + a * (y - self.at[1]), self.at[2] + 0.5 * (z - self.at[2])]
            self.spot = [self.spot[0] + a * (px - self.spot[0]), self.spot[1] + a * (py - self.spot[1]), self.spot[2] + 0.5 * (height - self.spot[2])]
        here = (min(max(round(self.spot[0]), 0), W - 1), min(max(round(self.spot[1]), 0), H - 1))
        outside = not (-2 <= self.spot[0] <= W + 1 and -2 <= self.spot[1] <= H + 1)  # past the picture's edge: the pointer waits on the edge, and nobody chose that place
        if self.anchor and math.dist(here, self.anchor) <= STICK_PX:
            here = self.anchor  # pressing: the tip slides a little as it lands
        else:
            self.anchor = None
        if here != self.px:
            self.px = here
            out.append(("m", *here))
        # on the glass: lower than TOUCH_MM, and in a corner from probe_corner higher (1 right in it, 0 from CORNER_PX along either edge)
        glass = TOUCH_MM + self.corner * max(0.0, 1 - max(min(here[0], W - 1 - here[0]), min(here[1], H - 1 - here[1])) / CORNER_PX)
        if not self.down and self.spot[2] < glass:
            self.down, self.anchor = True, here
            out.append(("b", True))
        elif self.down and self.spot[2] > glass + self.lift:
            self.release(out)
        if back or self.down or outside or math.dist(here, self.still[0]) > STILL_PX:
            # come back, moved, or pressing: the dwell starts again. A stay that began under a press earns no
            # click, though: the tap has had its answer, and the probe lifting where it tapped would click again
            # on whatever the tap put there (a tap on "Probe flip" opened its values, and the hold then picked
            # the one under the pointer, 2026-12-12). It has to go somewhere else first. Nor does a stay past the
            # picture's edge, nor the one this program finds the probe in when it begins: the desktop begun afresh
            # for a change of skin has put something new under a probe that never moved (2026-12-13).
            self.still = [here, now, not self.down and not outside and not first]
        elif self.dwell > 0 and self.still[2] and now - self.still[1] >= self.dwell:
            self.still[2] = False  # one click a stay
            out.append(("click",))
        return out

    def release(self, out):
        if self.down:
            self.down, self.anchor = False, None
            out.append(("b", False))
        return out

    def tick(self, now):
        """Between lines: Hubba gone quiet with the button down lets it go."""
        return self.release([]) if self.down and now - self.seen > LOST_S else []

    def line(self, ok):  # for /run/hubba/pointer, which the Diagnostics app reads
        x, y, z = self.at or (0.0, 0.0, 0.0)
        return f"{x:.1f} {y:.1f} {z:.1f} {int(bool(ok))} {self.px[0]} {self.px[1]} {int(self.down)}\n"


def check():
    # the tilt chip's calibrations, handed to Hubba: every line each time; a file of the picture's axes (no "axes chip") is none
    import json, os, tempfile
    with tempfile.TemporaryDirectory() as folder:
        files = {"compass": folder + "/c", "iron": folder + "/i", "level": folder + "/l"}
        none = "tilt zero=0 0 0\ntilt lean=1 0 0 0 1 0 0 0 1\ncompass own=0 0 0\ncompass ball=1 0 0 0 1 0 0 0 1\ncompass fit=0\n"
        assert kept_levers({}, **files) == none
        open(files["compass"], "w").write("3.8 39.3 25.0 45.7 1.5\n")
        open(files["level"], "w").write("junk\naxes chip\n")
        assert kept_levers({"fit_compass": "on"}, **files) == none  # (of before the chip's axes; unreadable; and no iron calibration to feed the fit from)
        open(files["compass"], "w").write("3.8 -39.3 25.0 45.7 1.5\naxes chip\n")
        open(files["level"], "w").write("0.02 -0.01 -0.025\naxes chip\n")
        assert kept_levers({}, **files) == "tilt zero=0.02 -0.01 -0.025\ntilt lean=1 0 0 0 1 0 0 0 1\ncompass own=3.8 -39.3 25\ncompass ball=1 0 0 0 1 0 0 0 1\ncompass fit=0\n"
        open(files["compass"], "w").write("3.8 -39.3 25.0 45.7 1.5 1.1 0 0 0 0.9 0 0 0 1\naxes chip\n")
        open(files["level"], "w").write("0.02 -0.01 -0.025\naxes chip\nlean 1 0 0 0 0.6 -0.8 0 0.8 0.6\n")  # (a lean by the force: the level's third line)
        json.dump({"axes": "chip", "lean": [[1, 0, 0.05], [0, 1, 0], [-0.05, 0, 1]], "common": [[1, 0, 0], [0, 2, 0], [0, 0, -1]], "size": [45.7, 1.5]}, open(files["iron"], "w"))
        off, on = kept_levers({}, **files), kept_levers({"fit_compass": "on"}, **files)
        assert "tilt lean=1 0 0 0 0.6 -0.8 0 0.8 0.6\n" in off and "compass ball=1.1 0 0 0 0.9 0 0 0 1\n" in off and off.endswith("compass fit=0\n") and "compass map" not in off  # (the level's lean, not iron's)
        assert on.endswith("compass fit=1\ncompass map=0.001 0 0 0 0.0012 0.0016 0 0.0008 -0.0006\ncompass size=45.7 1.5\n") and on.startswith(off[: off.index("compass fit")]), on  # (common x that lean's other way, a thousandth)
        os.remove(files["level"])
        assert "tilt zero=0 0 0\ntilt lean=1 0 0 0 1 0 0 0 1\n" in kept_levers({"fit_compass": "on"}, **files) and "compass map=0.001 0 0 0 0.002 0 0 0 -0.001\n" in kept_levers({"fit_compass": "on"}, **files)  # (no level kept: the chip taken for square)
        json.dump({"lean": [[1, 0, 0], [0, 1, 0], [0, 0, 1]]}, open(files["iron"], "w"))  # (one of before the chip's axes)
        assert "compass fit=0" in kept_levers({"fit_compass": "on"}, **files)
    # the corners: the magnet over the panel's first pixel (its top left, seen from the front)
    # is the picture's top right corner with the top at the panel's left, by px::at of ../../src/pixels.h
    x0, y0 = -79.5 * PITCH, 67 * PITCH
    assert pixel(x0, y0) == (134, 0) and pixel(-x0, -y0) == (0, 159)
    assert pixel(x0, y0, "right") == (0, 159) and pixel(x0, y0, flip="x") == (0, 0) and pixel(x0, y0, flip="xy") == (0, 159)
    assert pixel(0, 0) == (67, 79.5)
    T = 5000.0  # the clock is a long way from 0, as the board's is
    p = Probe({"probe_touch": "10", "probe_lift": "2", "probe_dwell": "1", "probe_flip": "nonsense", "probe_smooth": "x"})
    assert p.smooth == 3 and p.feed(0, 0, 30, 1, T) == [] and p.px == (67, 80)  # above the middle, where the pointer starts: no click
    assert p.feed(60, 0, 30, 1, T + 0.01, error=25) == [] and p.px == (67, 80)  # a vague fit is as none
    assert p.feed(25, 0, 30, 1, T + 0.02) == [("m", 67, 100)]  # a far move: at once
    assert p.feed(25, 0, 5, 1, T + 0.04) == [] and p.feed(25, 0, 5, 1, T + 0.05) == [] and p.feed(25, 0, 5, 1, T + 0.06) == [("b", True)]  # down through 10 mm (the height is steadied: the third reading)
    assert p.feed(26, 0, 5, 1, T + 0.08) == [] and p.px == (67, 100)  # a slide of under a pixel or two stays put
    assert p.feed(45, 0, 5, 1, T + 0.10)[0][0] == "m" and p.down  # a drag
    assert p.feed(45, 0, 11, 1, T + 0.12) == [] and p.down  # not yet above touch + lift
    for n in range(4):
        events = p.feed(45, 0, 20, 1, T + 0.14 + n * 0.02)
    assert not p.down and p.feed(45, 0, 20, 0, T + 0.3) == []
    # held still above the glass for two seconds where it was lifted from a press: no click (below: the press was the tap)
    events = [e for n in range(100) for e in p.feed(45, 0, 20, 1, T + 0.3 + n * 0.02)]
    assert events == [], events
    # ...moved off and held still there for a second: one click, and only one
    events = [e for n in range(100) for e in p.feed(60, 0, 20, 1, T + 2.3 + n * 0.02)] + [e for n in range(100) for e in p.feed(45, 0, 20, 1, T + 4.3 + n * 0.02)]
    assert events.count(("click",)) == 2 and [e[0] for e in events].count("m") == 2, events
    # a touch, then lifted and held where it touched: the tap was the click, the stay earns none; held somewhere else: one
    t = Probe({"probe_touch": "10", "probe_lift": "2", "probe_dwell": "1"})
    assert [e for n in range(4) for e in t.feed(25, 0, 5, 1, T + n * 0.02)].count(("b", True)) == 1
    assert [e for n in range(4, 100) for e in t.feed(25, 0, 20, 1, T + n * 0.02)] == [("b", False)]
    moved = [e for n in range(100, 200) for e in t.feed(45, 0, 20, 1, T + n * 0.02)]
    assert moved.count(("click",)) == 1 and moved[0][0] == "m", moved
    # away for ten seconds and back to the same place: not a click at once, but one after a second's stay there
    assert p.feed(45, 0, 20, 1, T + 12) == [] and [e for n in range(1, 45) for e in p.feed(45, 0, 20, 1, T + 12 + n * 0.02)] == []
    assert [e for n in range(45, 80) for e in p.feed(45, 0, 20, 1, T + 12 + n * 0.02)] == [("click",)]
    # a new program finding the probe already there (the desktop begun afresh under it): its first stay earns no click; a move away and a stay does
    q = Probe({"probe_dwell": "0.4"})
    first = [e for n in range(100) for e in q.feed(0, 0, 0, 1, T + n * 0.02, 0, 40, 60, 20)]
    after = [e for n in range(100) for e in q.feed(0, 0, 0, 1, T + 2 + n * 0.02, 0, 80, 60, 20)]
    assert ("click",) not in first and after.count(("click",)) == 1, (first, after)
    # the corners: 3 mm over where the glass counts elsewhere is a press right in a corner, and none in the middle or half way along an edge
    c = Probe({"probe_dwell": "0"})
    assert ("b", True) in c.feed(0, 0, 0, 1, T, 0, 2, 3, TOUCH_MM + 3) and ("b", False) in c.feed(0, 0, 0, 1, T + 0.02, 0, 2, 3, TOUCH_MM + 9)
    assert not any(e[0] == "b" for at in ((67, 80), (67, 2), (40, 3)) for e in Probe({"probe_dwell": "0"}).feed(0, 0, 0, 1, T, 0, *at, TOUCH_MM + 3))
    assert not any(e[0] == "b" for e in Probe({"probe_dwell": "0", "probe_corner": "0"}).feed(0, 0, 0, 1, T, 0, 2, 3, TOUCH_MM + 3))
    # held past the picture's edge the pointer waits on the edge and nothing is clicked there; back inside and held, one click
    edge = [e for n in range(100) for e in q.feed(0, 0, 0, 1, T + 4 + n * 0.02, 0, 60, -9, 20)]
    inside = [e for n in range(100) for e in q.feed(0, 0, 0, 1, T + 6 + n * 0.02, 0, 60, 30, 20)]
    assert q.px == (60, 30) and ("m", 60, 0) in edge and ("click",) not in edge and inside.count(("click",)) == 1, (edge, inside)
    # away while low, back high: the old height is not averaged in (it would be a press)
    q = Probe({"probe_touch": "10"})
    q.feed(0, 0, 30, 1, T), q.feed(0, 0, 1, 1, T + 0.02), q.feed(0, 0, 1, 1, T + 0.04), q.feed(0, 0, 1, 1, T + 0.06)
    assert q.down and q.feed(0, 0, 0, 0, T + 1) == [("b", False)] and q.feed(0, 0, 16, 1, T + 5) == [] and not q.down
    # the fit lost with the button down: the button goes up after LOST_S, and with Hubba silent too
    p.feed(45, 0, 2, 1, T + 20), p.feed(45, 0, 2, 1, T + 20.02), p.feed(45, 0, 2, 1, T + 20.04)
    assert p.down and p.feed(0, 0, 0, 0, T + 20.1) == [] and p.feed(0, 0, 0, 0, T + 20.5) == [("b", False)]
    p.feed(45, 0, 2, 1, T + 30), p.feed(45, 0, 2, 1, T + 30.02), p.feed(45, 0, 2, 1, T + 30.04)
    assert p.down and p.tick(T + 30.1) == [] and p.tick(T + 30.5) == [("b", False)]
    p.set({"probe": "off"})
    assert p.feed(0, 0, 2, 1, T + 40) == []
    assert light_in({}, "sand") == "full" and light_in({}, "3body") == "off" and light_in({"light_in_3body": "full"}, "3body") == "full" and light_in({"light_in_sand": "dim"}, "sand") == "dim"
    assert light_in({}, "mine", "dim") == "dim" and light_in({"light_in_mine": "off"}, "mine", "dim") == "off" and light_in({"light_in_sand": "x"}, "sand", "nonsense") == "full"  # the setting before what the window asks; nonsense is neither
    assert on_top({}, "tools") and on_top({}, "settings") and not on_top({}, "sand") and on_top({"top_sand": "yes"}, "sand") and not on_top({"top_tools": "no"}, "tools") and not on_top({"top_sand": "maybe"}, "sand")
    assert "glow in_" not in levers({"light_in_sand": "dim", "light_dim": "0.2"})  # (these are the desktop's, not levers of Hubba's)
    plain = "map=0 -0.8 67 0.8 0 79.5\nplane=10 0 0\nstrength=0\ntaps=0\ngrid=0\nglow on=on\n"  # uncalibrated: pixel() as numbers, mirrored across (probe_flip x, the default), the glass 2 mm under the touch height of 12
    assert "map=0 0.8 67 0.8 0 79.5" in levers({"probe_flip": "none"})  # ...and not mirrored when asked
    assert "tilt=" not in levers({}) and "\ntilt=6\n" in levers({"tilt_turn": "6"}) and "\ntilt=7\n" in levers({"tilt_turn": "99"}) and "\ntilt=4\n" in levers({"tilt_turn": "x"})  # the tilt sensor's turn, when set
    assert levers({}) == "present=0.03\nsmooth=0.12\nfloor=0\n" + plain and levers({"fit_sense": "2", "fit_floor": "5"}) == "present=0.08\nsmooth=0.5\nfloor=5\n" + plain
    assert levers({"fit_sense": "9", "fit_present": "0.04", "fit_smooth": "x", "fit_floor": "-3"}) == "present=0.04\nsmooth=0.12\nfloor=0\n" + plain  # by hand; nonsense is the default
    assert levers({"probe_flip": "x", "probe_touch": "14"}, "right").endswith("map=0 0.8 67 -0.8 0 79.5\nplane=12 0 0\nstrength=0\ntaps=0\ngrid=0\nglow on=on\n")  # the other top, flipped across: pixel() again
    assert pixel(10, 20, "right", "x") == (0 * 10 + 0.8 * 20 + 67, -0.8 * 10 + 0 * 20 + 79.5)
    calibrated = levers({"probe_map": "0.1,0.79,66,0.81,-0.1,80", "probe_plane": "9.5 0.01 -0.02", "probe_strength": "6100", "probe_flip": "xy", "glow_spot": "1.5", "glow_scheme": "aim", "glow_on": "off", "track_cursor": "aim", "track_tip": "8"})
    assert calibrated.endswith("map=0.1 0.79 66 0.81 -0.1 80\nplane=9.5 0.01 -0.02\nstrength=6100\ntaps=0\ngrid=0\nglow on=off\nglow scheme=aim\nglow spot=1.5\ntrack cursor=aim\ntrack tip=8\n"), calibrated
    mapped = levers({"probe_plane": "9.5,0,0", "probe_taps": "0,0,9.5,40,0,9.9,0,50,10.1"})
    assert "strength=0\ntaps=0\ntap=0 0 9.5\ntap=40 0 9.9\ntap=0 50 10.1\ngrid=0\nglow on=on\n" in mapped, mapped  # the calibration's rests: the glass's map
    # the slide's grid: begun, its rows in lines of eight numbers, put to use; none without a plane, or if it is not whole
    grid = levers({"probe_plane": "9.5,0,0", "probe_grid": "3,2,-10,-5,10,0,0.5,1,-0.25,0,2.126"})
    assert "taps=0\ngrid=3 2 -10 -5 10\ng=0 0 0 0.5 1\ng=1 0 -0.25 0 2.13\ngrid=on\nglow on=on\n" in grid, grid
    assert "grid=0\n" in levers({"probe_grid": "3,2,-10,-5,10,0,0.5,1,-0.25,0,2.126"}) and grid_lines("3,2,-10,-5,10,0,0.5,1") == "grid=0\n" and grid_lines("x") == "grid=0\n" and grid_lines("") == "grid=0\n"
    wide = grid_lines(",".join(["21", "19", "-100", "-90", "10"] + ["-5.55"] * (21 * 19))).splitlines()
    assert wide[0] == "grid=21 19 -100 -90 10" and wide[-1] == "grid=on" and len(wide) == 2 + 19 * 3 and max(len(line) for line in wide) < 80 and wide[3] == "g=0 16 -5.55 -5.55 -5.55 -5.55 -5.55"
    assert "tap=" not in levers({"probe_taps": "0,0,9.5,40,0,9.9,0,50,10.1"}) and "tap=" not in levers({"probe_plane": "9.5,0,0", "probe_taps": "0,0,9.5,40"})  # no plane, or not whole taps: none
    # Hubba's own placing is the pointer's: the pixel as given, the touch by the height over the glass
    h = Probe({})
    assert h.feed(0, 0, 30, 1, T, px=20.4, py=99.6, height=20) == [("m", 20, 100)]
    assert h.feed(0, 0, 30, 1, T + 0.02, px=20.4, py=99.6, height=1) == [("b", True)] and h.down  # at once: Hubba has steadied it (z itself, 30, would be far above the old touch height)
    assert h.feed(0, 0, 30, 1, T + 0.04, px=60.0, py=20.0, height=1)[0] == ("m", 60, 20)  # ...and a move likewise, all of it
    # the trackball: lines as named are steps as named; Kevin's of 2026-12-19 (the line called right is up, the one called up dead)
    assert rolled("udlr", [1, 0, 0, 3]) == (3, -1) and rolled("-dlu", [9, 2, 1, 4]) == (-1, -2) and rolled("udlr", [2, 2, 5, 5]) == (0, 0)
    # the ball's glide: ten pixels across and three up are paid over five pictures, both ways at once, and the part of a pixel waits
    left, paid = [10.4, -3.0], []
    for _ in range(6):
        pay, left = glide(left, 0.5)
        paid.append(tuple(pay))
    assert paid == [(5, -1), (2, -1), (1, -1), (1, 0), (1, 0), (0, 0)] and abs(left[0] - 0.4) < 1e-9 and left[1] == 0
    ab = {}  # A, B: nothing as each goes down, a tap of OK's key or of Back's as it is let go
    assert yes_no("F1", True, ab) is None and yes_no("F1", False, ab) == ("Return", True, True) and yes_no("F2", True, ab) is None and yes_no("F2", False, ab) == ("Escape", True, True)
    assert [yes_no(*k, ab) for k in (("F1", True), ("F2", True), ("F1", False), ("F2", False))] == [None] * 4 and not ab  # the two held together: neither
    assert yes_no("F2", False, ab) is None and yes_no("F1", True, ab) is None and yes_no("F1", False, ab) == ("Return", True, True)  # let go without a press: nothing; and the next press is itself again
    assert yes_no("Return", True, ab) == ("Return", True, False) and yes_no("F3", False, ab) == ("F3", False, False)  # the others as they come
    # ...and a key is let go the way it went down, whatever is in front by then. B down in Settings (which asks for it held, as
    # F2) closes Settings; its letting go, with the list in front, is still F2's, or F2 stays down in the X server
    # the Mac skin's desktop: every app's icon while their names are whole (twenty), and past that the Light skin's folders
    few, many = ["paint", "sand", "tools"], ["a%d" % n for n in range(21)]
    assert mac_icons(few, {"Games": ["sand"], "Apps": ["paint"]}, ["tools"], None, ["Games", "Apps"]) == few and mac_icons(many[:20], {}, [], None, []) == many[:20]
    shelf = {"Games": many[:7], "Apps": many[7:15], "System": many[15:20], "Empty": [], "One": ["a20"]}
    top = mac_icons(many, shelf, ["tools", "settings"], None, ["Games", "Apps", "System", "Empty", "One"])
    assert top == ["/Games", "/Apps", "/System", "a20", "tools", "settings"]  # (a folder with nothing in it is not there, one with a single app is that app: as the list has them)
    assert mac_icons(many, shelf, ["tools"], "Apps", list(shelf)) == ["/"] + many[7:15] and mac_icons(many, shelf, [], "Gone", ["Games"]) == ["/Games"]  # in a folder: the way back, then its apps; a folder that is not there: the first desktop
    assert all(len(mac_icons(many, shelf, ["tools", "settings"], f, list(shelf))) <= 12 for f in (None, "Games", "Apps", "System"))  # (twelve is three columns of four, 34 apart: an icon with its name is 26)
    went = {}
    assert ab_key("F2", True, True, went, ab) == ("F2", True, False) and ab_key("F2", False, False, went, ab) == ("F2", False, False) and not went and not ab
    assert ab_key("F1", True, False, went, ab) is None and ab_key("F1", False, True, went, ab) == ("Return", True, True) and not went and not ab  # A down on the list: a tap as it is let go, though a window that asks is in front by then
    assert ab_key("F2", False, True, went, ab) == ("F2", False, False) and ab_key("F2", False, False, went, ab) is None  # let go with no press seen: by what is in front
    assert ab_key("a", True, False, went, ab) == ("a", True, False) and ab_key("a", False, True, went, ab) == ("a", False, False) and not went
    # A and B together, for the help: down within a quarter of a second of each other and let go after 0.4 to 2.5 s is one chord, said once at the first let go
    ch = {}
    assert [chord(*k, ch) for k in (("F1", True, 10.0), ("F2", True, 10.1), ("F2", False, 10.8), ("F1", False, 10.9))] == [False, False, True, False] and not ch
    assert [chord(*k, ch) for k in (("F2", True, 20.0), ("F1", True, 20.2), ("F1", False, 21.0), ("F2", False, 21.1))] == [False, False, True, False]
    # a game's left-right (one down a tenth before the other is up): none; pressed far apart: none; held on for the five seconds that go home: none; another key: never
    assert not any(chord(*k, ch) for k in (("F1", True, 30.0), ("F2", True, 30.1), ("F1", False, 30.2), ("F2", False, 30.6)))
    assert not any(chord(*k, ch) for k in (("F1", True, 40.0), ("F2", True, 41.0), ("F2", False, 42.0), ("F1", False, 42.1)))
    assert not any(chord(*k, ch) for k in (("F1", True, 50.0), ("F2", True, 50.0), ("F1", False, 55.5), ("F2", False, 55.6))) and not ch
    assert not chord("Return", True, 60.0, ch) and not chord("Return", False, 60.6, ch) and not chord("F1", False, 61.0, ch) and not ch  # (let go without a press: nothing)
    assert "help" in TOP and CHORD_LEAST_S < CHORD_MOST_S < 5
    # the drum's push: in an app that asks for it, one tap of its own key as it goes down and nothing as it is let go; anywhere else it is A, down and up
    assert drum_push(True, True) == ("tap", "KP_Enter") and drum_push(False, True) is None and drum_push(True, False) == drum_push(False, False) == ("as", "F1")
    assert yes_no(drum_push(True, False)[1], True, ab) is None and yes_no(drum_push(False, False)[1], False, ab) == ("Return", True, True)  # ...so there it is a tap of OK's key, as A is
    assert glide([10.4, -3.0], 0)[0] == [10, -3] and glide([0.6, -0.6], 0.5) == ([0, 0], [0.6, -0.6])  # no glide: all at once; less than a pixel: nothing yet
    assert ball_lines([[40, 0, 3, 0], [0, 38, 0, 2], [1, 0, 45, 0], [0, 4, 0, 41]]) == "udlr"
    assert ball_lines([[0, 0, 5, 40], [0, 44, 3, 0], [0, 6, 39, 2], [0, 4, 0, 5]]) == "-dlu"  # rolled right: a wobble on two lines that have their ways, and nothing else
    assert ball_lines([[0, 20, 0, 18], [0, 44, 0, 0], [0, 0, 30, 0], [0, 0, 0, 30]]) == "-dlr"  # no line made most of the roll up: none is up
    assert ball_lines([[0, 0, 0, 0]] * 4) == "----" and ball_lines([[7, 0, 0, 0]] * 4) == "----"  # nothing rolled; too few steps to go by
    # the picture turned half round (Settings' Rotation): the calibration's map becomes the other top's, the ball's lines each go the other way,
    # the tilt sensor's fall is the other way across and down the picture and the same out of it (to_picture below is ../tilt.h's); twice is no change
    as_map = lambda top: ",".join("%g" % v for c, ax, ay in [(pixel(0, 0, top, "x"), pixel(1, 0, top, "x"), pixel(0, 1, top, "x"))] for v in (ax[0] - c[0], ay[0] - c[0], c[0], ax[1] - c[1], ay[1] - c[1], c[1]))
    turned = half_turn({"probe_map": as_map("left"), "ball_map": "ruld", "tilt_turn": "7"})
    assert [float(v) for v in turned["probe_map"].split(",")] == [float(v) for v in as_map("right").split(",")] and turned["ball_map"] == "ldru" and turned["tilt_turn"] == "5"
    # the ball's lines follow the picture: as kept at the top they are right for, the other way at the other; set up at
    # the other top (`ball_top`) it is the other way about; `none` never turns; a map that is no map is the plain one
    assert BALL_TOP == "left" and ball_map_at({}, "left") == "udlr" and ball_map_at({}, "right") == "durl" and ball_map_at({"ball_map": "ruld"}, "right") == "ldru"
    assert ball_map_at({"ball_map": "ruld", "ball_top": "right"}, "right") == "ruld" and ball_map_at({"ball_map": "ruld", "ball_top": "right"}, "left") == "ldru"
    assert ball_map_at({"ball_top": "none"}, "left") == ball_map_at({"ball_top": "none"}, "right") == "udlr" and ball_map_at({"ball_map": "u-l?"}, "right") == "durl"
    assert rolled(ball_map_at({}, "left"), [3, 0, 0, 0]) == (0, -3) and rolled(ball_map_at({}, "right"), [3, 0, 0, 2]) == (-2, 3)  # (the line called up: up the picture at "left", down it at "right")
    assert half_turn({}) == {"ball_map": "durl", "tilt_turn": "6"} and half_turn({"probe_map": "x", "ball_map": "u-l?", "tilt_turn": "x"}) == {"ball_map": "durl", "tilt_turn": "6"}
    assert half_turn({**turned, "probe_map": turned["probe_map"]}) == {"probe_map": ",".join("%.10g" % float(v) for v in as_map("left").split(",")), "ball_map": "ruld", "tilt_turn": "7"}

    def to_picture(a, turn):
        x, y, z = (-a[0], a[1], -a[2]) if turn & 4 else a
        for _ in range(turn & 3):
            x, y = -y, x
        return -x, y, -z

    for lies in range(8):
        dx, dy, dz = to_picture((0.3, -0.5, 0.8), lies)
        assert to_picture((0.3, -0.5, 0.8), int(half_turn({"tilt_turn": str(lies)})["tilt_turn"])) == (-dx, -dy, dz)
    # Auto rotate: held the other way up for AUTO_S it turns, once, and not again while the new top's reading is on its way; flat, a shake, no sensor or a chip that misreads turn nothing
    way = {"top": "right", "at": -9.0, "other": 0.0}
    assert "dock again" not in levers({}) and "dock again=30\n" in levers({"probe_rezero_again": "30"}) and "dock again=0\n" in levers({"probe_rezero_again": "-5"})  # ...and how often after the first (2026-12-27)
    assert "dock rezero" not in levers({}) and "dock rezero=0\n" in levers({"probe_rezero": "0"}) and "dock rezero=45\n" in levers({"probe_rezero": "45"})  # the holder's zero by itself: Hubba's own unless the setting says
    # Off after: only past the time, never at 0, never with a computer on the socket (a charger's states do not count)
    assert socket_says(["not attached\n", "configured\n"]) == "configured" and socket_says(["configured\n"]) == "configured" and socket_says(["not attached\n", "default\n"]) == "" and socket_says([]) == ""
    assert off_now(3600, 3601, "not attached") and off_now(3600, 3601, "") and off_now(900, 901, "powered") and not off_now(3600, 3599, "not attached")
    assert not off_now(0, 1e9, "not attached") and not off_now(3600, 1e9, "configured") and not off_now(3600, 3600, "")
    # Sleep after: past the time and not at 0; desk mode keeps it up only with a computer on the socket; the board's off comes that much later
    assert sleep_now(600, 601, "", True) and sleep_now(600, 601, "configured", False) and not sleep_now(600, 601, "configured", True) and not sleep_now(600, 599, "", False) and not sleep_now(0, 1e9, "", False)
    assert off_after_sleep(600, 3600) == 4200 and off_after_sleep(0, 3600) == 3600 and off_after_sleep(600, 0) == 0
    # The clicker's relays: as they come; a setting's word; a word that is none of the four is as it comes. The line for
    # Hubba has all five, under its 80 letters, and a kind that was changed is played after it (not one turned off, not
    # at the first telling); told the same again, nothing is said
    as_it_comes = {**CLICK_RELAYS, "long": CLICK_LONG, "short": CLICK_SHORT, "fast": CLICK_FAST}
    assert click_relays({}) == as_it_comes and click_relays({"click_tap": "both", "click_step": "loud", "click_short": "0"}) == {**as_it_comes, "tap": "both"} and CLICK_RELAYS["tap"] == "main"
    # "softer" is a word as the other four; its length is said first and plays nothing; changed, it is heard once, on "softer"
    assert click_relays({"click_roll": "softer", "click_short": "6"}) == {**as_it_comes, "roll": "softer", "short": "6"} and CLICK_SHORT in CLICK_SHORTS and "softer" not in CLICK_RELAYS.values()
    assert click_lines(as_it_comes, None) == ["click long 12", "click short 3", "click fast 6", "click relays a=both b=both step=main drum=both roll=off ball=both tap=main", "click relays ask=main"]
    assert click_lines({**as_it_comes, "roll": "softer"}, as_it_comes)[-2:] == ["click relays ask=main", "click roll"] and click_lines({**as_it_comes, "short": "2"}, as_it_comes) == ["click long 12", "click short 2"] + click_lines(as_it_comes, None)[2:] + ["click softer 14"]
    # the lengths' wider range (2026-12-27): 1 to 60 for both, Kevin's own 6 and 3 among them; the fast roll's more, 0 for none, said with them and playing nothing
    assert CLICK_SHORTS == CLICK_LONGS and {"1", "3", "6", "20", "60"} <= set(CLICK_LONGS) and "0" not in CLICK_LONGS and click_relays({"click_long": "6", "click_short": "40"})["long"] == "6" and click_relays({"click_short": "40"})["short"] == "40"
    assert click_relays({"click_fast": "0"})["fast"] == "0" and click_relays({"click_fast": "99"})["fast"] == CLICK_FAST and CLICK_FAST in CLICK_FASTS
    assert click_lines({**as_it_comes, "fast": "10"}, as_it_comes) == ["click long 12", "click short 3", "click fast 10"] + click_lines(as_it_comes, None)[3:]
    # "soft" has its length likewise: a word of the row's, else as it comes; changed, it is heard once, on "soft"
    assert click_relays({"click_long": "20"})["long"] == "20" and click_relays({"click_long": "22"})["long"] == CLICK_LONG and CLICK_LONG in CLICK_LONGS and int(CLICK_LONG) > 2 * int(CLICK_SHORT)
    assert click_lines({**as_it_comes, "long": "20"}, as_it_comes) == ["click long 20", "click short 3"] + click_lines(as_it_comes, None)[2:] + ["click soft 14"]
    assert click_lines(as_it_comes, dict(as_it_comes)) == []
    assert click_lines(CLICK_RELAYS, None) == ["click relays a=both b=both step=main drum=both roll=off ball=both tap=main", "click relays ask=main"] and "soft" not in CLICK_RELAYS.values()
    assert click_lines({**CLICK_RELAYS, "b": "soft", "ask": "off"}, CLICK_RELAYS) == ["click relays a=both b=soft step=main drum=both roll=off ball=both tap=main", "click relays ask=off", "click b"] and click_lines(CLICK_RELAYS, dict(CLICK_RELAYS)) == []
    many = click_lines({"kind%d" % n: "both" for n in range(12)}, None)  # more kinds than a line holds: more lines, each under 80 letters, every kind once
    assert len(many) > 1 and all(line.startswith("click relays ") and len(line) < 80 for line in many) and " ".join(many).count("=both") == 12  # (no lengths given: none said)
    # The case's button: a tap (down and up in one read) is one press and no hold; down and still down two seconds on is
    # the power-off, not before, not once it is let go, and the keyboard's repeat (2) is nothing
    assert button(None, [1, 0], 10.0) == (None, 1, False) and button(None, [1], 10.0) == (10.0, 1, False) and button(None, [], 99.0) == (None, 0, False)
    assert button(10.0, [], 11.9) == (10.0, 0, False) and button(10.0, [], 12.0) == (10.0, 0, True) and button(10.0, [2], 12.5) == (10.0, 0, True)
    assert button(10.0, [0], 12.5) == (None, 0, False) and button(10.0, [0, 1], 12.5) == (12.5, 1, False) and button(10.0, [], 10.5, 0.5)[2]
    # ...and moved: nothing at the first look or with no sensor, nothing for the rest's own wander, a lean of five degrees once, measured from where it lay
    lay = (0.03, -0.10, -1.03)
    assert moved_from(None, lay) == (False, lay) and moved_from(lay, None) == (False, lay) and moved_from(lay, (0.035, -0.105, -1.028)) == (False, lay)
    assert moved_from(lay, (0.12, -0.10, -1.02)) == (True, (0.12, -0.10, -1.02)) and moved_from(lay, (0.07, -0.10, -1.03))[0] is False and moved_from((0.07, -0.10, -1.03), (0.12, -0.10, -1.03))[0] is False
    assert moved_from(lay, (0.07, -0.10, -1.03), 0.03)[0] is True  # (the setting's knob)
    from buttons import read_controls
    table = "drum\tP1.34 P1.35\tB C\t3 clicks\nOK\tP2.10\topen\t\n(those three)\t\t\t2 presses\nclicker\tP2.30\tout\t11 clicks\nA\tP2.01\topen\t4 presses\nball up\tP2.03\tlow\t1 steps\ntilt\tP2.09 P2.11\tMPU-9250 at 0x68: down is +0.03 -0.10 -1.03 g\t0 shakes\n"
    assert uses(read_controls(table)) == 10 and uses(read_controls(table.replace("11 clicks", "99 clicks"))) == 10 and uses(read_controls(table.replace("3 clicks", "4 clicks"))) == 11 and uses({}) == 0
    assert auto_top(way, (0, 0.7, -0.7), 10.0) == "right" and auto_top(way, (0, 0, -1.03), 10.2) == "right" and auto_top(way, None, 10.4) == "right" and auto_top(way, (0, -1.6, 0), 10.6) == "right"
    assert auto_top(way, (0.1, -0.7, -0.7), 11.0) == "right" and auto_top(way, (0, 0.7, -0.7), 11.3) == "right" and auto_top(way, (0, -0.7, -0.7), 11.4) == "right" and way["other"] == 11.4  # a shake: begun again
    assert auto_top(way, (0, -0.7, -0.7), 12.0) == "right" and auto_top(way, (0, -0.9, -0.3), 12.2) == "left" and way == {"top": "left", "at": 12.2, "other": 0.0}
    assert auto_top(way, (0, -0.9, -0.3), 12.3) == "left" and auto_top(way, (0, -0.9, -0.3), 13.5) == "left" and auto_top(way, (0, -0.9, -0.3), 13.8) == "left" and auto_top(way, (0, -0.9, -0.3), 14.6) == "right"  # (were the sensor never turned with it: once every AUTO_REST + AUTO_S, no faster)
    # ...and never while the app in front holds the top (Sand, Motion): turned over for seconds it stays; the app left, it turns AUTO_S after, not at once
    way = {"top": "left", "at": -9.0, "other": 0.0}
    assert all(auto_top(way, (0, -0.9, -0.3), t, hold=True) == "left" for t in (20.0, 20.5, 21.0, 25.0)) and way["other"] == 0.0
    assert auto_top(way, (0, -0.9, -0.3), 25.2) == "left" and auto_top(way, (0, -0.9, -0.3), 25.8) == "left" and auto_top(way, (0, -0.9, -0.3), 26.0) == "right"
    # a button held alone for a second and a half is a zero asked for, once; let go sooner it is nothing; the two together never; and the held key's letting go is then no yes or cancel
    h = {}
    assert zero_hold("F2", True, 10.0, h) is None and zero_hold(None, False, 11.4, h) is None and zero_hold(None, False, 11.5, h) == "F2" and zero_hold(None, False, 12.0, h) is None
    assert zero_hold("F2", False, 12.5, h) is None and h == {} and zero_hold("F1", True, 20.0, h) is None and zero_hold("F1", False, 21.0, h) is None and zero_hold(None, False, 22.0, h) is None
    zero_hold("F1", True, 30.0, h), zero_hold("F2", True, 30.1, h)
    assert zero_hold(None, False, 33.0, h) is None and zero_hold("F2", False, 33.1, h) is None and zero_hold(None, False, 35.0, h) is None  # (one of the two let go: the other, still down, is not alone in this press)
    zero_hold("F1", False, 35.1, h)
    assert h == {} and zero_hold("F1", True, 40.0, h) is None and zero_hold(None, False, 41.6, h) == "F1" and zero_hold("F1", False, 42.0, h) is None
    assert zero_hold("F2", True, 50.0, h) is None and zero_hold("F2", False, 51.7, h) == "F2" and h == {}  # (nobody looked at the clock meanwhile: its letting go says it)
    y = {}
    assert yes_no("F2", True, y) is None and y == {"F2": False}
    spent("F2", y)
    assert yes_no("F2", False, y) is None and yes_no("F1", True, y) is None and yes_no("F1", False, y) == ("Return", True, True)
    print("probe.py: all of it passed")


if __name__ == "__main__":
    check()
