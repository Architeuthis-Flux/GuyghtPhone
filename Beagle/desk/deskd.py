#!/usr/bin/env python3
"""The desktop's own program (README.md): the mouse and keys, the magnet probe as a mouse,
the on-screen keyboard, and what starts the apps.

Mouse and keys reach the X server from three places:
  - a USB keyboard or mouse on the board's host port (any /dev/input/event*, as they come
    and go);
  - the computer, over the USB serial port: tools/desk.py sends "hid ..." lines, Hubba hands
    what follows "hid " to the socket /run/hubba/input (Beagle/desk.h). A line holds events
    separated by ";":
        m X Y      the pointer to X, Y of the 135 x 160 screen
        r DX DY    the pointer moved by so much
        b N 1|0    button N (1 left, 2 middle, 3 right, 4 and 5 the wheel) down or up
        k NAME 1|0 a key down or up, by its X name (a, Return, Shift_L, F1) or 0x and its number
        kbd        the on-screen keyboard shown, or put away
  - the magnet probe: Hubba itself writes its fit of the magnet to the same socket, fifty
    times a second, as "f X Y Z OK ERROR" (mm; probe.py makes pointer moves and presses of it, and
    says what the settings are). What comes of it is kept in /run/hubba/pointer, for the
    Diagnostics app.

While Hubba's patterns have the panel (the file /run/hubba/desk is gone: the Hubba app does
that) nothing is passed on to X. The keys work Hubba instead (AWAY, below): a left click or
the space bar is the next pattern, the arrows, Enter and Backspace are the knob and buttons
of its on-screen menu, and Escape or another mouse button brings the desktop back. The
probe: a tap is the next pattern, a touch held a second brings the desktop back.

The on-screen keyboard is a window of this program's that never has the keyboard focus:
what is tapped on it goes to the app that has. The small tab in the bottom right corner
shows it and puts it away.

Two skins (skin= in ~/.guyghtos):
  mac    mlvwm draws the windows and the menu bar; this program adds the icons, the files
         apps/NAME.xpm beside the programs apps/NAME, down the right-hand side. A click
         chooses one, a click on the chosen one starts it.
  light  after the Light Phone: black, white words, no icons. The apps are a list, a tap
         starts one, it fills the screen under a status line, and a tap on that line closes
         it. No window manager runs: this program places the windows and gives the newest
         the keys. The colour is Jumperless's.
"""
import collections, glob, math, os, re, select, signal, socket, struct, subprocess, sys, time
from Xlib import X, XK, display, error
from Xlib.ext import xtest

from battery import LOW, Battery, low
from probe import ab_key, auto_top, ball_map_at, button, chord, click_lines, click_relays, DEAF_S, DRUM_PUSH, drum_push, glide, half_turn, kept_levers, levers, light_in, mac_icons, moved_from, MOVED_G, off_after_sleep, off_now, on_top, Probe, rolled, sleep_now, socket_says, spent, uses, zero_hold
from buttons import any_held, held_long, read_controls

RUN = os.environ.get("HUBBA_RUN", "/run/hubba")
HERE = os.path.dirname(os.path.abspath(__file__))
FLAG, SAY, SOCK = RUN + "/desk", RUN + "/say", RUN + "/input"
SETTINGS = os.environ.get("DESK_SETTINGS") or os.path.expanduser("~/.guyghtos")
TOP = os.environ.get("DESK_TOP", "left")  # the picture's top as the desktop began, Settings' Rotation: the one the settings' map, ball lines and tilt are kept for
# ...and the top it has NOW, which Auto rotate (rotate_auto=on) turns by the tilt sensor, live: probe.py's auto_top
way = {"top": TOP, "at": -9.0, "other": 0.0, "auto": False, "next": 0.0, "case": "none"}
# The ball, the drum, A and B are on the case, and the picture turns on the panel. From 12-19 this program turned
# the ball's lines and the drum for the other top; on 2026-12-26 Kevin, with Auto rotate on: "make sure to invert the
# ball and drum when the panel is inverted. A and B should actually stay in the same place"; "up should always be
# relative to the shown display, even when auto rotate is on"; then, at the turned top, "the ball is still inverted
# right now" and "the ball is correct in one orientation and not in the other, it's not flipping". It WAS flipping
# (read off the live pointer: at the turned top six steps of the up line took it 12 down), so that day the turn was
# taken out altogether, which left it inverted at the other top instead.
# THE BALL IS TURNED WITH THE PICTURE AGAIN since 2026-12-27 (Kevin, a day of it never turned: "we need to have the
# trackball invert with the display"). `ball_top` (probe.py's BALL_TOP as it comes: "left") is the picture's top the
# ball's lines are RIGHT at, and they go the other way while the picture's top is the other one (probe.py:
# ball_map_at), by Rotation or by Auto rotate. That it is "left" is HIS HAND'S WORD: I first took "right" from the
# log (on the 26th he had it inverted at "right" while this turned it there) and pushed that at 13:04; asked, he
# rolled it and the pointer went the wrong way. With "right" the ball is right at both tops or wrong at both, so
# wrong is "left" whichever way up it lay: "left" since 18:00, and his own Ball set-up minutes later wrote the
# same. The log could not have said: it fits neither. Settings' Ball set-up keeps the top it was run at as `ball_top` beside the map it found.
# `ball_top=none`: never turned. Wrong at BOTH tops is this the wrong way about (or Ball turn 2/4).
# The DRUM is as it was: never turned, unless `controls_top` is `left` or `right`, the picture's top its clicks are
# wired for (TURNED, here; until 12-27 that setting turned the ball as well). A and B are never changed. The tilt's
# lie and the wand's map are another matter: they are turned as before, for the top they are kept for (TOP).
# ponytail: a computer's mouse wheel comes the same way as the drum and is turned with it.
TURNED = {("b", "4"): "5", ("b", "5"): "4"}
def number(text, default, base=None):  # a setting that should be a number: what it says, or the default if it says something else
    try:
        return int(text, base) if base else float(text)
    except ValueError:
        return default


MOUSE = number(os.environ.get("DESK_MOUSE", "4"), 4.0) or 4.0  # a USB mouse's counts to one pixel: the screen is 135 across
LIGHT = os.environ.get("DESK_SKIN", "mac") == "light"
BACKGROUND = 0 if LIGHT else number(os.environ.get("DESK_COLOUR", "336699"), 0x336699, 16)
# the letters of the Jumperless wordmark, left to right
RAINBOW = [0xED1C24, 0xEC008C, 0x92278F, 0x2E5BFF, 0x00AEEF, 0x00A651, 0x8DC63F, 0xFFF200, 0xF7941D, 0xF15A22]

d = display.Display()
d.set_error_handler(lambda *_: None)  # (a window gone between its event and the answer to it is no news)
screen = d.screen()
root, W, H, DEPTH = screen.root, screen.width_in_pixels, screen.height_in_pixels, screen.root_depth
d.xfixes_query_version()  # (XFIXES is asked for before its first use: arrow(), below)
pos = [W // 2, H // 2]


def font(*names):  # the first of them the server has
    for name in names:
        if d.list_fonts(name, 1):
            return d.open_font(name)


widths = {}  # (asking the server is a round trip: once for each text)


def width(f, text):
    if (f.id, text) not in widths:
        widths[f.id, text] = f.query_text_extents(text.encode("latin-1")).overall_width
    return widths[f.id, text]


def window(x, y, w, h, colour, events):  # one of this program's own: the window manager leaves it alone
    return root.create_window(x, y, w, h, 0, DEPTH, X.InputOutput, X.CopyFromParent, background_pixel=colour, override_redirect=True, event_mask=events)


def read_settings():
    out = {}
    try:
        for line in open(SETTINGS, errors="replace"):
            name, eq, value = line.strip().partition("=")
            if eq and not name.startswith("#"):
                out[name] = value
    except OSError:
        pass
    return out


def flag_text():  # the `desk` file: how bright, which edge is the top, the contrast (Beagle/desk.h reads it ten times a second)
    s = read_settings()
    return f"{s.get('level', '4096')} {way['top']} {s.get('contrast', '100')} {s.get('fps', '60')}\n"


def desk_on():
    with open(FLAG, "w") as f:
        f.write(flag_text())


def whole(path, text):  # a file written whole: beside, and renamed
    try:
        with open(path + ".new", "w") as f:
            f.write(text)
        os.replace(path + ".new", path)
    except OSError:
        pass  # (the folder is full, or the file is another user's: this program goes on without it)


def say(line):  # a line for Hubba (../desk.h: said). Added to the file, not written over it: a line must not cost one that is waiting there
    try:
        with open(SAY, "a") as f:
            f.write(line + "\n")
    except OSError:
        pass


def click(kind):  # the clicker (../click.h)
    say("click " + kind)


IN_HAND_S = 1.0  # a fit of the wand this short a while ago: it is in a hand over the glass


def held_zero(key, tracked_at, now):
    """A or B has been held alone for a second and a half (probe.py: zero_hold; Kevin, 2026-12-28: "make holding a
    button for 1.5 seconds rezero the probe (unless its very clearly being held)"): a new zero of the wand's
    sensors, as Settings' Re-zero row asks one, and a long click to say so. Not while the wand is plainly in a hand
    over the glass (a fit within IN_HAND_S: its field would be in the zero): then two short clicks and nothing
    else. Either way the button's letting go is no yes and no cancel."""
    spent(key)
    if now - tracked_at < IN_HAND_S:
        say("click 8 70 8")
        print("zero by a held button: not taken, the wand is over the glass", flush=True)
    else:
        say("fit zero"), say("click 70")
        print("zero by a held button", flush=True)


REINIT_EVERY_S = 60.0
REINIT_IDLE_S = float(os.environ.get("DESK_REINIT_IDLE", "0"))  # ...and so often with the picture at rest: 0, never (the setting `reinit_idle` says otherwise: the main loop)
hold = {"look": 0.0, "since": None}  # the buttons, for a hold of five seconds: when Hubba's table is next read, and held_long()'s clock
reinit_at = [-REINIT_EVERY_S]


def reinit(must=False):
    """The panel's chips set up again (Hubba's "re-init panel"), so that one gone wrong shows right again (Kevin,
    2026-12-18: "occasionally when switching pages so any errors can clear"). Asked for when what shows changes
    anyway (an app begun or left, a folder): the picture jumps for a frame then, where nobody sees it. A minute
    apart at the least, unless it must."""
    now = time.monotonic()
    if idle["asleep"]:
        return  # (to Hubba "re-init panel" is "panel on" too, for A and B held with this program hung: what changes behind a panel that is out must not bring it back)
    if must or now - reinit_at[0] >= REINIT_EVERY_S:
        reinit_at[0] = now
        say("re-init panel")


# Hubba's patterns have the panel: what a press does then, by X key code or mouse button.
# The on-screen menu's knob and buttons are Hubba's keys j k J K l h (../../src/osd.h).
AWAY = {("k", 65): "next", ("b", 1): "next",  # the space bar, a left click
        ("k", 111): "osd k", ("k", 116): "osd j",  # up, down: the knob, a click
        ("k", 112): "osd K", ("k", 117): "osd J",  # page up, page down: ten clicks
        ("k", 36): "osd l", ("k", 114): "osd l", ("k", 104): "osd l",  # Enter, right, the keypad's Enter (the drum's own push: ../toy.h): the knob pressed
        ("k", 22): "osd h", ("k", 113): "osd h",  # Backspace, left: the back button
        ("k", 9): "desk", ("b", 2): "desk", ("b", 3): "desk",  # Escape, the other mouse buttons: the desktop again
        ("k", 67): "desk", ("k", 68): "desk"}  # F1, F2 (a keyboard's: the A and B buttons come as Enter and Escape, probe.py's yes_no)


def away(kind, what):  # True if Hubba's patterns have the panel: the press does not reach X
    if os.path.exists(FLAG):
        return False
    todo = AWAY.get((kind, what))
    if todo == "desk":
        desk_on()
    elif todo:
        say(todo)
    return True


arrow_shown, glow_on = True, True  # the pointer's arrow is in the X picture; the probe's light is on (the setting glow_on)


def arrow(show):
    """The pointer's arrow in the X picture, or out of it. Where the probe is, Hubba draws the
    probe's light (../fit.cpp) in its place; the arrow is the mouse's."""
    global arrow_shown
    if show != arrow_shown:
        (root.xfixes_show_cursor if show else root.xfixes_hide_cursor)()
        arrow_shown = show


ARROW_RESTS_S = 3.0  # Kevin, 2026-12-26: "hide the mouse cursor after not moving for a bit". The arrow goes when the pointer has stood this long, and is back at its next move
arrow_moved = [time.monotonic()]


def move(x, y, by_probe=False):
    arrow_moved[0] = time.monotonic()
    arrow(not (by_probe and glow_on and lit[0] != "off"))  # (with no light the arrow is the probe's too; an app that wants neither hides the arrow over its window, as 3 Body does)
    pos[:] = [min(max(int(x), 0), W - 1), min(max(int(y), 0), H - 1)]
    if os.path.exists(FLAG):
        xtest.fake_input(d, X.MotionNotify, x=pos[0], y=pos[1])


# Three hands mark things: the ball (the arrow), the probe (its light) and the drum (the mark steps). The last one
# used has it (Kevin, 2026-12-20: "a sensible state machine that makes the 3 ways of highlighting take over from each
# other, when we use the drum or probe, the cursor should hide, and when we move the cursor after highlighting with
# the probe or drum, the cursor should start from the highlighted item or where it was if nothing was highlighted").
# The drum hides the arrow and steps from what is marked; a list takes the unseen pointer to the thing it marks
# (listapp.py: middle(); the first list here: home_control); the ball then goes on from where the pointer IS.
# The probe takes the pointer back only by MOVING: TAKE_PX from where the sensors had a magnet when the ball or the
# drum took it. A magnet that stays put does not hold the pointer against them, nor click, nor count as somebody
# being there: the probe lying where the fit still finds it, a magnet left on the glass, or a field of the thing's
# own (2026-12-20: two sensors by a corner read 0.5 mT that was no probe, and the pointer stood in that corner).
hand = ["ball"]
TAKE_PX = 8
probe_at, probe_left = [None], [None]  # where the probe's pointer last was; and where it was when another hand took the pointer (None: nowhere yet)
# The way INTO the holder is not pointing (Kevin, 2026-12-20: "ignore (for highlighting at least) the probe being
# brought up to the slot and sliding it in"). Nothing can tell it from pointing while it is under way; when Hubba
# says the probe is in ("dock 1": the holder's field matched, fit.cpp), what it did to the pointer is undone: the
# pointer goes back to where the probe last RESTED (REST_PX for REST_S) away from where the way in left it, if that
# was within BACK_S, and the arrow stays out of sight until the ball moves.
REST_PX, REST_S, NEAR_PX, BACK_S = 4, 0.35, 30, 8.0
rests = collections.deque(maxlen=6)  # (x, y, until when): the probe's rests, the newest last
from_probe_at = [-100.0]  # when the ball last took the pointer from the probe: the probe's magnet going into the holder trips the ball's Hall switches (Hubba stops most of those steps: fit.h, fit_holder_busy), so a ball that took it in the last 2.5 s before "dock 1" was the way in too
rest = [None, 0.0]  # where the probe's pointer is staying, and since when


def back_to(rests, here, now):
    """-> the place the pointer goes back to when the probe has gone into its holder, or None: the newest rest
    that is not near where the pointer is now (the way in ends there) and is not older than BACK_S."""
    return next(((x, y) for x, y, until in reversed(rests) if max(abs(x - here[0]), abs(y - here[1])) > NEAR_PX and now - until <= BACK_S), None)


assert back_to([(10, 10, 1.0), (60, 80, 5.0), (3, 150, 6.5)], (0, 140), 7.0) == (60, 80) and back_to([(60, 80, 5.0)], (0, 140), 14.0) is None and back_to([], (0, 0), 1.0) is None and back_to([(10, 130, 6.0)], (0, 140), 7.0) is None


def ball_takes():
    if hand[0] != "ball":
        if hand[0] == "probe":
            from_probe_at[0] = time.monotonic()
        hand[0], probe_left[0] = "ball", probe_at[0]
        try:
            at = root.query_pointer()
            pos[:] = [min(max(at.root_x, 0), W - 1), min(max(at.root_y, 0), H - 1)]
        except error.XError:
            pass


held = set()  # what was pressed while the desktop showed: its release goes through whatever shows by then


def press(kind, what, down):
    if down and (idle["asleep"] or time.monotonic() - idle["woke"] < WOKE_S):
        return  # the panel is out, or only just back and not showing yet: the press that wakes it does nothing else (A is Return to whatever the dark desktop had under it)
    if down and away(kind, what):
        return
    if not down and (kind, what) not in held:
        return  # the release of a press that never reached X
    (held.add if down else held.discard)((kind, what))
    xtest.fake_input(d, {("b", 1): X.ButtonPress, ("b", 0): X.ButtonRelease, ("k", 1): X.KeyPress, ("k", 0): X.KeyRelease}[kind, int(down)], what)


# Nobody at it: after `dream_after` seconds with no probe, mouse, key or control, the app `dream` is started (a
# quiet, mostly dark picture over whatever shows; it goes by itself at the first move or key). 0: never.
# And after `off_after` seconds of the same (0: never; counted from the last of those, not from the dream's start) the
# board powers itself off: Hubba does it, being root ("power off" in the `say` file). Not with a computer on the USB
# socket (probe.py: off_now).
# Between the two, since 2026-12-26, it SLEEPS: after `sleep_after` seconds of the same the panel is put out ("panel
# off" in the `say` file: its supply's relay, the board stays up), and the first use brings it back ("panel on") with
# the dream ended. `off_after` counts from there. Use is all of the above and, for these two clocks, the device moved
# (the tilt sensor: probe.py, moved_from) and any control Hubba keeps to itself while a pattern has the panel (the
# drum in its menu: probe.py, uses). Those two do not end a dream: a bump of the bench leaves the patterns showing.
# `desk_mode` (off; on: with a computer on the socket it does not sleep either. Off is the default against his "by
# default it should always be on when it's ... plugged in": the panel is fed by the cells, and the night he said it,
# a computer on the socket and his dream showing, they ran flat). The line's menu (the Light skin:
# a tap on the line with no app open; the Mac skin: Special) changes the three for this run only: `this_run`.
idle = {"after": 300.0, "since": time.monotonic(), "dream": None, "app": "dream", "proc": None, "off": 3600.0, "last": time.monotonic(), "reinit": REINIT_IDLE_S,
        "sleep": 600.0, "desk": False, "low": LOW, "asleep": False, "slept": 0.0, "woke": -9.0, "said": 0.0, "key": -99.0, "told": -99.0, "deaf": 0.0, "resay": 0.0, "asked": 0.0, "moved": MOVED_G, "rest": None, "uses": None, "down": None, "clicks": None}  # (dream: the quiet picture's window while it shows; app: what dreams, the setting `dream`; proc: that app, if it is another, while it runs)


WOKE_S = 1.5  # just woken, no press is passed on for this long: the panel has its supply a second later, and its chips' set-up after that
this_run = {}  # sleep_after, off_after, desk_mode as the line's menu has them for this run (timers(), below)
SLEEPS = ["0", "60", "300", "600", "1800", "3600"]  # the menu's steps for Sleep after, and Settings' (settings.py has the same list)
OFFS = ["0", "900", "1800", "3600", "7200"]  # ...and for Off after
SPAN = {"0": "never", "60": "1 min", "300": "5 min", "600": "10 min", "900": "15 min", "1800": "30 min", "3600": "1 h", "7200": "2 h"}


def timers(s=None):
    """The three settings of sleep and off, as the file has them and the menu has changed them for this run."""
    s = dict(read_settings() if s is None else s, **this_run)
    idle["sleep"] = max(number(s.get("sleep_after", "600"), 600.0), 0.0)
    idle["off"] = max(number(s.get("off_after", "3600"), 3600.0), 0.0)
    idle["desk"] = s.get("desk_mode", "off") == "on"
    idle["moved"] = number(s.get("moved_g", str(MOVED_G)), MOVED_G) or MOVED_G
    idle["low"] = max(number(s.get("cells_low", str(LOW)), LOW), 0.0)
    return s


def sleep(asleep, now=None, why=""):
    """The panel put out, or brought back (Hubba does it: ../board/link.h, panel_sleep). A line in the journal each
    time, with what did it: a night of wakings by nobody is read off there."""
    if asleep != idle["asleep"]:
        now = time.monotonic() if now is None else now
        print("%s: %s" % ("asleep" if asleep else "awake after %.0f s" % (now - idle["slept"]), why or "a use"), flush=True)
        idle["asleep"], idle["slept"], idle["said"] = asleep, now, now
        if not asleep:
            idle["woke"] = now
        idle["deaf"] = now + DEAF_S if asleep else 0.0
        idle["resay"] = now + 1.5  # (said twice: Hubba unlinks the `say` file as it reads it, and a line written into a file just read is lost. A "panel off" lost is the panel left on all night; and chips given their supply have wanted their set-up twice before: HANDOFF.md, the 12:42 day)
        say("panel off" if asleep else "panel on")


def step_this_run(name, to=None):
    """The line's menu: a setting's next step, or the one named, for this run only (Kevin, 2026-12-25: "setting from
    the menu bar only changes this run, in the settings it's the persistent default")."""
    steps = {"sleep_after": SLEEPS, "off_after": OFFS, "desk_mode": ["on", "off"]}.get(name)
    if steps and to in (None, *steps):
        was = timers().get(name, {"sleep_after": "600", "off_after": "3600", "desk_mode": "off"}[name])
        this_run[name] = to or (steps[(steps.index(was) + 1) % len(steps)] if was in steps else steps[0])
        timers()


def sleep_now_asked():
    """The menu's "Sleep now": whatever the clocks and the socket say."""
    someone("the menu's Sleep now")  # (awake first, if it was asleep: then this is a plain sleep, deaf for its first seconds)
    sleep(True, why="the menu's Sleep now")


def there(now, why):
    """Someone is at it in a way that ends no dream: the device moved, or a control Hubba kept to itself."""
    if idle["asleep"]:
        someone(why)
    else:
        idle["since"] = idle["last"] = now
        if now - idle["told"] > 60.0:  # (a line a minute at the most: a tilt reading that wanders, or a count that creeps, shows here as what keeps it from sleeping)
            idle["told"] = now
            print("at it: " + why, flush=True)


def someone(why=""):
    idle["since"] = idle["last"] = time.monotonic()
    if idle["asleep"]:
        if idle["last"] < idle["deaf"]:
            return  # (just put to sleep: probe.py, DEAF_S)
        sleep(False, why=why)
    if idle["proc"]:  # an app that was started as the dream (the setting `dream`): it does not go by itself, as the quiet picture does
        try:
            os.killpg(idle["proc"].pid, signal.SIGTERM)  # (it and whatever it started: it began a session of its own)
        except OSError:
            pass
        idle["proc"] = None


def dream():
    """Nobody has been at it for `dream_after`: the app the setting `dream` names. The quiet picture (apps/dream) is
    started as any app is and ends itself at the first move; any other is this program's to end, when someone comes
    (someone(), above). So anything in apps/ can be dreamt: Kevin, 2026-12-13, "so we can dream other things"."""
    name = idle["app"] if os.path.exists(HERE + "/apps/" + idle["app"]) else "dream"
    if name == "dream" or name in STAYS:  # (one that stays is an app like any other from here on: it is for whoever comes, and has its own way out)
        return start(name)
    reinit()  # (the picture changes anyway: start() does the same for the quiet picture)
    try:
        idle["proc"] = subprocess.Popen([HERE + "/apps/" + name], env=dict(os.environ, DESK=HERE, HUBBA_DREAM="1"), start_new_session=True, stdin=subprocess.DEVNULL,
                                        preexec_fn=lambda: signal.signal(signal.SIGCHLD, signal.SIG_DFL))
    except OSError:
        idle["proc"] = None


STAYS = ("glow",)  # apps that, dreamt, are not ended when someone comes (each sees to it itself that there is one of it)
ball = {"turn": 0, "speed": 1.0, "owed": [0.0, 0.0], "map": "udlr", "glide": 0.5, "at": 0.0, "asked": [None, 0.0, False], "key": False}  # the trackball: quarter turns of its lines to the picture's (`ball_turn`), pixels a step (`ball_speed`), the pixels still owed, how much of them each picture keeps back (`ball_glide`), when the next are paid; the window last asked whether it takes the ball as keys, when, and its answer (ball_ours); its last press went as a key (ball_push)
NO_DWELL = d.intern_atom("_HUBBA_NO_DWELL")
GLOW = d.intern_atom("_HUBBA_GLOW")  # on an app's window: what the app wants of the probe's light while it has the screen, 0 none, 1 dim (probe.py: light_in)
lit = ["full"]  # the probe's light just now: "full", "dim" or "off", as the app that has the screen has it (see_light)
kept = {}  # the settings as last read
BRIGHT = "0.7"  # ponytail: the light's own brightness where the settings have none (Testolomew's default, probeLedDefaultStyle). If that changes, a light dimmed for an app comes back at this until Settings' LEDs page sets one
NO_ARROW = d.intern_atom("_HUBBA_NO_ARROW")  # on an app's window that has the whole screen: this program's arrow is not shown over it (Glow: its own way out shows in a corner when the pointer comes there)
OWN_AB = d.intern_atom("_HUBBA_OWN_AB")  # on the app's window in front: the A and B buttons come as F1 and F2, held, and not as yes and cancel (buttons.py: a test page tells the five buttons apart)
DRUM_KEYS = d.intern_atom("_HUBBA_DRUM_KEYS")  # on an app's window: the drum's clicks come as the keys Up and Down, which go to the app in front wherever the pointer is (listapp.py); without it, as the wheel, to the window under the pointer
BOTH_HANDS = d.intern_atom("_HUBBA_BOTH_HANDS")  # on an app's window: the drum does not take the pointer from the wand there (Bricks for two: Kevin, 2026-12-26, "one with wand and the other with the drum"; else the wand's paddle stood until the wand had moved TAKE_PX)
OWN_PUSH = d.intern_atom("_HUBBA_DRUM_PUSH")  # on an app's window: the drum's own push comes as a tap of the key KP_Enter, and not as the A button (probe.py: drum_push; Sand, Paint and the kit's apps take the icon the drum's mark is on)
NO_CORNER = d.intern_atom("_HUBBA_NO_CORNER")  # on an app's window: the corner's arrow does nothing just now (calibrate.py's slide: the tip goes over the corner as over all the glass, pressing)
NO_TURN = d.intern_atom("_HUBBA_NO_TURN")  # on the window of the app that has the screen: Auto rotate does not turn the picture while it does (probe.py: auto_top's hold; Sand and Motion, which are tilted on purpose)
BALL_KEYS = d.intern_atom("_HUBBA_BALL_KEYS")  # on the window of the app that has the screen: the ball is not the pointer there. Its steps come as taps of the keypad's arrows (KP_Left, KP_Right, KP_Up, KP_Down, one a step) and its press as a tap of the keypad's middle key (KP_Begin), to the window that has the keys, and the pointer stays the probe's (paint.py: the colour wheel, while the canvas shows); without it the ball moves the pointer and its press is the left button, as ever


def no_dwell():
    """Whether the window under the pointer, or one it lies in, asks for no hold-to-click: a canvas
    (paint.py sets the property), where a probe held still would plant a dot."""
    win = root
    try:
        for _ in range(8):  # (windows in windows: the manager's frame, the app's, a part of it)
            if win.get_full_property(NO_DWELL, X.AnyPropertyType):
                return True
            win = win.query_pointer().child
            if not win:
                break
    except error.XError:
        pass  # (it went while it was being asked)
    return False


def home(all_the_way=False):
    """Back held (../toy.h): out of whatever shows. Hubba's patterns: the desktop again. An app: it
    is cut off, as the Light skin's line does it (Escape, a tap of Back, is the polite way).
    all_the_way (A and B held, "main": Kevin, 2026-12-18): every app, the folder and the keyboard too,
    back to the first list. (Hubba itself has the panel's set-up written again then.)"""
    if not os.path.exists(FLAG):
        return desk_on()
    try:
        if all_the_way and keys["shown"]:
            show_keys(False)
        if LIGHT:
            for win, _, _ in (apps if all_the_way else apps[-1:]):
                win.kill_client()
            if light["folder"] and (all_the_way or not apps):
                go(None)
        elif full:
            full[-1].kill_client()
        else:
            focus = d.get_input_focus().focus  # (with no app in front the keys are the window manager's own unnamed window: not that one)
            if not isinstance(focus, int) and focus.id != root.id and focus.id not in icons and focus.id not in (keys_win.id, tab_win.id) and focus.get_wm_name():
                focus.kill_client()
        if not LIGHT and all_the_way and mac["folder"]:
            open_folder(None)  # (the Mac skin's folder too: "main" is back to the first desktop)
    except error.XError:
        pass


def home_control(kind, what, down):
    """The drum and the buttons on the Light skin's list of apps, where no app has the keys (Kevin, 2026-12-18: every
    button does something on every screen): the drum and Next move the mark a word down, the drum the other way a
    word up; OK, or A, or the drum's push (KP_Enter: Kevin, 2026-12-25, "another okay button"), starts the marked
    one; Back, or B, leaves a folder. -> whether it was one of these going down (it then goes no further)."""
    if not (LIGHT and os.path.exists(FLAG)) or apps or idle["dream"] or keys["shown"]:
        return False
    step = {("b", "5"): 1, ("k", "F3"): 1, ("k", "Tab"): 1, ("k", "Down"): 1, ("b", "4"): -1, ("k", "Up"): -1}.get((kind, what), 0)
    if not down or (not step and (kind, what) not in (("k", "Return"), ("k", "KP_Enter"), ("k", "Escape"))):
        return False  # (a release goes on to press(), which lets through only the release of a press that reached X: A and B held in an app, the app then left by "main", are let go here)
    listed, was = the_list(), light["under"]
    if step:
        light["under"] = (was + step) % len(listed) if 0 <= was < len(listed) else 0 if step > 0 else len(listed) - 1
        draw_home({was, light["under"]})
        LIST_TOP, ITEM_H = rows_of(len(listed))
        home_win.warp_pointer(W // 2, LIST_TOP + light["under"] * ITEM_H + ITEM_H // 2)  # (the unseen pointer onto the marked word: the ball goes on from there)
    elif what in ("Return", "KP_Enter") and 0 <= was < len(listed):
        folder = light["folder"]
        light["struck"] = (was, time.monotonic() + 0.6)
        draw_home({was})
        d.flush()
        listed[was][1]()
        if light["folder"] != folder:  # into a folder, or out of one: the mark on its first word
            light["under"] = 0
            draw_home()
    elif what == "Escape" and light["folder"]:
        go(None)
        light["under"] = 0
        draw_home()
    return True


def pay_ball(now):
    """The pointer gets a share of what the ball still owes it, a picture apart: a glide, not a jump (probe.py: glide).
    From a roll's own line, and from the main loop while anything is owed."""
    if now < ball["at"]:
        return
    pay, ball["owed"] = glide(ball["owed"], ball["glide"])
    if pay[0] or pay[1]:
        ball["at"] = now + 0.022  # (Hubba shows 45 pictures a second at the most)
        move(pos[0] + pay[0], pos[1] + pay[1])
        d.flush()  # (from the main loop nothing else may speak to X for a second: the last pixel would wait that long)


def ball_as(own, dx, dy):
    """The ball's steps, dx across and dy down the picture, where the app that has the screen asks for the ball as
    keys (own: its window's _HUBBA_BALL_KEYS) -> the keys to tap, one a step: the keypad's arrows, which are
    neither a keyboard's arrows nor the drum's Up and Down (DRUM_KEYS). None everywhere else: the steps are the
    pointer's, as ever. (The steps as ../toy.h counts them, a fast roll's for more, after `ball_map` and
    `ball_turn`; not times `ball_speed`, which is pixels, and not glided.)"""
    if not own:
        return None
    return ["KP_Right" if dx > 0 else "KP_Left"] * abs(round(dx)) + ["KP_Down" if dy > 0 else "KP_Up"] * abs(round(dy))


assert ball_as(True, 2.0, -1.0) == ["KP_Right", "KP_Right", "KP_Up"] and ball_as(True, -5, 3) == ["KP_Left"] * 5 + ["KP_Down"] * 3 and ball_as(True, 0, 0) == [] and ball_as(False, 2, -1) is None and ball_as(None, 2, -1) is None


def ball_ours(now):
    """Whether the app that has the screen (see_light's: any app in the Light skin, one with the whole screen in
    the Mac skin) asks for the ball as keys: only while the desktop shows, and not under the quiet picture, which
    goes at the pointer's first move. The window is asked a fifth of a second apart at the most: a roll is a line
    every 4 ms, an asking is a round trip to the server, and every other app's pointer would wait for each."""
    win = apps[-1][0] if LIGHT and apps else full[-1] if not LIGHT and full else None
    if win is None or idle["dream"] or not os.path.exists(FLAG):
        return False
    if ball["asked"][0] != win.id or not 0 <= now - ball["asked"][1] <= 0.2:
        ball["asked"] = [win.id, now, wants(win, BALL_KEYS)]
    return ball["asked"][2]


def ball_push(down, now):
    """The ball's press ("b 1 1", "b 1 0": ../toy.h) where the app that has the screen asks for the ball as keys: a
    tap of the keypad's middle key as it goes down (never held: a held key repeats), nothing as it is let go, and
    the pointer's button neither time: the wand may be holding that down in a stroke, which the ball's letting go
    would end. -> whether it was taken so; if not it is the left button, as ever.
    ponytail: the computer's mouse button (tools/desk.py) comes as the same line and is taken the same way: over
    such an app a click from the computer does not draw. ../toy.h would have to name the ball's press for the two
    to be told apart."""
    if down:
        code = ball_ours(now) and d.keysym_to_keycode(XK.string_to_keysym("KP_Begin"))
        ball["key"] = bool(code)
        if code:
            press("k", code, True), press("k", code, False)
    return ball["key"]


def from_computer(text):
    for event in text.split(";"):
        w = event.split()
        try:
            if way["case"] in ("left", "right") and way["top"] != way["case"] and len(w) > 1:
                w[1] = TURNED.get((w[0], w[1]), w[1])
            if len(w) > 2 and w[0] == "k" and w[1] == DRUM_PUSH:  # the drum's own push: a tap of its own key where the app in front asks for one, and the A button everywhere else
                does = drum_push(w[2] == "1", bool(apps) and os.path.exists(FLAG) and wants(apps[-1][0], OWN_PUSH))
                if does is None:
                    continue
                if does[0] == "as":
                    w[1] = does[1]
                elif code := d.keysym_to_keycode(XK.string_to_keysym(does[1])):
                    someone()
                    press("k", code, True), press("k", code, False)
                    continue
                else:
                    continue
            if len(w) > 2 and w[0] == "k" and w[1] in ("F1", "F2"):  # A and B together: the help (the line itself goes on below: each button's press and letting go is still its own)
                if w[2] == "1" and not ab["down"]:  # the first of them down: what has the screen NOW is what the help is for (B's own press may be a window's Back, and by the letting go that window is gone)
                    ab["front"] = (apps[-1][1] if LIGHT and apps else "", bool(apps) and wants(apps[-1][0], OWN_AB))
                (ab["down"].add if w[2] == "1" else ab["down"].discard)(w[1])
                if chord(w[1], w[2] == "1", time.monotonic()):
                    help_here(*ab["front"])
                if (key := zero_hold(w[1], w[2] == "1", time.monotonic())) and not (apps and wants(apps[-1][0], OWN_AB)):  # (one of them held alone: a zero, when the clock below says it has been long enough; here only if that look came too late, at its letting go)
                    held_zero(key, probe.ok_at, time.monotonic())
            if w and w[0] in ("sleep", "step"):  # the line's menu, from outside this program (the Mac skin's Special: `desk/tell`)
                sleep_now_asked() if w[0] == "sleep" else step_this_run(*w[1:3])
                continue
            if w and w[0] != "f":
                someone("the socket's line \"%s\"" % event[:24])  # (the probe's own lines say so in from_probe, when a magnet is there)
            if w[0] == "f":
                from_probe(float(w[1]), float(w[2]), float(w[3]), w[4] == "1", float(w[5]) if len(w) > 5 else 0.0, *(float(v) for v in w[6:9] if len(w) >= 9))
            elif w[0] == "m":
                move(float(w[1]), float(w[2]))
            elif w[0] == "r":
                ball_takes()
                move(pos[0] + float(w[1]), pos[1] + float(w[2]))
            elif w[0] in ("ball", "roll"):  # the trackball (../toy.h): turned and scaled as the settings say. "ball DX DY" is steps across and down;
                if w[0] == "roll":           # "roll U D L R" is each line's steps, and `ball_map` says which way each line really is
                    dx, dy = rolled(ball["map"], [float(v) for v in w[1:5]])
                else:
                    dx, dy = float(w[1]), float(w[2])
                for _ in range(ball["turn"]):
                    dx, dy = -dy, dx
                taps = ball_as(ball_ours(time.monotonic()), dx, dy)
                if taps is not None and all(codes := [d.keysym_to_keycode(XK.string_to_keysym(name)) for name in taps]):  # the app that has the screen takes the ball as keys (BALL_KEYS): the ball does not take the pointer, nor move it. (A server whose keys have no keypad: the pointer, as ever)
                    for code in codes:
                        press("k", code, True), press("k", code, False)
                    continue
                ball_takes()
                ball["owed"] = [ball["owed"][0] + dx * ball["speed"], ball["owed"][1] + dy * ball["speed"]]
                pay_ball(time.monotonic())
            elif w[0] == "dock":  # Hubba: the probe has gone into its holder (1), or come out of it (0)
                if w[1] == "1":
                    now = time.monotonic()
                    if (hand[0] == "probe" or (hand[0] == "ball" and now - from_probe_at[0] < 2.5)) and (to := back_to(rests, pos, now)) is not None:
                        move(*to)
                    hand[0], probe_left[0] = "dock", probe_at[0]
                    rests.clear()
                    rest[:] = [None, 0.0]
                    arrow(False)
            elif w[0] == "home":
                home()
            elif w[0] == "main":
                home(True)
            elif w[0] == "b":
                drum = w[1] in ("4", "5") and w[2] == "1"
                front = apps[-1][0] if LIGHT and apps else full[-1] if not LIGHT and full else None  # (the app that has the screen, as ball_ours has it)
                if drum and not (front is not None and wants(front, BOTH_HANDS)):
                    hand[0], probe_left[0] = "drum", probe_at[0]
                    arrow(False)
                if home_control("b", w[1], w[2] == "1"):
                    pass
                elif drum and apps and wants(apps[-1][0], DRUM_KEYS) and (code := d.keysym_to_keycode(XK.XK_Down if w[1] == "5" else XK.XK_Up)):
                    press("k", code, True), press("k", code, False)
                elif w[1] == "1" and ball_push(w[2] == "1", time.monotonic()):
                    pass  # (the ball's press where the app that has the screen takes the ball as keys)
                else:
                    press("b", int(w[1]), w[2] == "1")
            elif w[0] == "k" and (key := ab_key(w[1], w[2] == "1", bool(apps) and wants(apps[-1][0], OWN_AB))):  # (A and B come as OK's key and Back's, a tap; held, as F1 and F2, where the window in front asks; let go the way each went down: probe.py)
                name, down, tap = key
                sym = int(name, 16) if name.startswith("0x") else XK.string_to_keysym(name)
                if not home_control("k", name, down) and (code := d.keysym_to_keycode(sym)):
                    press("k", code, down)
                    if tap:
                        press("k", code, False)
            elif w[0] == "kbd":
                if keys["shown"] or not taken():  # (not over an app that has the whole screen: it would cover a game's paddle, and its own tab is away)
                    show_keys(not keys["shown"])
        except (IndexError, ValueError, OverflowError):
            pass  # a line cut short, or a number that is none (inf): the next one is whole


# ---- the magnet probe (probe.py) ----
probe = Probe(read_settings(), TOP)
settings_time = pointer_time = 0.0
settings_looked = False  # look_at_settings() has been through once: this program's start is over
probe_away = None  # when the probe came down while Hubba's patterns had the panel


def from_probe(x, y, z, ok, error, px=None, py=None, height=None):
    global pointer_time
    now = time.monotonic()
    probe_does(probe.feed(x, y, z, ok, now, error, px, py, height), now)  # (somebody is there when it moves the pointer or presses: probe_does)
    if now - pointer_time >= 0.1:
        pointer_time = now
        whole(RUN + "/pointer", probe.line(ok))


def probe_does(events, now):
    global probe_away
    for e in events:
        if e[0] == "m":
            probe_at[0] = (e[1], e[2])
            if hand[0] != "probe" and probe_left[0] is not None and max(abs(e[1] - probe_left[0][0]), abs(e[2] - probe_left[0][1])) < TAKE_PX:
                continue  # (still where it was when the ball or the drum took the pointer)
            hand[0] = "probe"
            someone("the probe moved to %d %d" % (e[1], e[2]))
            if rest[0] is None or max(abs(e[1] - rest[0][0]), abs(e[2] - rest[0][1])) > REST_PX:  # it has left where it was staying: a rest, if it stayed long enough
                if rest[0] is not None and now - rest[1] >= REST_S:
                    rests.append((*rest[0], now))
                rest[:] = [(e[1], e[2]), now]
            move(e[1], e[2], True)
        elif hand[0] != "probe" and os.path.exists(FLAG) and (e[0] == "click" or e[1]):
            pass  # (a magnet that has not taken the pointer back does not click or press; a release still goes through)
        elif e[0] == "click":
            if os.path.exists(FLAG) and not no_dwell():  # (a probe left lying on the panel does not step through the patterns; nor does one held over a canvas dot it)
                press("b", 1, True), press("b", 1, False), click("tap")
        elif os.path.exists(FLAG) or ("b", 1) in held:
            press("b", 1, e[1])
            if e[1]:
                someone()
                click("tap")
        elif e[1]:
            probe_away = now
        elif probe_away is not None:  # up again over Hubba's patterns: a tap, or a touch held
            desk_on() if now - probe_away >= 1.0 else say("next")
            probe_away = None


def hand_levers():
    """The fit's levers, for Hubba (it reads the file when it is a new one): the settings', and over them what
    the app that has the screen wants of the probe's light. Its brightness and boost are always said, so that a
    light dimmed for one app is its own again for the next."""
    s = dict(kept)
    s.setdefault("glow_bright", BRIGHT), s.setdefault("glow_boost", "1")
    if lit[0] == "off":
        s["glow_on"] = "off"
    elif lit[0] == "dim":  # so much of its own brightness, its boost as it is
        try:
            s["glow_bright"] = "%g" % min(1.0, max(0.05, float(s["glow_bright"]) * float(s.get("light_dim", "0.2"))))
        except ValueError:
            s["glow_bright"] = "0.15"
    whole(RUN + "/fit", levers(s, way["top"]) + kept_levers(s))  # (...and what the tilt chip's calibrations found, from their own files: probe.py)


def usb_now():
    """What the board's USB device ports say: "configured" with a computer on one (probe.py: socket_says)."""
    try:
        return socket_says([open(p).read() for p in glob.glob(os.environ.get("DESK_UDC", "/sys/class/udc/*/state"))])  # (DESK_UDC: a check's stand-in for the sockets' files)
    except OSError:
        return ""  # (it cannot be read: as no computer)


def tilt_down():
    """The tilt sensor's `down` in g as Hubba last wrote it, or None with no sensor answering."""
    try:
        if time.time() - os.stat(RUN + "/tilt").st_mtime > 1.0:
            raise OSError  # (Hubba writes it 25 times a second while the chip answers)
        down = [float(v) for v in open(RUN + "/tilt").read().split()[:3]]
    except (OSError, ValueError):
        return None
    return down if len(down) == 3 else None


def auto_turn(now):
    """Auto rotate: the picture's top by the tilt sensor (probe.py: auto_top). A turn is live: the `desk` file's word,
    the levers and the ball's lines for that top (look_at_settings), and no app is ended."""
    global settings_time
    if not way["auto"] or now < way["next"] or not os.path.exists(FLAG):  # (a pattern has the panel: Hubba keeps the top it had, so this does too)
        return
    way["next"] = now + 0.2
    was = way["top"]
    front = apps[-1][0] if LIGHT and apps else full[-1] if not LIGHT and full else None  # (the app that has the screen, as ball_ours has it; under the quiet picture nobody holds anything)
    if auto_top(way, tilt_down(), now, hold=front is not None and not idle["dream"] and wants(front, NO_TURN)) != was:
        probe.top = way["top"]
        settings_time = None
        look_at_settings()


def see_light():
    """What the app that has the screen wants of the probe's light (any app in the Light skin; in the Mac skin
    one that takes the whole screen): the levers anew when that is other than it was."""
    win, name = (apps[-1][0], apps[-1][1]) if LIGHT and apps else (full[-1], None) if not LIGHT and full else (None, None)
    mode = "full"
    if win is not None:
        try:
            asked = win.get_full_property(GLOW, X.AnyPropertyType)
            mode = light_in(kept, re.sub(r"[^a-z0-9]", "", (name or win.get_wm_name() or "").lower()), {0: "off", 1: "dim"}.get(asked.value[0]) if asked else None)
        except (error.XError, IndexError):
            pass  # (it went while it was being asked)
    if mode != lit[0]:
        lit[0] = mode
        hand_levers()


def tell_clicks(again=False):
    """Which relay plays each kind of click (the settings click_KIND; probe.py: click_relays), said to Hubba when it is
    not what Hubba was last told, with a click of each kind changed. again: said whatever was told. Hubba keeps it
    only until it stops, and this program does not see Hubba begin again: so it is said once a minute as well (the
    main loop, with "key ours"). ponytail: for up to that minute after Hubba alone was begun again the relays are
    click.h's own, which are these settings' defaults. A file Hubba reads at its start, if that ever shows."""
    now = click_relays(kept)
    for line in click_lines(now, None if again else idle["clicks"]):
        say(line)
    idle["clicks"] = now


KEPT_FILES = [os.environ.get(name) or os.path.expanduser("~/" + file) for name, file in (("HUBBA_COMPASS", ".guyghtos-compass"), ("HUBBA_IRON", ".guyghtos-iron"), ("HUBBA_LEVEL", ".guyghtos-level"))]  # probe.py's kept_levers reads them


def look_at_settings():  # as soon as the file changes, no restart: the probe's, the brightness and contrast, the desktop's colour
    global settings_time, settings_looked, BACKGROUND, glow_on
    first, settings_looked = not settings_looked, True  # this program's start: the `desk` file is `session`'s until the desktop is ready (it holds the panel dark till then)
    try:
        changed = os.stat(SETTINGS).st_mtime
    except OSError:
        changed = 0.0
    for kept_file in KEPT_FILES:  # (the tilt chip's calibrations are handed over with the settings: a new one is a change too)
        try:
            changed = (changed, os.stat(kept_file).st_mtime)
        except OSError:
            changed = (changed, 0.0)
    if changed == settings_time:
        return
    settings_time = changed
    s = read_settings()
    way["auto"] = s.get("rotate_auto", "off") == "on"
    if not way["auto"]:
        way["top"] = probe.top = TOP  # (turned off: the top the desktop began with)
    turned = half_turn(s)  # the picture the other way up than a setting is kept for: turned with it, here and for Hubba
    if way["top"] != TOP:  # (the wand's map: kept for Rotation's top)
        s.update({k: v for k, v in turned.items() if k == "probe_map"})
    if way["top"] != TOP:  # (the tilt's lie, as before)
        s["tilt_turn"] = turned["tilt_turn"]
    way["case"] = s.get("controls_top", "none")
    tops = {k: v for k, v in kept.items() if k.startswith("top_")}
    kept.clear(), kept.update(s)
    if not LIGHT and icons and tops != {k: v for k, v in s.items() if k.startswith("top_")}:
        open_folder(mac["folder"])  # (Settings' "Top menu" changed on the Mac skin: the icons as it now says, where until 2026-12-30 they followed only at the next folder opened)
    probe.set(s)
    tell_clicks()  # (Settings' Clicks: a relay changed is said at once, and its click played on it)
    glow_on = s.get("glow_on", "on") != "off"
    try:
        ball["turn"], ball["speed"] = int(s.get("ball_turn", "0")) % 4, min(max(float(s.get("ball_speed", "1")), 0.1), 10.0)
        ball["glide"] = min(max(float(s.get("ball_glide", "0.5")), 0.0), 0.9)
    except ValueError:
        ball["turn"], ball["speed"], ball["glide"] = 0, 1.0, 0.5
    ball["map"] = ball_map_at(s, way["top"])  # (right at `ball_top`, each line the other way at the other top)
    idle["after"] = max(number(s.get("dream_after", "300"), 300.0), 0.0)
    timers(s)
    idle["reinit"] = max(number(s.get("reinit_idle", str(REINIT_IDLE_S)), REINIT_IDLE_S), 0.0)
    idle["app"] = s.get("dream", "dream") if re.fullmatch(r"[\w.-]+", s.get("dream", "dream")) else "dream"  # (a name in apps/, nothing with a path in it)
    if not glow_on:
        arrow(True)
    hand_levers()
    see_light()  # (light_in_APP may be what changed)
    if LIGHT and not first:
        draw_home()  # (and what stands on the first list)
    if os.path.exists(FLAG) and not first:  # (not while Hubba's patterns have the panel: the file is what brings the desktop back)
        whole(FLAG, flag_text())
    try:
        colour = int(s.get("colour", "336699"), 16)
    except ValueError:
        return
    if not LIGHT and colour != BACKGROUND:  # the mac skin's desktop, and the icons that stand on it
        BACKGROUND = colour
        for win in [root] + [icon[0] for icon in icons.values()]:
            win.change_attributes(background_pixel=colour)
            win.clear_area()
        for icon in icons.values():
            draw_icon(*icon)


# ---- USB keyboards and mice: the kernel's input events, read as they are ----
EVENT = struct.Struct("llHHi")  # seconds, microseconds, type, code, value
EV_SYN, EV_KEY, EV_REL = 0, 1, 2
KEY_POWER = 116  # the board's power key (tps65219-pwrbutton), which the case's one button presses


def power_button():
    """The case's button, pressed: asleep, it wakes; awake, it sleeps (Kevin, 2026-12-26: "when I hit the power button
    to turn it off, it still doesn't turn back on"). Until that day a press with the board up was logind's clean
    power-off, and with the cell on the board's own pin nothing starts it again but the button held 0.6 s. Now the
    button is the panel's: off for the hand is the sleep, back in a second at the next press, and the board itself
    powers off by `off_after` (or Settings' Power off) as before. logind is kept from the key by Hubba while this
    program says "key ours" (the main loop, once a minute): if this program dies, the key is logind's again within
    three minutes. Held eight seconds the button cuts the supply in the power chip, whatever any program does.
    HELD two seconds it is the full shut down (Kevin, the same day: "how do we do a full shut down"; probe.py's
    button, the main loop): the press itself has slept or woken the panel by then, as any press does, the clicker
    says the hold has been taken, and the board powers off as by Settings' Power off. The button starts it again."""
    if idle["asleep"]:
        idle["deaf"] = 0.0  # (his own button: no waiting out the first seconds of a sleep)
        someone("the power button")
    else:
        idle["since"] = idle["last"] = time.monotonic()
        sleep(True, why="the power button")


def power_off(why):
    """The board powered off, cleanly: Hubba does it, being root (../desk.h, "power off"; the system's last step then
    tells the power chip, first-run/pmic-off, and the button held half a second starts it again). A line in the journal."""
    print("power off: " + why, flush=True)
    click("ask")
    say("power off")


BUTTONS = {0x110: 1, 0x111: 3, 0x112: 2}  # left, right, middle
devices, part = {}, {}  # fd -> its path; fd -> the fraction of a pixel a mouse still owes [x, y]


def look_for_devices():
    for path in glob.glob("/dev/input/event*"):
        if path not in devices.values():
            try:
                fd = os.open(path, os.O_RDONLY | os.O_NONBLOCK)
                devices[fd], part[fd] = path, [0.0, 0.0]
            except OSError:
                pass  # not ours to read, or gone again


def from_device(fd):
    try:
        data = os.read(fd, EVENT.size * 64)
    except BlockingIOError:
        return
    except OSError:
        data = b""
    if not data:  # unplugged
        os.close(fd)
        del devices[fd], part[fd]
        return
    events = [EVENT.unpack_from(data, at)[2:] for at in range(0, len(data) - EVENT.size + 1, EVENT.size)]
    if any(kind == EV_KEY and code == KEY_POWER for kind, code, value in events):  # the case's button: this program's own (power_button), never a key for X
        idle["down"], presses, _ = button(idle["down"], [value for kind, code, value in events if kind == EV_KEY and code == KEY_POWER], time.monotonic())
        for _ in range(presses):
            power_button()
        return
    someone()
    for kind, code, value in events:
        if kind == EV_REL and code in (0, 1):
            part[fd][code] += value / MOUSE
        elif kind == EV_REL and code == 8 and value:  # the wheel: buttons 4 and 5, a click each
            n = 4 if value > 0 else 5
            press("b", n, True), press("b", n, False)
        elif kind == EV_SYN and (abs(part[fd][0]) >= 1 or abs(part[fd][1]) >= 1):
            dx, dy = int(part[fd][0]), int(part[fd][1])
            part[fd][0] -= dx
            part[fd][1] -= dy
            move(pos[0] + dx, pos[1] + dy)
        elif kind == EV_KEY and code in BUTTONS and value < 2:
            press("b", BUTTONS[code], value == 1)
        elif kind == EV_KEY and code < 248 and value < 2:  # (2 is the keyboard repeating: X repeats by itself)
            press("k", code + 8, value == 1)  # an X key code is the kernel's plus 8


# ---- pictures and starting apps ----
def read_xpm(path):  # -> width, height, rows of 0xRRGGBB (None: see-through)
    rows = re.findall(r'"([^"]*)"', open(path).read())
    w, h, n, cpp = (int(v) for v in rows[0].split()[:4])
    colour = {}
    for r in rows[1 : 1 + n]:
        spec = r[cpp:].split()
        c = spec[spec.index("c") + 1]
        colour[r[:cpp]] = None if c.lower() == "none" else number(c[1:7], 0, 16)  # (a colour by name, not #RRGGBB: black)
    return w, h, [[colour[r[i : i + cpp]] for i in range(0, w * cpp, cpp)] for r in rows[1 + n : 1 + n + h]]


def put_picture(win, picture, x, y, behind):
    w, h, rows = picture
    win.put_image(gc, x, y, w, h, X.ZPixmap, DEPTH, 0, b"".join(struct.pack("<I", behind if p is None else p) for row in rows for p in row))


started = {}  # an app's name -> when it was last started


WARM = ("settings", "files", "diagnostics", "paint", "bricks", "dream", "3body", "glow", "tools", "motion", "buttons")  # the Python apps: warm.py (its APPS) starts them as copies of itself, a tenth of the time
warm = None


def warm_app(name):  # the name to warm.py, which is begun if it is not there -> whether it was given it
    global warm
    try:
        if warm is None or warm.poll() is not None:
            warm = subprocess.Popen([sys.executable, HERE + "/warm.py"], env=dict(os.environ, DESK=HERE), stdin=subprocess.PIPE, start_new_session=True)
        warm.stdin.write((name + "\n").encode()), warm.stdin.flush()
        return True
    except OSError:
        warm = None
        return False


def start(name, *words):  # (words: what the app is begun with: Help's page, help_here())
    now = time.monotonic()
    if now - started.get(name, -1e9) < 4:
        return  # (an app takes a second or three to show itself: a tap again meanwhile is not a second one. In the Light skin its window coming ends the wait: light_event)
    started[name] = now
    reinit()
    if name in WARM and not words and warm_app(name):
        return
    try:
        subprocess.Popen([HERE + "/apps/" + name, *words], env=dict(os.environ, DESK=HERE), start_new_session=True, stdin=subprocess.DEVNULL,
                         preexec_fn=lambda: signal.signal(signal.SIGCHLD, signal.SIG_DFL))  # (the app waits for its own children as usual)
    except OSError:
        pass  # (a picture in apps/ with no program beside it, or one that cannot be run: nothing starts, and this program goes on)


ab = {"down": set(), "front": ("", False)}  # A's and B's keys that are down; what had the screen as the first of them went down: (its window's name, whether it takes A and B as they are held)


def help_here(name, own):
    """A and B pressed together and let go (probe.py: chord): the help page of the app that had the screen as the
    first of the two went down, on top of it (help.py; its "< Back", B or the line is the app again), or the list
    of pages where no app had it. Kevin, 2026-12-27: "allow the user to read it as a help menu from within the
    game". Not over the help itself, the quiet picture or a dark panel. And not over a window that takes A and B
    as they are held (own: Settings, the Buttons page): there B going down is already its Back, or its row, before
    the two are known to be together, so the two together are nothing more there, and their pages are in Help's
    list. ponytail: the Light skin knows the app in front by its window's name; on the Mac skin it is the list of
    pages every time."""
    if idle["asleep"] or idle["dream"] or not os.path.exists(FLAG) or name == "Help" or own:
        return
    start("help", *([name] if name else []))


small = font("5x7")
gc = root.create_gc(font=small, foreground=0xFFFFFF, background=BACKGROUND)


def text(win, f, colour, x, y, s):
    gc.change(font=f, foreground=colour)
    win.draw_text(gc, x, y, s.encode("latin-1", "replace"))


# ---- the on-screen keyboard ----
KEY_W, KEY_H, KEYS_LEFT = 13, 12, 2
KEYS_H = 4 * KEY_H + 1
NAMES = {"-": "minus", "=": "equal", "[": "bracketleft", "]": "bracketright", "\\": "backslash", ";": "semicolon", "'": "apostrophe",
         "`": "grave", "/": "slash", ",": "comma", ".": "period", "|": "bar", "~": "asciitilde"}


def row(chars):
    return [(c, c, 1) for c in chars]


def last_row(other):  # (label, what it is, how many keys wide)
    return [(other, "layer", 2), ("ctl", "Control_L", 2), ("", "space", 2), ("left", "Left", 1), ("down", "Down", 1), ("up", "Up", 1), ("right", "Right", 1)]


LAYERS = [[row("qwertyuiop"), row("asdfghjkl") + [("bs", "BackSpace", 1)], [("sh", "Shift_L", 1)] + row("zxcvbnm.") + [("ret", "Return", 1)], last_row("123")],
          [row("1234567890"), row("-=[]\\;'`/") + [("bs", "BackSpace", 1)],
           [("sh", "Shift_L", 1), ("esc", "Escape", 2), ("tab", "Tab", 2)] + row(",.|~") + [("ret", "Return", 1)], last_row("abc")]]
PAPER, INK, FACE = (0, 0xFFFFFF, 0) if LIGHT else (0x999999, 0, 0xEEEEEE)  # behind the keys, their letters, their faces
key_font = font("-adobe-helvetica-medium-r-normal--11-*-*-*-p-*-iso8859-1", "6x10") if LIGHT else font("6x10")
keys = {"shown": False, "layer": 0, "Shift_L": False, "Control_L": False, "down": None, "sent": None}
ALL = X.ExposureMask | X.ButtonPressMask | X.ButtonReleaseMask | X.VisibilityChangeMask  # (visibility: they come back to the top when a window covers them)
keys_win = window(0, H - KEYS_H, W, KEYS_H, PAPER, ALL)
tab_win = window(W - 15, H - 9, 15, 9, PAPER, ALL)


def key_boxes():  # -> (key, x, y, width) for each key of the layer showing
    for r, line in enumerate(LAYERS[keys["layer"]]):
        x = KEYS_LEFT
        for key in line:
            yield key, x, 1 + r * KEY_H, key[2] * KEY_W
            x += key[2] * KEY_W


def draw_keys(only=None):  # all of them, or the one that was pressed or let go
    if not only:
        keys_win.clear_area()
    for key, x, y, w in key_boxes():
        if only and key is not only:
            continue
        label, what = key[0], key[1]
        lit = key is keys["down"] or (what in ("Shift_L", "Control_L") and keys[what])  # pressed, or a Shift or Ctrl waiting for its key
        ink, face = (FACE, INK) if lit else (INK, FACE)
        gc.change(foreground=face)
        keys_win.fill_rectangle(gc, x, y, w - 1, KEY_H - 1)
        gc.change(foreground=ink)
        cx, cy = x + w // 2 - 1, y + KEY_H // 2 - 1
        if label == "bs":
            keys_win.poly_line(gc, X.CoordModeOrigin, [(cx + 3, cy), (cx - 3, cy), (cx - 1, cy - 2), (cx - 3, cy), (cx - 1, cy + 2)])
        elif label == "ret":
            keys_win.poly_line(gc, X.CoordModeOrigin, [(cx + 3, cy - 3), (cx + 3, cy + 1), (cx - 3, cy + 1), (cx - 1, cy - 1), (cx - 3, cy + 1), (cx - 1, cy + 3)])
        elif label == "sh":
            keys_win.poly_line(gc, X.CoordModeOrigin, [(cx, cy - 4), (cx + 4, cy), (cx + 2, cy), (cx + 2, cy + 3), (cx - 2, cy + 3), (cx - 2, cy), (cx - 4, cy), (cx, cy - 4)])
        elif label in ("left", "right", "up", "down"):
            a, b = {"left": (-1, 0), "right": (1, 0), "up": (0, -1), "down": (0, 1)}[label]
            keys_win.fill_poly(gc, X.Convex, X.CoordModeOrigin, [(cx + 3 * a, cy + 3 * b), (cx - 2 * a + 3 * b, cy - 2 * b + 3 * a), (cx - 2 * a - 3 * b, cy - 2 * b - 3 * a)])
        elif len(label) == 1:
            shown = label.upper() if keys["Shift_L"] else label
            text(keys_win, key_font, ink, x + (w - 1 - width(key_font, shown)) // 2, y + KEY_H - 3, shown)
        elif label:
            text(keys_win, small, ink, x + (w - 1 - width(small, label)) // 2, y + KEY_H - 4, label)


def draw_tab():  # a little keyboard
    tab_win.clear_area()
    gc.change(foreground=INK)
    tab_win.rectangle(gc, 1, 1, 12, 6)
    tab_win.poly_point(gc, X.CoordModeOrigin, [(x, y) for y in (3, 5) for x in range(3, 12, 2)])


def show_keys(shown):
    keys["shown"] = shown
    (keys_win.map if shown else keys_win.unmap)()
    tab_win.configure(y=H - 9 - (KEYS_H if shown else 0), stack_mode=X.Above)
    if shown:
        keys_win.configure(stack_mode=X.Above)
    if LIGHT:
        place_apps()


def key_code(name):  # -> the key's X code, and whether Shift makes it
    sym = XK.string_to_keysym(NAMES.get(name, name))
    return next(((code, index == 1) for code, index in d.keysym_to_keycodes(sym) if index < 2), (0, False))


def key_down(at_x, at_y):
    for key, x, y, w in key_boxes():
        if x <= at_x < x + w and y <= at_y < y + KEY_H:
            what = key[1]
            if what == "layer":
                keys["layer"] ^= 1
            elif what in ("Shift_L", "Control_L"):
                keys[what] = not keys[what]
            else:  # the key, inside the Shift or Ctrl that was waiting for it
                code, shifted = key_code(what)
                with_these = [key_code(m)[0] for m in ("Shift_L", "Control_L") if keys[m] or (m == "Shift_L" and shifted)]
                for c in with_these + [code]:
                    xtest.fake_input(d, X.KeyPress, c)
                for c in [code] + with_these[::-1]:  # ...and let go at once: the server repeats a key held half a second, and a probe is slow to lift (a long touch on esc left one app and then the next)
                    xtest.fake_input(d, X.KeyRelease, c)
                latched = keys["Shift_L"] or keys["Control_L"]
                keys.update(down=key, sent=None, Shift_L=False, Control_L=False)  # (down: for the look only, until the touch lifts)
                return draw_keys(None if latched else key)
            return draw_keys()


def key_up():
    for c in keys["sent"] or []:
        xtest.fake_input(d, X.KeyRelease, c)
    was, keys["down"], keys["sent"] = keys["down"], None, None
    if was:
        draw_keys(was)


# ---- the Mac skin: the icons ----
ICON_H, ICON_TOP, FONT_W = 26, 23, 5
icon_grid = {"columns": 3, "w": W // 3}  # make_icons() sets it: three columns, four once there are more apps than three hold with their names
SHORT = {"diagnostics": "diag", "testolomew": "testolo"}  # a name for a column too narrow for the whole one (four columns: eight of the small letters)
tiny = font("-misc-fixed-medium-r-normal--6-60-75-75-c-40-iso8859-1", "4x6", "5x7")  # the 4x6 letters, for a name the 5x7 ones would run into its neighbours' with ("diagnostics", "testolomew", "settings")
icons = {}  # window id -> [window, name, picture, chosen]


def draw_icon(win, name, picture, chosen):
    ICON_W = icon_grid["w"]
    put_picture(win, picture, (ICON_W - picture[0]) // 2, 0, BACKGROUND)
    label = (name[1:] or "back").lower() if name.startswith("/") else LABEL.get(name, name).lower()  # ("/Games": a folder; "/": the way back out of one)
    face, wide = (small, FONT_W) if FONT_W * len(label) <= ICON_W - 8 else (tiny, width(tiny, "n"))  # (a column is 45 wide: seven of the larger letters leave room between two names)
    label = (label if wide * len(label) <= ICON_W else SHORT.get(name, label))[: ICON_W // wide]
    gc.change(font=face, foreground=BACKGROUND if chosen else 0xFFFFFF, background=0xFFFFFF if chosen else BACKGROUND)
    win.image_text(gc, (ICON_W - wide * len(label)) // 2, picture[1] + 8, label)


def make_icons():
    # Three columns across the screen, evenly spaced, filled in rows from the top in the list's order: the toys
    # first (Kevin, 2026-12-13: "the mac desktop should be 3 columns evenly spaced"; until then one or two columns
    # down the right-hand side). Four rows, 34 pixels apart, hold twelve, and the twelfth ends just over the
    # keyboard's tab; with more apps, more rows, closer.
    # Kevin, 2026-12-26: "the mac icons' text is cut off now": the sixteenth app made a sixth row, 22 apart, and an icon
    # with its name under it is 26. So over fifteen apps there are four columns (twenty in five rows, 27 apart).
    # Kevin, 2026-12-29, with twenty-two: "the mac desktop has the icon text cut off again" (six rows, 21 apart). Over
    # twenty apps the desktop is the Light skin's first list, its folders as icons, and a folder's apps stand in
    # place of it with the way back first (probe.py, mac_icons; open_folder()): no view has more than twelve.
    # ponytail: a folder of more than twenty apps would cut its names again.
    inside, alone = shelves(names())
    apps_here = mac_icons(names(), inside, alone, mac["folder"], [f for f, _ in FOLDERS])
    ICON_COLUMNS = 3 if len(apps_here) <= 15 else 4
    ICON_W = W // ICON_COLUMNS
    icon_grid.update(columns=ICON_COLUMNS, w=ICON_W)
    rows = max(4, -(-len(apps_here) // ICON_COLUMNS))
    pitch = (H - ICON_TOP - (7 if ICON_COLUMNS == 4 else 0)) // rows  # (four columns: the last name ends over the keyboard's tab, which the twentieth icon stands beside)
    high = min(ICON_H, pitch - 1)
    for i, name in enumerate(apps_here):
        win = window(i % ICON_COLUMNS * ICON_W, ICON_TOP + i // ICON_COLUMNS * pitch, ICON_W, high, BACKGROUND, X.ExposureMask | X.ButtonPressMask)
        win.map()
        win.configure(stack_mode=X.Below)
        icons[win.id] = [win, name, read_xpm(HERE + ("/pixmap/back.xpm" if name == "/" else "/pixmap/folder.xpm" if name.startswith("/") else "/apps/" + name + ".xpm")), False]


mac = {"folder": None}  # the Mac skin's desktop: the folder whose apps stand on it (None: the first desktop)


def open_folder(folder):  # a folder's icons in place of the desktop's, or (None) the first desktop's again
    mac["folder"] = folder
    for icon in icons.values():
        icon[0].destroy()
    icons.clear()
    make_icons()


def icon_event(e, icon):
    if e.type == X.ButtonPress and e.detail == 1:
        if icon[3] and icon[1].startswith("/"):  # a folder, or the way back: its icons take the desktop (these are gone)
            return open_folder(icon[1][1:] or None)
        if icon[3]:  # a click on the chosen one starts it: a double click, or two taps of the probe however far apart
            start(icon[1])
            icon[3] = False
        else:
            for other in icons.values():
                other[3] = other is icon
        for other in icons.values():
            draw_icon(*other)
    elif e.type == X.Expose and e.count == 0:
        draw_icon(*icon)


# ---- the Light skin: a status line, a list of words, and the apps' windows put in their place ----
LINE_H = 14  # the status line with its rule


def rows_of(count):  # a list of so many words -> its first word's top, and a word's rows: 19 for up to seven, lower for more, all of them on the screen
    return (4, 19) if count <= 7 else (1, max(12, (H - LINE_H - 1) // count))

big = font("-adobe-helvetica-medium-r-normal--14-*-*-*-p-*-iso8859-1", "7x13")
mid = font("-adobe-helvetica-medium-r-normal--11-*-*-*-p-*-iso8859-1", "6x10")  # (at 10 pixels this face loses its i)
ORDER = ["paint", "sand", "bricks", "swarm", "crawl", "fence", "wrangle", "duel", "3body", "glow", "tools", "motion", "hubba", "testolomew", "settings", "terminal", "diagnostics", "buttons"]  # the list's order, and the icons': the toys first; any other app after them
LABEL = {"3body": "3 Body"}  # an app's word, where its file's name with a capital is not it
# The list is two deep (Kevin, 2026-12-13: "the light phone should show 3 body and all the apps. maybe we do folders so
# there's apps, games, settings etc"): eleven words do not fit the screen in letters this size. A folder's word opens
# its list, whose first word is the way back. FOLDERS in the first list's order, each with its apps (None: every app
# that is in no other folder, so one dropped into apps/ is in Apps); after them the apps that stand on the first
# list themselves, which the settings choose (shelves()).
FOLDERS = [("Games", ["sand", "bricks", "swarm", "crawl", "fence", "wrangle", "duel"]), ("Apps", None), ("System", ["settings", "terminal", "files", "diagnostics", "buttons"])]  # (the bench's two in System since 2026-12-20: Kevin, "bench tools one folder down". Games is the games since 2026-12-28: Kevin, "why is duel in apps, put it in games, glow, paint and 3 body can go in apps": those three are Apps' first words now, by ORDER)
apps = []  # the apps' windows, the newest last: [window, name, placed]. Not placed: one that takes the whole screen for itself (Testolomew)
light = {"under": -1, "struck": (-1, 0.0), "folder": None}  # the word under the pointer; the word last tapped, and until when it is shown the other way round (black on a white bar): the tap was taken; the folder whose list shows (None: the first list)


def shelves(found):
    """The apps there are, in order -> {folder: its apps}, and those that stand on the first list themselves:
    which those are is the settings' (top_NAME; with none Tools and Settings: probe.py, on_top). One that stands
    on top is not in its folder as well."""
    alone = [n for n in found if on_top(kept, n) and LABEL.get(n, n.capitalize()) not in dict(FOLDERS)]  # (not the app whose word a folder has: Diagnostics is in Diagnostics, with Buttons)
    named = {n for _, has in FOLDERS for n in has or ()}
    return {folder: [n for n in found if n not in alone and (n in has if has is not None else n not in named)] for folder, has in FOLDERS}, alone


POWER = "Power"  # the list a tap on the line opens (no folder of apps has this name)
OFF = "Power off"  # ...and the list its last row opens: the way back, and the power-off itself (a stray tap is not one)


def go(folder):  # a folder's list, or (None) the first one
    light.update(folder=folder, under=-1, struck=(-1, 0.0))
    reinit()
    draw_home()


def the_list():  # -> [(word, what a tap on it does)]: the first list (the folders that have something in them, then the apps that stand alone), or a folder's (the way back, then its apps)
    inside, alone = shelves(names())
    app = lambda n: (LABEL.get(n, n.capitalize()), lambda: start(n))
    if light["folder"] in inside:
        return [("< Back", lambda: go(None))] + [app(n) for n in inside[light["folder"]]]
    if light["folder"] == POWER:  # the line's menu: sleep and off for this run (Settings' Desktop page has what holds from start to start)
        s = timers()
        step = lambda name: lambda: (step_this_run(name), draw_home())
        return [("< Back", lambda: go(None)), ("Settings", lambda: (go(None), start("settings"))),  # (Kevin, 2026-12-28: "put settings as a shortcut when you click on guyghtOS on the top")
                ("Sleep now", lambda: (go(None), sleep_now_asked())),
                ("Sleep " + SPAN.get(s.get("sleep_after", "600"), "?"), step("sleep_after")), ("Off " + SPAN.get(s.get("off_after", "3600"), "?"), step("off_after")),
                ("Desk mode " + ("on" if s.get("desk_mode", "off") == "on" else "off"), step("desk_mode")), ("Help", lambda: (go(None), start("help"))), ("Power off", lambda: go(OFF))]
    if light["folder"] == OFF:
        return [("< Back", lambda: go(POWER)), ("Power off now", lambda: power_off("the menu's Power off"))]
    return [app(inside[folder][0]) if len(inside[folder]) == 1 else (folder, lambda folder=folder: go(folder)) for folder, _ in FOLDERS if inside[folder]] + [app(n) for n in alone]  # (a folder left with one app is that app: Kevin, 2026-12-19, "diagnostics is in a folder with just 1 thing", Buttons being on the first list by his setting)



found = {"at": -1e9, "names": []}  # the apps there are, as last looked for


def names():
    """The apps (apps/NAME.xpm), in the list's order. The folder is read at most every two seconds: the list
    asks at every move of the pointer over it, fifty times a second under a wand, and each look was a third
    of a millisecond of this board."""
    now = time.monotonic()
    if now - found["at"] > 2:
        found.update(at=now, names=sorted((os.path.basename(p)[:-4] for p in glob.glob(HERE + "/apps/*.xpm")), key=lambda n: (ORDER.index(n) if n in ORDER else len(ORDER), n)))
    return found["names"]


def draw_home(rows=None):
    """All of the list, or only these of its words (the one the pointer left, the one it came to, the one last
    tapped): the whole of it for every word the pointer crossed was 10 ms of the 14 the list took to answer."""
    if rows is None:
        home_win.clear_area()
    listed = the_list()
    LIST_TOP, ITEM_H = rows_of(len(listed))
    for i, (word, _) in enumerate(listed):
        if rows is not None:
            if i not in rows and i != light["struck"][0]:
                continue
            home_win.clear_area(0, LIST_TOP + i * ITEM_H, W, ITEM_H)
        x, y = 8, LIST_TOP + i * ITEM_H + ITEM_H - (5 if ITEM_H >= 16 else 3)  # (the letters stand 11 pixels over this line: in the low rows that ten words make, 5 under the row's foot put their tops outside it)
        if i == light["struck"][0] and time.monotonic() < light["struck"][1]:  # just tapped: black on a white bar, the word where and as large as it stands
            gc.change(foreground=0xFFFFFF)
            home_win.fill_rectangle(gc, 0, LIST_TOP + i * ITEM_H, W, ITEM_H)
            text(home_win, big, 0, x, y, word)
        elif i != light["under"]:
            text(home_win, big, 0xFFFFFF, x, y, word)
        else:
            for n, letter in enumerate(word):  # the word under the pointer, lettered like the Jumperless wordmark
                text(home_win, big, RAINBOW[n % len(RAINBOW)], x, y, letter)
                x += width(big, letter)
    if mark and rows is None and LIST_TOP + len(listed) * ITEM_H <= H - LINE_H - mark[1] - 3:  # (the mark under the list, where the list leaves it room)
        put_picture(home_win, mark, (W - mark[0]) // 2, H - LINE_H - mark[1] - 3, 0)


# Where the phone has its battery, the line's right end: the board's four cores, how busy each has been (white bars),
# and the sixteen magnetometers, how strong a field each reads (a bar each in the rule's colours, the two rows of
# eight side by side: with the probe over the panel the bars under it stand up). Kevin, 2026-12-13, in the chip's
# temperature's place.
BARS_W = 16 + 1 + 3 + 4 * 2 + 3  # the magnetometers' two eights and the gap between; a gap; the cores' four, two pixels each with one between
BARS_X = W - 2 - BARS_W
cores = {"before": None, "share": [0.0] * 4}
bars = {"shown": None, "at": 0.0}
# Left of them, the battery itself: the cell on the board's battery pin, if its tap is wired and a cell is on it
# (battery.py; Kevin, 2026-12-15: "one that doesn't show anything if it's not connected"). A case of ten by six
# with its knob, and in it two pixels a mark, four marks full; an empty one is red.
CELL_W = 11
CELL_X = BARS_X - CELL_W - 2
cell = Battery(read_settings().get("battery_times"))


def loads():
    """Each core's busy share of the time since the last look, 0 to 1 (/proc/stat's cpu0 to cpu3: all but idle and waiting)."""
    try:
        now = [[int(v) for v in line.split()[1:9]] for line in open("/proc/stat") if line[:3] == "cpu" and line[3:4].isdigit()][:4]
    except (OSError, ValueError):
        return cores["share"]
    before, cores["before"] = cores["before"], now
    if before and len(before) == len(now):
        took = [sum(n) - sum(b) for n, b in zip(now, before)]
        cores["share"] = [1 - (n[3] + n[4] - b[3] - b[4]) / t if t > 0 else s for n, b, t, s in zip(now, before, took, cores["share"])]
    return cores["share"]


def fields():
    """Each magnetometer's field, mT, as Hubba's table has it (the file `tmag`: a line a sensor, "|B| 0.123"); [] with none."""
    try:
        return [float(v) for v in re.findall(r"\|B\|\s+([\d.]+)", open(RUN + "/tmag").read())][:16]
    except (OSError, ValueError):
        return []


def bar_heights(share, mt):
    """-> the bars' heights, 1 to 9 pixels: the cores' by their share; the magnetometers' by their field, from 0.1 mT
    (the earth's and the sensor's own, with no magnet) to 10 mT (the probe's, resting over it), each pixel 1.8 times the last."""
    return ([1 + round(8 * min(max(s, 0.0), 1.0)) for s in share], [1 + min(8, max(0, int(4 * math.log10(max(b, 1e-3) / 0.1)))) for b in mt])


def draw_bars(now=None):
    """The bars, drawn if they have changed (or, with no `now`, whatever they are: the line was cleared)."""
    if apps and not apps[-1][2] or idle["dream"]:
        return  # (something has the whole screen: no line)
    if now is not None and now - bars["at"] < 0.25:
        return
    share = loads() if now is None or now - cores.get("at", 0.0) >= 1.0 else cores["share"]
    if now is not None and now - cores.get("at", 0.0) >= 1.0:
        cores["at"] = now
    had = cell.marks
    full = had if now is None else cell.look(now)
    if (full is None) != (had is None):
        return draw_line()  # (the cell has come or gone: an app's name has less room or more, so the whole line)
    high = bar_heights(share, fields()) + (full,)
    if now is not None:
        bars["at"] = now
        if high == bars["shown"]:
            return
    bars["shown"] = high
    line_win.clear_area(BARS_X if full is None else CELL_X, 0, W, LINE_H - 2)
    if full is not None:
        gc.change(foreground=0xFFFFFF if full else 0xFF0000)
        line_win.rectangle(gc, CELL_X, 4, 9, 5)
        line_win.fill_rectangle(gc, CELL_X + 10, 6, 1, 2)
        if full:
            line_win.fill_rectangle(gc, CELL_X + 1, 5, 2 * full, 4)
    for n, h in enumerate(high[1]):  # the magnetometers: S1 to S8, a gap, S9 to S16
        gc.change(foreground=RAINBOW[n * len(RAINBOW) // 16])
        line_win.fill_rectangle(gc, BARS_X + n + (n >= 8), 11 - h, 1, h)
    gc.change(foreground=0xFFFFFF)
    for n, h in enumerate(high[0]):  # the cores
        line_win.fill_rectangle(gc, BARS_X + 20 + 3 * n, 11 - h, 2, h)


def draw_line():
    line_win.clear_area()
    if apps:  # an app has the screen: a tap here closes it
        gc.change(foreground=0xFFFFFF)
        line_win.poly_line(gc, X.CoordModeOrigin, [(6, 2), (2, 6), (6, 10)])  # back
        if not apps[-1][2]:
            return  # (the app has the whole screen: the line is only this arrow, in its corner)
        name = apps[-1][1][:20]
        while name and 11 + width(mid, name) > (BARS_X if cell.marks is None else CELL_X) - 3:  # (the name stops short of the bars, and of the battery if there is one)
            name = name[:-1]
        text(line_win, mid, 0xFFFFFF, 11, 10, name)
    elif os.path.exists("/run/systemd/timesync/synchronized"):  # the time, if the clock has been set from somewhere this start (the board keeps none while it is off)
        text(line_win, mid, 0xFFFFFF, 3, 10, time.strftime("%H:%M"))
    elif wordmark:  # else the name, as its own picture: set by hand (pixmap/guyghtos.xpm), its letters' foot on the bars' foot's row but one
        put_picture(line_win, wordmark, 3, 2, 0)
    else:
        text(line_win, mid, 0xFFFFFF, 3, 10, "guyghtOS")
    draw_bars()
    for n, colour in enumerate(RAINBOW):  # the rule under it
        gc.change(foreground=colour)
        line_win.fill_rectangle(gc, n * W // len(RAINBOW), LINE_H - 1, W // len(RAINBOW) + 1, 1)


def wants(win, what):  # an app's window has this property
    try:
        return bool(win.get_full_property(what, X.AnyPropertyType))
    except error.XError:
        return False  # (it went while it was being asked)


def place_apps():  # each fills the screen under the line (and above the keyboard); the newest on top, with the keys
    room = H - LINE_H - (KEYS_H if keys["shown"] else 0)
    for win, _, placed in apps:
        if placed:
            win.configure(x=0, y=LINE_H, width=W, height=room, border_width=0)
    if apps and apps[-1][2]:
        apps[-1][0].configure(stack_mode=X.Above)
        apps[-1][0].set_input_focus(X.RevertToPointerRoot, X.CurrentTime)
    else:
        d.set_input_focus(X.PointerRoot, X.RevertToPointerRoot, X.CurrentTime)
    line_win.configure(width=W if not apps or apps[-1][2] else LINE_H)
    (line_win.unmap if apps and not apps[-1][2] and wants(apps[-1][0], NO_ARROW) else line_win.map)()  # (an app with the whole screen that has its own way out: no arrow)
    for win in (line_win, keys_win, tab_win):
        win.configure(stack_mode=X.Above)
    draw_line()
    corner()


def light_event(e):
    if e.type == X.MapNotify and e.event == root:  # an app's window has come
        started.clear()  # (it has shown itself: a tap on its word is a new one again. 2026-12-12: Files opened, shut and tapped again inside four seconds did nothing)
        if all(a[0].id != e.window.id for a in apps) and e.window.id not in (line_win.id, home_win.id, keys_win.id, tab_win.id):
            try:
                size = e.window.get_geometry()
                name = e.window.get_wm_name() or "App"
            except Exception:  # (gone already)
                return
            if e.override and name == "Dream":
                idle["dream"] = e.window.id  # the quiet picture (dream.py), which is no app: it goes by itself
                return corner()
            if e.override and (size.width < W or size.height < H):
                return  # a menu or the like, which places itself
            apps.append([e.window, name, not e.override])
            place_apps()
    elif e.type in (X.UnmapNotify, X.DestroyNotify) and e.event == root:
        if e.window.id == idle["dream"]:
            idle["dream"] = None
            someone()
            corner()
        left = [a for a in apps if a[0].id != e.window.id]
        if len(left) != len(apps):
            apps[:] = left
            place_apps()
    elif e.window.id == line_win.id:
        if e.type == X.ButtonPress and apps and not apps[-1][2]:
            leave_app(apps[-1][0])  # an app that has the whole screen: Escape first, its own "back"
        elif e.type == X.ButtonPress and apps:
            apps[-1][0].kill_client()  # ponytail: the app is cut off, not asked. WM_DELETE_WINDOW if one ever has something to save
        elif e.type == X.ButtonPress and not idle["dream"]:
            go(None if light["folder"] in (POWER, OFF) else POWER)  # the line as a menu bar (Kevin, 2026-12-25: "something like a menu bar from macos")
        elif e.type == X.Expose and e.count == 0:
            draw_line()
    elif e.window.id == home_win.id:
        if e.type in (X.MotionNotify, X.LeaveNotify, X.ButtonPress):
            LIST_TOP, ITEM_H = rows_of(len(the_list()))
            n = (e.event_y - LIST_TOP) // ITEM_H
            under = n if e.type != X.LeaveNotify and 0 <= n < len(the_list()) else -1
            if e.type == X.ButtonPress and under >= 0:
                light["struck"] = (under, time.monotonic() + 0.6)  # (no timer takes it off: the app's window covers the list, and the next drawing is plain)
            if under != light["under"] or e.type == X.ButtonPress:
                was, light["under"] = light["under"], under
                draw_home({was, under})
                d.flush()  # the answer on the screen first: starting the app is 40 ms of this program (2026-12-12: a tap's bar came 51 ms after the touch, a word's colours 14 after the pointer)
            if e.type == X.ButtonPress and under >= 0:
                the_list()[under][1]()
        elif e.type == X.Expose and e.count == 0:
            draw_home()


if LIGHT:
    line_win = window(0, 0, W, LINE_H, 0, X.ExposureMask | X.ButtonPressMask | X.VisibilityChangeMask)  # (told when something covers it: it is the way out of an app, and stays on top. from_x)
    home_win = window(0, LINE_H, W, H - LINE_H, 0, X.ExposureMask | X.ButtonPressMask | X.PointerMotionMask | X.LeaveWindowMask)
    mark = read_xpm(HERE + "/pixmap/jumperless-24.xpm") if os.path.exists(HERE + "/pixmap/jumperless-24.xpm") else None
    wordmark = read_xpm(HERE + "/pixmap/guyghtos.xpm") if os.path.exists(HERE + "/pixmap/guyghtos.xpm") else None


# ---- an app that takes the whole screen: its way out, in both skins ----
asked = {"id": None, "at": 0.0}  # the app the corner's arrow last sent Escape to, and when


def leave_app(win):
    """A tap on the corner's arrow over an app that has the whole screen: Escape, which is that app's own "back"
    (Paint goes back a screen, the others leave). A second tap within three seconds, the app still there: it is
    cut off, so one that does not answer can still be left with the probe alone."""
    now = time.monotonic()
    try:
        if win.get_full_property(NO_CORNER, X.AnyPropertyType):
            return
        if asked["id"] == win.id and now - asked["at"] < 3.0:
            win.kill_client()
            return
        asked.update(id=win.id, at=now)
        win.set_input_focus(X.RevertToPointerRoot, X.CurrentTime)  # (the pointer is on the arrow, which is this program's: the key has to go to the app)
        code = d.keysym_to_keycode(XK.XK_Escape)
        xtest.fake_input(d, X.KeyPress, code)
        xtest.fake_input(d, X.KeyRelease, code)
    except error.XError:
        pass  # (it went meanwhile)


def taken():  # something has the whole screen: an app that takes it for itself, or the quiet picture
    return bool(idle["dream"]) or (bool(apps) and not apps[-1][2] if LIGHT else bool(full))


def corner():
    """The keyboard's tab, bottom right, is put away while something has the whole screen (an app: it is a
    canvas's corner, and a touch there opened the keyboard; the quiet picture: it is not part of it)."""
    if taken():
        if keys["shown"]:
            show_keys(False)
        tab_win.unmap()
    else:
        tab_win.map()


# ---- the Mac skin: the way out of an app that takes the whole screen ----
# Testolomew, Calibrate and Paint cover the menu bar and every window. In the Light skin the line's arrow stays in
# their corner; here, until 2026-12-13, nothing did, and the one way out was Escape on the on-screen keyboard,
# which nothing on the screen says. The same arrow in the same corner: a tap on it cuts the app off.
full = []  # the windows that have the whole screen, the newest last
if not LIGHT:
    back_win = window(0, 0, 14, 14, 0, ALL)


def mac_event(e):
    if e.type == X.MapNotify and e.event == root:
        if e.override and all(w.id != e.window.id for w in full) and e.window.id not in (keys_win.id, tab_win.id, back_win.id):
            try:
                size = e.window.get_geometry()
                dream = e.window.get_wm_name() == "Dream"  # (the quiet picture, dream.py: it goes by itself, and wants no arrow)
            except error.XError:  # (gone already)
                return
            if dream:
                idle["dream"] = e.window.id
            elif size.width >= W and size.height >= H:
                full.append(e.window)
                if not wants(e.window, NO_ARROW):  # (one with its own way out: no arrow)
                    back_win.map()
                    back_win.configure(stack_mode=X.Above)
            corner()
    elif e.type in (X.UnmapNotify, X.DestroyNotify) and e.event == root:
        if e.window.id == idle["dream"]:
            idle["dream"] = None
            someone()
        left = [w for w in full if w.id != e.window.id]
        if len(left) != len(full):
            full[:] = left
            if not full or wants(full[-1], NO_ARROW):
                back_win.unmap()
        corner()
    elif e.window.id == back_win.id:
        if e.type == X.ButtonPress and full:
            leave_app(full[-1])
        elif e.type == X.Expose and e.count == 0:
            back_win.clear_area()
            gc.change(foreground=0xFFFFFF)
            back_win.poly_line(gc, X.CoordModeOrigin, [(6, 2), (2, 6), (6, 10)])


def from_x():
    while d.pending_events():
        e = d.next_event()
        if e.type in (X.ButtonPress, X.ButtonRelease) and e.detail != 1:
            continue  # the wheel is buttons 4 and 5: on our own windows only the left button is a click
        win = getattr(getattr(e, "window", None), "id", None)
        # This program's own that are to stay on top of whatever an app does with its window: the keyboard and its
        # tab, and the way out of an app in either skin. (The Light skin's line was not among them until 2026-12-13:
        # 3 Body put itself on top when its settings' page closed, the arrow was under it, and Kevin could not leave.)
        # (Not over the quiet picture: the line is no part of that.)
        if (win in (keys_win.id, tab_win.id) or (win == line_win.id and not idle["dream"] if LIGHT else win == back_win.id)) and e.type == X.VisibilityNotify:
            if e.state != X.VisibilityUnobscured:
                e.window.configure(stack_mode=X.Above)
        elif win == keys_win.id:
            if e.type == X.ButtonPress:
                key_down(e.event_x, e.event_y)
            elif e.type == X.ButtonRelease:
                key_up()
            elif e.type == X.Expose and e.count == 0:
                draw_keys()
        elif win == tab_win.id:
            if e.type == X.ButtonPress:
                show_keys(not keys["shown"])
            elif e.type == X.Expose and e.count == 0:
                draw_tab()
        elif win in icons:
            icon_event(e, icons[win])
        elif LIGHT and win is not None:
            light_event(e)
        elif win is not None:
            mac_event(e)
        if e.type in (X.MapNotify, X.UnmapNotify, X.DestroyNotify):  # another app may have the screen now
            see_light()


def main():
    signal.signal(signal.SIGCHLD, signal.SIG_IGN)  # (the apps it starts are not waited for: none is left a zombie)
    try:
        os.unlink(SOCK)
    except OSError:
        pass
    sock = socket.socket(socket.AF_UNIX, socket.SOCK_DGRAM)
    sock.bind(SOCK)
    os.chmod(SOCK, 0o666)  # (Hubba is root; the tools on the board need not be)
    sock.setblocking(False)
    cursors = d.open_font("cursor")  # the arrow, where the server's own pointer is an X (68: left_ptr, and its mask)
    ink, edge = ((0xFFFF,) * 3, (0, 0, 0)) if LIGHT else ((0, 0, 0), (0xFFFF,) * 3)  # (a white arrow on the Light skin's black)
    root.change_attributes(background_pixel=BACKGROUND, cursor=cursors.create_glyph_cursor(cursors, 68, 69, ink, edge))
    root.clear_area()
    if LIGHT:
        root.change_attributes(event_mask=X.SubstructureNotifyMask)  # the apps' windows as they come and go
        home_win.map(), line_win.map()
    else:
        root.change_attributes(event_mask=X.SubstructureNotifyMask)  # the windows that take the whole screen, as they come and go (mac_event)
        kept.update(read_settings())  # (which apps stand on the desktop itself is a setting, "Top menu": read before the icons are made, not at the first look after)
        make_icons()
    tab_win.map()
    warm_app("")  # (begun now: it is ready by the first tap)
    looked = drawn = 0.0
    say("panel on")  # (this program begun again while the panel slept: nothing else would bring it back but A and B held)
    while True:
        d.flush()
        now = time.monotonic()
        if now - looked > 2:  # a keyboard or mouse plugged in since
            looked = now
            look_for_devices()
        if LIGHT and now - drawn > 5:  # the clock
            drawn = now
            draw_line()
        if LIGHT:
            draw_bars(now)  # the cores and the magnetometers, when they have changed
        look_at_settings()
        auto_turn(now)
        # The panel's set-up again with the picture at rest: NOT any more (Kevin, 2026-12-20: "the display reinit causes
        # visual glitches, that's fine if we're changing screens but at rest it shouldn't happen"). It was every half
        # minute since the 19th ("we need to reinit the panel more often"): a chip of the panel that missed its set-up
        # shows its whole band's width as one bar until the set-up comes again. It still comes when what shows changes
        # (an app begun or left, a folder, the dream: reinit()), at a button held five seconds and at A and B held. The
        # setting `reinit_idle` (seconds; 0, never) brings the one at rest back: `desk/set reinit_idle 30`.
        if idle["reinit"] and now - reinit_at[0] >= idle["reinit"] and os.path.exists(FLAG):
            reinit(True)
        # ...and at once when any button has been held for five seconds (Kevin, the same day: "and if we hold any button
        # for 5 seconds"), with a click to say so. Read off Hubba's table of the controls (../toy.h writes it within a
        # quarter of a second of a change), which has every button's level: a button's press comes here as a key, with
        # no word of when it is let go. Once a hold: a switch that sticks closed is one set-up, not one after another.
        # ponytail: only while this daemon runs. With the desktop hung, A and B held together does it in Hubba (toy.h).
        if now >= hold["look"]:
            hold["look"] = now + 0.25
            try:
                with open(RUN + "/controls") as f:
                    table = read_controls(f.read())
            except OSError:
                table = {}
            down = any_held(table)
            # ...and the idle clocks' other two signs of someone (probe.py: uses, moved_from), which end no dream
            lay = idle["rest"]
            used, (went, idle["rest"]) = uses(table), moved_from(lay, tilt_down(), idle["moved"])
            if went:
                there(now, "moved, down %s -> %s" % (lay, idle["rest"]))
            elif table and idle["uses"] is not None and used != idle["uses"]:
                there(now, "the controls' counts, %d -> %d" % (idle["uses"], used))
            if table:
                idle["uses"] = used
            if not idle["asleep"] and sleep_now(idle["sleep"], now - idle["last"], usb_now() if idle["sleep"] and now - idle["last"] > idle["sleep"] else "", idle["desk"]):
                sleep(True, now, "nobody for %.0f s" % (now - idle["last"]))
            # ...and with the cells nearly empty, whoever is at it (battery.py: low; the tap on P1.21, Kevin's of 2026-12-26). A use
            # brings the panel back for a minute at a time: the line shows the empty cell, and then it goes out again
            cell.look(now)
            if not idle["asleep"] and now - idle["slept"] > 60.0 and low(cell.seen, idle["low"]):
                sleep(True, now, "the cells are low, %.2f V" % (sum(cell.seen) / len(cell.seen)))
            # every change of the USB ports' state goes to the journal: what a charger, a computer and a cable pulled each look like to the board is read off there (Kevin, 2026-12-26: "plugging in usb should also wake")
            try:
                ports = " | ".join(open(p).read().strip() for p in sorted(glob.glob(os.environ.get("DESK_UDC", "/sys/class/udc/*/state"))))
            except OSError:
                ports = "?"
            if ports != idle.get("ports"):
                print("usb: %s -> %s" % (idle.get("ports", "(this program's start)"), ports), flush=True)
                idle["ports"] = ports
            if button(idle["down"], [], now)[2]:  # the case's button, held: the full shut down
                idle["down"] = None  # (once)
                power_off("the power button, held")
            if now - idle["key"] > 60.0:  # the power key is this program's while it lives (power_button): said again each minute, Hubba lets logind have it back after 150 s of silence
                idle["key"] = now
                say("key ours")
                tell_clicks(True)
            if idle["resay"] and now >= idle["resay"]:
                idle["resay"] = 0.0
                say("panel off" if idle["asleep"] else "panel on")
            if idle["asleep"] and now - idle["said"] > 60.0:
                idle["said"] = now
                say("panel off")  # (Hubba begun again while it sleeps starts with the panel lit, and nothing else would put it out: this program would hold back the re-init and the dream for a panel it believes dark)
            if idle["asleep"]:  # a computer plugged in while it sleeps wakes it (Kevin, 2026-12-26: "it should turn on when it's picked up or plugged in"; a charger cannot be seen)
                usb, was = usb_now(), idle.get("usb")
                idle["usb"] = usb
                if usb == "configured" and was == "":
                    someone("a computer plugged in")
            else:
                idle["usb"] = None
            hold["since"], long = held_long(hold["since"], now, down)
            if long:
                reinit(True), click("ask")
        if idle["after"] and not idle["asleep"] and not idle["dream"] and not (idle["proc"] and idle["proc"].poll() is None) and now - idle["since"] > idle["after"] and os.path.exists(FLAG) and os.path.exists(HERE + "/apps/dream"):
            idle["since"] = now  # (once in so long, if its window never comes; and the app itself sees to it that there is only one of it)
            dream()
        # (Until 2026-12-26 this wanted the `desk` file there, and the clock stood still while a pattern had the panel:
        # with `dream=hubba` the board never powered off, and his dream ran the cells flat. The drum in Hubba's menu,
        # which that test was for, is counted now: probe.py, uses.)
        if (after := off_after_sleep(idle["sleep"], idle["off"])) and now - max(idle["last"], idle["asked"]) > after:  # (the socket is asked only then: once in so long)
            idle["asked"] = now  # (asked once: a board that is still up after as long again is asked again, and a computer on the socket puts it off by as long)
            if off_now(after, after + 1, usb_now()):
                say("power off")
        probe_does(probe.tick(now), now)
        if (key := zero_hold(None, False, now)) and not (apps and wants(apps[-1][0], OWN_AB)):  # (not where the window in front takes A and B for itself, Settings and Buttons: as the help by the two together)
            held_zero(key, probe.ok_at, now)
        pay_ball(now)
        if arrow_shown and now - arrow_moved[0] > ARROW_RESTS_S:
            arrow(False)  # (move() shows it again)
        ready, _, _ = select.select([d.fileno(), sock, *devices], [], [], min(max(ball["at"] - time.monotonic(), 0.0), 0.022) if max(abs(ball["owed"][0]), abs(ball["owed"][1])) >= 1 else 0.2 if probe.down else 0.25 if LIGHT and not idle["dream"] and not (apps and not apps[-1][2]) else 1)  # (a quarter second: the line's bars are live)
        for r in ready:
            if r is sock:
                try:
                    while True:
                        from_computer(sock.recv(256).decode("ascii", "replace"))
                except BlockingIOError:
                    pass
            elif r in devices:
                from_device(r)
        from_x()


if __name__ == "__main__":
    try:
        main()
    except error.ConnectionClosedError:
        pass  # the X server has stopped: so does this
