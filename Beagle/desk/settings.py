#!/usr/bin/env python3
"""Settings: the desktop's settings as a list (listapp.py). A row shows a setting's value,
and a tap on it (a press and its release there: no less) does one of three things. A
setting of two values is turned over (Skin, the on and off ones). A setting of numbers
opens its editor, with the value large, a slider to slide it along its values, "-" and "+"
for one step (held: more), "Cancel" for what it was, and "< Back". A setting of a few named
values opens the list of them to choose from. Nothing is changed by the pointer being on a
row, by a press that slides off it, or by opening an editor; in an editor a value stops at
its ends. editor_of() says which a setting gets.
They are the lines of ~/.guyghtos (`session` lists them); all but the skin take hold at
once, as they are changed, and the skin begins the desktop again.

The first page is the categories and nothing else, nine of them, under its "< Back", which leaves
the app (Kevin, 2026-12-28: "put a back button at the top of settings (and anything where back isn't
in the list)": listapp.py puts one over every list that has none of its own, backed()). Once there
is a favorite, "Favorites" is the row under it: eleven rows then, which is one screen of the Light
skin (the Mac skin's window, in its frame, shows nine and pages the rest).

    Favorites >    (Kevin, 2026-12-26: "make a favorites list in settings that shows near the top. make
                   holding A add remove from favorites") the rows A has been held on, in the order they
                   were made, each as it is on its own page: the same value, the same tap, the same
                   editor. A held on the marked row of any page (0.6 s: listapp.py's `held`) makes a
                   favorite of it, and held on one that is a favorite, there or here, makes it one no
                   more; the row says "+ fav" or "- fav" in its value's place for a second. Kept as
                   one line of the file, favorites=PAGE/WORD,PAGE/WORD (favorites_line()). Not "< Back",
                   not a category, not a row that only leads on (">"): favorable(). A favorite whose
                   row is not there just now (a lever of a Hubba that is not running) is left out of
                   the page and kept in the file. (On the Mac skin deskd.py hands A on only as a tap,
                   however long it is held: listapp.py, "A held")
    Panel >        Brightness (level=: the panel's brightness. The screen's white as Hubba's level
                   with the gain low; Hubba makes its frames at that level, times the light's
                   boost, so it is the panel that is turned down and not the picture. The steps
                   are LEVELS: 100 % is what Hubba's own saved level and gain make, and they go
                   on to 800 %, all the chips can do), Contrast
                   (contrast=: the picture's mid-tones. Less than 100 lifts them, so dim colours
                   show better on the LEDs; more darkens them. White and black stay), Frames
                   (fps=: the most pictures a second Hubba shows the screen at. Fewer leaves the
                   board more of itself for everything else: a picture is 12 ms of a core), Rotation
                   (top=: the picture turned half round on the panel, for a panel that sits the other
                   way up in its case. The desktop begins again with it, and the probe's map turns
                   with the picture (its sensors are on the panel); the ball's lines go the other way
                   while the picture's top is not the one they are right at (ball_top=: probe.py's
                   ball_map_at); the drum, A and B stay as they are. A quarter turn is not
                   to be had: the picture is 135 by 160 in every app), Auto rotate (rotate_auto=: the
                   picture's top by the tilt sensor, turned live as the whole thing is turned over in
                   the hand, no app ended: deskd.py's auto_turn. The ball follows it as it follows
                   Rotation; the drum, A and B do not. Not while Sand or Motion has the screen: an
                   app tilted on purpose holds the top, its window's _HUBBA_NO_TURN), then Hubba's own settings for the panel's chips and their lines,
                   and Re-init panel
    Desktop >      Skin (mac or light), Desktop (colour=: the mac skin's desktop), At start
                   (startup=: the app the desktop starts with; "Any colour >" is the picker
                   every app has, picker.py, for a desktop of any colour), Dream after and Dream (what
                   shows when nobody has been at it, and after how long), and "Top menu >":
                   for each app, whether it stands on the Light skin's first list itself or
                   in its folder (top_NAME=yes or no)
    Magnets >      the magnet probe and the fit behind it
    Controls >     the trackball and the tilt sensor (the clicks were its last row until 2026-12-28:
                   they are a category now). "Ball set-up" there finds out which of
                   the ball's four lines is which way: tap it, then roll the ball up, down,
                   left and right as the row says, four seconds each (the first to get
                   going). It keeps what it found as ball_map=, the picture's top it was rolled at
                   as ball_top=, and puts Ball turn back to 0;
                   "no right" after it is a way no line stepped for (that wire, or that Hall)
    Clicks >       which of the clicker's two relays plays each kind of click, and for how long
                   (clicks(); Kevin, 2026-12-28: "clicks should be a top level thing in settings")
    Tracking >, LEDs >, Tools >
                   Testolomew's own pages of those names: below. LEDs is all of the light's
                   levers on one page, Testolomew's two pages of them (LEDs and colors) and
                   Hubba's own (light, boost, speed scale), in an order of its own (LED_ORDER:
                   how bright, the spot's shape, what moves in it, its colour), and at its end
                   "In apps >": the probe's light while each app has the screen, full, dim or
                   off, and how bright dim is (probe.py: light_in)
    System >       Internet (whether the board reaches it: a ping, at most every 15 s; a tap
                   asks again), Testolomew only (its pages that have nothing here), and Reboot
                   (the board, begun again: asked first; Hubba does it, on the `say` file's
                   "reboot")

Not on the first page (Kevin, 2026-12-28: "3 body shouldn't"; it was, from 2026-12-13): 3 Body's own
page, Bodies (2 to 6), Edges (open, loop, bounce), Reset (a new system when one body is left, when
one leaves, or never), Size, Speed, Trails, Probe pull, and New system. The app's corner opens it,
alone (`settings.py --page body`: its "< Back" then leaves), and a favorite made of one of its rows
is on the Favorites page as any other.

Tracking, LEDs, Colors and Tools are Testolomew's menu pages, every item in Testolomew's order
under its own label, with Testolomew's help (testolomew.menu beside this file: Testolomew's
own table, written by ../testolomew/menudump.cpp, `make menu`). What stands behind an item
(where()):

    a lever of Hubba's   a number, a toggle or a choice whose name (lever(): the label in
                         small letters, _ for a space) is in Hubba's list ("track list" for
                         Tracking, "glow list" for LEDs and Colors, in the `say` file). Its
                         value is Hubba's, its range, step, unit, words and help
                         Testolomew's. Set with "fit track NAME=VALUE" / "fit glow ...",
                         and what Hubba then has is kept here as track_NAME / glow_NAME,
                         which deskd.py hands back to Hubba at every start
    made by hand         BOUND, and bound() in main(): state, fix and surface on Tracking;
                         strength, learn and forget strength, re-zero, sensors, calibrate
                         and reset calibration on Tools
    nothing on Hubba     not a row: the page's last row, "N not on Hubba", lists them, and a
                         tap on one shows its help and no more. Testolomew's other pages
                         (camera, play, controls, commands) are the first page's
                         "Testolomew only", likewise

Every live item opens an editor with its help under it, a toggle too (its two words to tap:
a tap on its row turns nothing over); one that only tells opens its help. An action that
asks first in Testolomew opens a page with its name, Yes and Cancel. Hubba's own rows of LEDs
have their places in its order: "light" (on or off) first, "boost" (the light over the screen's
own brightness, 1 to 8 times) under "bright", "speed scale" (the speed the light is told, 0.1 to
20 times the probe's) under "spot by speed". "Defaults" is at the end of LEDs and of Tracking
(the glow_ or track_ lines forgotten). "sparkles", under "sparkle by", is a page of its own: what
Hubba's sparkles are (SPARKLES: size, bright, tint, fade and falloff, each as what most are and what
the fewest are); its "< Back" is to LEDs. A lever with hundreds of values (Hubba's "spot by speed",
"spot by height" and "sparkle") is listed thinned: listed_at.

The Magnets page, what is done first and what is set after it (Kevin, 2026-12-27: "put the rezero,
holder learn, etc options at the top of its settings menu"):

    Re-zero        a new zero for the sensors, three seconds after the tap (the probe that
                   tapped it is still at the glass: the row counts down): lift it well away.
                   (Hubba takes one by itself as well: with the probe at rest in its holder,
                   twenty seconds after it is laid there and every minute from then; and with
                   the probe away, half a minute after anything last showed and every minute
                   from then: ../fit.cpp, dock_again_s)
    Probe holder   the field the probe makes at the sensors while it lies in its holder, taught
                   (../fit.cpp, "the probe's holder"; kept in ../data/dock): after the Yes, take the
                   probe FAR from the panel for six seconds, then put it in its holder within twelve.
                   The row counts both down. Taught, that field is kept out of the sensors' zeros,
                   and the probe is right in the middle of the glass straight out of its holder.
                   A START counts as the probe in its holder: begun with the probe out, the middle is
                   off by that field until Re-zero (probe away) or a start with it in
    Forget holder  (shown once taught) back to how it was before
    Iron calibrate the compass and the sixteen sensors against one another (iron.py): after the Yes, take the
                   probe FAR away (five seconds), then turn the thing every way for a minute: the row counts.
                   One long click: done (~/iron-calibration.txt has what it found); two short: not (the row
                   says why: "probe away!", "not all ways", "magnet near")
    Forget iron    (shown once done) the compass sets itself by a sphere again (motion.py)
    Compass in fit (a setting, off as it comes) the compass's word on the earth's field goes into the fit
                   (../fit.cpp's earth_round), once Iron calibrate has measured how the two lie
  Controls has, with the ball's and the tilt sensor's settings:
    Level          the tilt chip's own zero, measured with the thing lying FACE DOWN on a level table (its glass
                   is flat on it): after the Yes turn it over; a short click when it begins, a long one when it
                   is done, two short if half a minute passed and it never lay still (motion.py --level)
    Touch = here   with the probe resting on the glass: Touch at becomes its height and 2 mm,
                   read a second after the tap ("keep it there"). At the tap itself the
                   probe is still on its way down and just under the height that made the
                   tap: read then, every tap raised Touch at by 2 mm (it had got to 18)
    Calibrate      starts calibrate.py: twelve crosses to rest the probe on, from which the
                   probe's place on the picture, the glass and the magnet's strength are
                   measured and kept. Until it has been done the place is the nominal one and
                   the glass is Touch at; after it, Touch at is not used
    Trace glass    the glass's shape traced with the probe, over the calibration's rests
    Learn strength the magnet's measured strength forgotten: the next good near fits measure it
    Magnet probe   probe=: off, and the magnet moves and clicks nothing (for working on the
                   sensors, or with tools near them). The mouse and keys go on as before
    Hold to click  probe_dwell=: the magnet probe held still this long is a click: off, or
                   0.05 s to 3 s by 0.05 s (DWELLS)
    Probe flip     probe_flip=: the probe's pointer mirrored, if it goes the wrong way
    Sensitivity    fit_sense=: 1 to 5, how weak a field is taken for a magnet (probe.py's
                   SENSE). More reaches farther from the sensors and lags a little
    Touch at       probe_touch=: the magnet this near the sensors (mm) is the probe on the glass
    Corners        probe_corner=: mm more than that in the picture's four corners, where the way out
                   of an app is and the height is read worst (probe.py). 0: none

    python3 settings.py --check    the stepping, the values, which editor each has and the favorites, without an X server
"""
import functools, glob, os, re, subprocess, sys, time
from urllib.parse import quote, unquote

import listapp
from probe import CLICK_FAST, CLICK_FASTS, CLICK_LONG, CLICK_LONGS, CLICK_RELAYS, CLICK_SHORT, CLICK_SHORTS, CLICK_WORDS, LIGHT_IN, SENSE, TOP, ball_lines, half_turn

HERE = os.path.dirname(os.path.abspath(__file__))
FILE = os.environ.get("DESK_SETTINGS") or os.path.expanduser("~/.guyghtos")
# "100 %" is what Hubba's own patterns show at: its saved level 8192 with the gain high, three times the 8192
# at low gain that was this list's top until 2026-12-13 (Kevin: "brightness should actually control the panel
# brightness"). The steps over it go to the chips' own top, eight times that (the same evening: "it should go
# higher than that"; no page that asks first: "no yes page, leave the brightness slider as it is"). A mostly
# white screen draws as much more as the figure says: mind the supply.
LEVELS = ["1024", "2048", "4096", "6144", "8192", "12288", "16384", "24576", "32768", "49152", "65536", "98304", "131072", "196608"]  # the screen's white, as Hubba's level with the gain low. OWN is what Hubba's own saved level and gain make (8192, high): the 100 %. The top one is all the chips can do at that gain (65535, high): the 800 %
OWN = 24576
CONTRASTS = ["60", "80", "100", "125", "150"]
COLOURS = {"336699": "Blue", "008080": "Teal", "662D91": "Purple", "00A776": "Green", "B41E8E": "Rose", "808080": "Grey", "000000": "Black"}
FRAMES = ["15", "20", "30", "45", "60", "90"]
DWELLS = ["%g" % (n / 20) for n in range(61)]  # hold to click: never ("0"), then 0.05 s to 3 s by 0.05 s (written as short as they go: "0.8", "1.2", "2", as the file had them before)
TOUCHES = [str(mm) for mm in range(6, 42, 2)]
RUN = os.environ.get("HUBBA_RUN", "/run/hubba")
STATUS = "/tmp/hubba-status"
IRON = os.environ.get("HUBBA_IRON") or os.path.expanduser("~/.guyghtos-iron")  # what the involved calibration found (iron.py)
LEVEL = os.environ.get("HUBBA_LEVEL") or os.path.expanduser("~/.guyghtos-level")  # the force's zero error (motion.py --level)
# Hubba's settings on the Panel page: its name for each (../../src/menu.h) and the row's word
MENU = HERE + "/testolomew.menu"  # Testolomew's own menu, every item with its help: a line an item, as ../testolomew/menudump.cpp writes it (`make menu`)
PAGES = {"Tracking": (("tracking",), "track"), "LEDs": (("LEDs", "colors"), "glow"), "Tools": (("tools",), None)}  # the first page's row: Testolomew's page, and the word Hubba knows that page's levers by
# The items made by hand (main(): bound()): not levers of Hubba's, but something here stands behind them. (page, label, kind)
BOUND = {("tracking", "state", "info"), ("tracking", "fix", "info"), ("tracking", "surface", "number"), ("tools", "strength", "info"), ("tools", "learn strength", "action"),
         ("tools", "forget strength", "action"), ("tools", "re-zero (away!)", "action"), ("tools", "sensors", "info"), ("tools", "calibrate 12 taps", "action"), ("tools", "reset calibration", "action")}
# The LEDs page is one page of all the light's levers, Testolomew's two pages of them (LEDs, colors) and Hubba's own,
# in an order of its own (Kevin, 2026-12-13: "there's no reason colors needs to be a submenu, put them all in one and
# in a logical order"): how bright; the spot's shape; what moves in it; its colour. By Hubba's names for them.
LED_ORDER = ["on", "bright", "boost", "full_peak", "bright_by", "bright_amount",
             "spot", "spot_by_height", "spot_by_speed", "speed_scale", "error_width", "falloff", "bloom",
             "sparkle", "sparkle_by", "sparkles", "pulse", "fade", "touch_ring", "ring_repeat", "tail", "tail_length", "tail_bright", "tail_hue",
             "scheme", "turns", "hue_start", "height_scale", "on_board", "color_from"]
SPEED = "How many times its own speed the light takes the probe to have. Over 1, all of it that goes by speed (the spot's width, the brightness, the sparkle) comes sooner: at 2, at half the speed. Under 1, later."


# The Sparkles page, a row of LEDs under "sparkle by": what the sparkles are, which is Hubba's own (../fit.cpp, "The
# sparkles"). Kevin, 2026-12-13: "Make the size, brightness, tint, fade times, falloff all be randomly assigned within
# some range and make a submenu to change those." Two rows a thing: what most of them are, and "to", what the fewest
# are. (Hubba's lever, the row's word, the value's unit, the words about it)
SPARKLES = [(lever + end, word + (" to" if end else ""), unit, words + " " + (TO if end else MOST))
            for lever, word, unit, words in (
                ("sparkle_size", "size", " px", "How many pixels across a sparkle is: 1 is one pixel alone, a wider one is soft at its edge."),
                ("sparkle_bright", "bright", "", "How bright a sparkle is at its birth, of the light's own \"bright\": 1 is as bright as the light gets."),
                ("sparkle_tint", "tint", "", "How much of a colour of its own is in a sparkle's white: 0 is white, 1 all colour. Which colour is by chance."),
                ("sparkle_fade", "fade", " s", "How long a sparkle takes to fade to a third."),
                ("sparkle_falloff", "falloff", "", "How fast a sparkle wider than a pixel dims from its middle out: low is a flat dot, high a point with a faint rim."))
            for end, MOST, TO in (("", "This is what most sparkles are; the fewest are the row under it, \"to\".", ""), ("_to", "", "This is what the fewest sparkles are, one in eighty: most are the row over it, and between the two they thin out as one side of a bell."))]


def sparkle_rows(listed, step):  # Hubba's list of the light's levers (glow_levers) -> the Sparkles page's rows, a Hubba's that has them; step(lever, steps) is done by a row's editor
    return [(word, listed[key][1][listed[key][0]] + unit, lambda steps, key=key: step(key, steps), (listed[key][0], len(listed[key][1]), words)) for key, word, unit, words in SPARKLES if key in listed]


def in_order(made):  # the LEDs page's rows {Hubba's name for the lever, or anything else: the row} -> the rows in LED_ORDER, any other after them as they came
    return [made[name] for name in LED_ORDER if name in made] + [row for name, row in made.items() if name not in LED_ORDER]


BOOST = "How many times as bright as the screen's white the probe's light may be. 1: no brighter than the screen. The ceiling is the panel's own brightness: about 3 at Brightness 100 %, more below that."
PANEL = [("GCLK", "GCLK kHz"), ("data rate", "Data kbit/s"), ("DCLK edges", "DCLK edges"), ("grey bits", "Grey bits"), ("PWM section", "PWM section"), ("GCLK multiplier", "GCLK x2")]


FIRST = ["Panel", "Desktop", "Magnets", "Controls", "Clicks", "Tracking", "LEDs", "Tools", "System"]  # the first page: categories and nothing else, nine of them (Kevin, 2026-12-13: "put brightnes and contrast iside panel, we sould get all the categorieds to fit in one page"; first_rows() has "Favorites" over them once there is one, and listapp.py its "< Back" over that, since 2026-12-28: eleven rows at the most, which is what the Light skin's window shows; the Mac skin's, in its frame under the menu bar, shows nine and pages the rest). So Colors, the light's colours, is part of LEDs. Clicks is one of them and 3 Body is not (Kevin, 2026-12-28: "clicks should be a top level thing in settings and 3 body shouldn't"): until then Clicks was the last row of Controls, and 3 Body's page, which the app's own corner opens, was here as well
OF_PANEL = ("level", "contrast", "fps", "top", "rotate_auto")  # the settings of table() that are on the Panel page; the rest of them are the Desktop page


# Favorites (Kevin, 2026-12-26: "make a favorites list in settings that shows near the top. make holding A add remove
# from favorites"). A favorite is a row, known by its page (as main()'s page[0] has it) and its word, which its value
# changing leaves as they are: (page, word). They are one line of the settings file, in the order they were made:
#     favorites=panel/Brightness,magnets/Hold%20to%20click,panel/Data%20kbit%2Fs
# the word with all but letters, digits and _ . - ~ as %XX, so that no space is in the value (the rule of this file:
# bound(), below), and a word's own comma or slash is not taken for the line's.
def favorites_of(line):  # the file's line -> [(page, word)], each once
    return list(dict.fromkeys((page, unquote(word)) for page, _, word in (one.partition("/") for one in line.split(",")) if page and word))


def favorites_line(favs):  # ...and the line of them
    return ",".join(page + "/" + quote(word, safe="") for page, word in favs)


def toggled(favs, one):  # A held on a row: it is the last of the favorites now, or, if it was one, one no more
    return [f for f in favs if f != one] if one in favs else favs + [one]


def favorable(page, word, value):
    """Can A held make a favorite of this row? Any row of a page with a name that is no way to another page: not
    "< Back", not a row of the first page (a category), not one that only leads on (">"); and no row of a page made
    for the moment (an action's Yes and Cancel, Testolomew's left-overs: their `page` is no word)."""
    return isinstance(page, str) and page not in ("first", "favorites") and not word.startswith("< Back") and value != ">"


def favorite_rows(favs, rows_of):
    """The Favorites page: each favorite's row as its own page has it now, in the order they were made
    -> [((page, word), the row)]. rows_of(page) -> that page's rows, asked once a page. A favorite whose row is not
    there (a lever of a Hubba that is not running, a page there no longer is) is left out, and is no error."""
    pages = {key: rows_of(key) for key in dict.fromkeys(key for key, _ in favs) if key not in ("first", "favorites")}
    return [(fav, row) for fav in favs for row in [r for r in pages.get(fav[0], []) if r[0] == fav[1]][:1]]


def first_rows(favs):  # the first page's rows: the categories, and over them "Favorites" once there is one ("near the top")
    return ["Favorites"] * bool(favs) + FIRST


def table(light):  # the desktop's own settings (the Panel page's first rows and the Desktop page) -> (the row's word, the setting, its values in order, their names, the value when the file has none, begin again)
    apps = sorted(os.path.basename(p)[:-4] for p in glob.glob(HERE + "/apps/*.xpm"))
    rows = [("Skin", "skin", ["mac", "light"], {"mac": "Mac", "light": "Light"}, "mac", True),
            ("Brightness", "level", LEVELS, {v: f"{round(100 * int(v) / OWN)} %" for v in LEVELS}, "4096", False,
             "The panel's brightness: how bright the screen's white is. 100 % is what Hubba's own patterns show at; over that is more, up to 800 %, which is all the panel's chips can do. The panel itself is turned up and down, not the picture. The probe's light goes over it by its boost (LEDs), as far as there is room. Mind the supply: a screen full of white draws as much more as the figure says."),
            ("Contrast", "contrast", CONTRASTS, {v: v + " %" for v in CONTRASTS}, "100", False,
             "The picture's middle tones. Under 100 % lifts them, so that dim colours show on the LEDs; over 100 % darkens them, so that colours are deeper. White and black stay as they are."),  # (Kevin, 2026-12-13: "idk what contrast even does")
            ("Desktop", "colour", list(COLOURS), COLOURS, "336699", False),
            ("At start", "startup", ["none"] + apps, {"none": "Desktop"}, "none", False),
            ("Frames", "fps", FRAMES, {v: v + " /s" for v in FRAMES}, "60", False),
            ("Rotation", "top", ["left", "right"], {"left": "0 deg", "right": "180 deg"}, "left", True),  # (begun again: `session` hands the top to deskd.py and to Hubba once, at the start)
            ("Auto rotate", "rotate_auto", ["off", "on"], {}, "off", False),  # the top by the tilt sensor, live, no app ended (deskd.py: auto_turn); off: Rotation's
            ("Dream after", "dream_after", ["0", "60", "120", "300", "600", "1800"], {"0": "never", "60": "1 min", "120": "2 min", "300": "5 min", "600": "10 min", "1800": "30 min"}, "300", False),
            ("Sleep after", "sleep_after", ["0", "60", "300", "600", "1800", "3600"], {"0": "never", "60": "1 min", "300": "5 min", "600": "10 min", "1800": "30 min", "3600": "1 h"}, "600", False),  # nobody at it this long, and it has not been moved: the panel goes out, the board stays up; a touch or picking it up brings it back (deskd.py: sleep)
            ("Desk mode", "desk_mode", ["off", "on"], {}, "off", False),  # on: with a computer on the USB socket it does not sleep (a charger cannot be seen; it never powers off with a computer there)
            ("Off after", "off_after", ["0", "900", "1800", "3600", "7200"], {"0": "never", "900": "15 min", "1800": "30 min", "3600": "1 h", "7200": "2 h"}, "3600", False),  # nobody at it this long: the board powers off (deskd.py; not with a computer on its USB socket). The key starts it again  # nobody at it this long: the dream (deskd.py)
            ("Dream", "dream", ["dream"] + [a for a in apps if a not in ("dream", "3body")], {"dream": "three bodies"}, "dream", False)]  # ...and what is dreamt: the quiet picture, or any app (which deskd.py ends when someone comes)
    return [r for r in rows if not (light and r[1] == "colour")]  # (the light skin is black)


def magnets():  # the Magnets page's settings, likewise (probe.py and deskd.py have what each does)
    return [("Magnet probe", "probe", ["on", "off"], {}, "on", False),
            ("Hold to click", "probe_dwell", DWELLS, {v: "%.2f s" % float(v) if float(v) else "off" for v in DWELLS}, "1.2", False),
            ("Probe flip", "probe_flip", ["none", "x", "y", "xy"], {}, "x", False),
            ("Sensitivity", "fit_sense", list(SENSE), {v: v + " of 5" for v in SENSE}, "4", False),
            ("Touch at", "probe_touch", TOUCHES, {v: v + " mm" for v in TOUCHES}, "12", False),
            ("Corners", "probe_corner", ["0", "2", "4", "6", "8"], {v: "+" + v + " mm" for v in ("0", "2", "4", "6", "8")}, "4", False),
            ("Compass in fit", "fit_compass", ["off", "on"], {}, "off", False)]  # (Kevin, 2026-12-28: "optionally use the compass in the magnetometer fit": the compass's word on the earth's field, once Iron calibrate has measured how the two lie; probe.py's kept_levers hands it over)


def controls():  # the Controls page's settings: the trackball (deskd.py turns and scales its steps) and the tilt sensor (../tilt.h: how the chip lies)
    return [("Ball turn", "ball_turn", ["0", "1", "2", "3"], {v: v + "/4 turn" for v in "0123"}, "0", False),
            ("Ball speed", "ball_speed", ["0.5", "0.75", "1", "1.5", "2", "3", "4"], {}, "1", False),
            ("Ball glide", "ball_glide", ["0", "0.3", "0.5", "0.7"], {"0": "off"}, "0.5", False),
            ("Tilt turn", "tilt_turn", list("01234567"), {}, "4", False)]


def clicks():  # the Clicks page (a category of the first page): which of the clicker's two relays plays each kind of click (probe.py: CLICK_RELAYS; deskd.py says them to Hubba, and plays the kind changed)
    words = {"a": "A", "b": "B", "step": "Drum turn", "drum": "Drum click", "roll": "Ball roll", "ball": "Ball click", "tap": "Probe tap", "ask": "Apps"}  # (Kevin, 2026-12-26: "add separate options for A, B, drum click, ball movement, ball click". ask: whatever an app asks for)
    # "Softer" (Kevin, 2026-12-26: "let's make an even softer click for the ball by pulsing for a shorter duration and make it selectable in the menu"): the soft relay, each pulse cut to the last row's milliseconds. On every row: the ball's two are what he asked it for
    return [(words[kind], "click_" + kind, list(CLICK_WORDS), {}, relay, False) for kind, relay in CLICK_RELAYS.items()] + [
        ("Soft ms", "click_long", CLICK_LONGS, {v: v + " ms" for v in CLICK_LONGS}, CLICK_LONG, False),  # (2026-12-27, "widen the spread a bit between the 2 strengths": Soft's own length, beside Softer's; each step is heard)
        ("Softer ms", "click_short", CLICK_SHORTS, {v: v + " ms" for v in CLICK_SHORTS}, CLICK_SHORT, False),
        ("Fast roll +", "click_fast", CLICK_FASTS, {v: "+" + v + " ms" if v != "0" else "off" for v in CLICK_FASTS}, CLICK_FAST, False)]  # (2026-12-27, "a softer ball roll gets longer the faster its moving": the Ball roll's click, that much longer at the fastest roll)


READY_S, ROLL_S = 1.0, 3.0
WAYS = ("up", "down", "left", "right")


class BallSetup:
    """The Controls page's "Ball set-up": the ball rolled up, down, left and right as the row says, READY_S to get
    going and ROLL_S of rolling each, and from what its four lines counted meanwhile which line is which way
    (probe.py: ball_lines). look() is given the lines' counts each time the row is drawn (once a second)."""

    def __init__(self):
        self.began, self.base, self.seen = 0.0, None, []  # when this way's turn began (0: not running), the counts as its rolling began, each way's steps so far
        self.again = False  # the last run found too little to go by, and kept nothing

    def start(self, now):
        self.began, self.base, self.seen = now, None, []

    def look(self, now, counts):  # -> the ball_map found, once, as the fourth roll ends; None any other time
        if not self.began:
            return None
        if self.base is None:
            if now - self.began >= READY_S:
                self.base = counts
        elif now - self.began >= READY_S + ROLL_S:
            self.seen.append([b - a for a, b in zip(self.base, counts)])
            self.began, self.base = now, None
            if len(self.seen) == 4:
                self.began = 0.0
                return ball_lines(self.seen)
        return None

    def says(self, now):  # the row's right half while it runs: which way to roll, and for how long yet
        return "%s %d" % (WAYS[len(self.seen)].upper(), max(1, round(self.began + READY_S + ROLL_S - now)))


def whole_to(path, text):  # a small file of the run folder, written
    with open(path, "w") as f:
        f.write(text)


def bodies():  # the 3 Body page's settings: the app's own (dream.py: WISHES; it reads them whenever the file changes)
    return [("Bodies", "body_count", ["2", "3", "4", "5", "6"], {}, "3", False),
            ("Edges", "body_edges", ["open", "loop", "bounce"], {}, "open", False),  # a body that leaves is gone; out at one edge is in at the other; walls
            ("Reset", "body_reset", ["left", "leaves", "never"], {"left": "one left", "leaves": "one leaves", "never": "never"}, "left", False),  # a new system by itself: when only one body is left on the screen; as soon as one leaves it; never
            ("Size", "body_size", ["0", "1", "2", "3", "4"], {"0": "1 px", "1": "3 px", "2": "5 px", "3": "7 px", "4": "9 px"}, "2", False),
            ("Speed", "body_speed", ["0.25", "0.5", "1", "2", "4"], {v: v + " x" for v in ("0.25", "0.5", "1", "2", "4")}, "1", False),
            ("Trails", "body_trails", ["on", "off"], {}, "on", False),
            ("Probe pull", "body_pull", ["0", "0.5", "1", "2"], {"0": "none", "0.5": "weak", "1": "normal", "2": "strong"}, "1", False)]


def tops(apps):  # the "Top menu" page's settings: which apps stand on the Light skin's first list themselves, the others being in its folders (probe.py: on_top; deskd.py: shelves)
    return [({"3body": "3 Body"}.get(a, a.capitalize()), "top_" + a, ["no", "yes"], {"no": "in folder", "yes": "on top"}, "yes" if a in TOP else "no", False) for a in apps]


def lights(apps):  # the "Light in apps" page's settings: the probe's light while each app has the screen (probe.py: light_in; deskd.py does it), and how bright "dim" is
    return [({"3body": "3 Body"}.get(a, a.capitalize()), "light_in_" + a, ["full", "dim", "off"], {}, LIGHT_IN.get(a, "full"), False) for a in apps if a not in ("hubba", "testolomew")] + [
        ("Dim is", "light_dim", ["0.1", "0.15", "0.2", "0.25", "0.3", "0.4", "0.5"], {v: f"{round(float(v) * 100)} %" for v in ("0.1", "0.15", "0.2", "0.25", "0.3", "0.4", "0.5")}, "0.2", False)]  # (0.2 of the light is 123 of 255 on the screen: about the least the LEDs show. Under it "dim" is as good as off)


STOPS = {"level"}  # the settings a tap never turns over, were they cut to two values: one tap must not take the brightness from the least to the most (the supply)


def stepped(values, now, way, default, stops=False):
    """The value `way` places on from `now` (back, under 0): round and round for a value of
    two that a tap turns over, held at the ends if it `stops`, as every value in an editor
    does (a slider's knob does not go round). One the list does not have (set by hand)
    becomes the default."""
    if now not in values:
        return default
    i = values.index(now) + way
    return values[min(max(i, 0), len(values) - 1)] if stops else values[i % len(values)]


def editor_of(at, shown, turns=True):
    """A row's editor, as listapp.py takes it, from the setting's values as they are shown,
    in order, and the place of the one it has. Two values: None, a tap turns it over (unless
    it never `turns`: STOPS). Numbers: (the place, how many), to slide along. Words: (the
    place, the words), to choose from. One value alone (an older Hubba's list of its
    levers, which has no more): (the place, 1), of which listapp makes "-" and "+" only."""
    if len(shown) == 2 and turns:
        return None
    return (at, len(shown)) if len(shown) < 2 or shown[-1].lstrip("-")[:1].isdigit() else (at, shown)


def menu(text):
    """Testolomew's menu -> [(page, label, kind, least, most, step, unit, [names], help)]: nine things a line, between tabs."""
    out = []
    for line in text.splitlines():
        page, label, kind, lo, hi, step, unit, names, words = line.split("\t")
        out.append((page, label, kind, float(lo), float(hi), float(step), unit, names.split(",") if names else [], words))
    return out


def lever(label):  # Hubba's name for an item of Testolomew's: "Hz halved at" -> hz_halved_at
    return label.lower().replace(" ", "_")


def where(item, have):
    """What stands behind an item of Testolomew's here: "bound" (made by hand: BOUND), "lever" (a number, a toggle or a choice whose
    name Hubba's list `have` has), or "rest" (nothing on Hubba: its help is all that is shown)."""
    if item[:3] in BOUND:
        return "bound"
    return "lever" if item[2] in ("number", "toggle", "choice") and lever(item[1]) in have else "rest"


def span(lo, hi, step):  # a number's values in order, written as short as they go
    return ["%g" % (round(lo + n * step, 6) + 0.0) for n in range(round((hi - lo) / step) + 1)]


def nearest(values, now):  # the place of the value nearest a number (0 for what is no number)
    try:
        return min(range(len(values)), key=lambda n: abs(float(values[n]) - float(now)))
    except ValueError:
        return 0


def whole(lines):
    """The settings file written whole: beside, onto the card, renamed over. The plug is this
    thing's only off switch: pulled in the middle of this, the file is the old one or the new
    one, never an empty one (which would take the calibration with it)."""
    with open(FILE + ".new", "w") as f:
        f.writelines(lines)
        f.flush()
        os.fsync(f.fileno())
    os.replace(FILE + ".new", FILE)


def forget(*starts):  # the settings whose lines begin so, out of the file
    whole([line for line in text_of(FILE).splitlines(True) if not line.startswith(starts)])


def knobs(text):  # Hubba's list of its settings (the `knobs` file: "name=value   # ...") -> {name: value}
    return {name: value.strip() for name, eq, value in (line.split("#")[0].partition("=") for line in text.splitlines()) if eq}


LONG = 250  # a lever of more values than this is listed thinned (listed_at): the widest of the light's have four hundred, and a slide is fifty-five


def listed_at(n, first, last):
    """Is the n-th value of a long range one of those Settings lists, the range's first being `first` steps
    from nought and its end the `last`-th: every step for the first forty, then every fifth to the hundredth,
    then every tenth, and the end. So "spot by speed", 0 to 40 by tenths, is tenths to 4, halves to 10 and
    ones to 40: as fine as it was where it was, and its far end two slides away, not eight."""
    k = n + first
    return n <= 40 or n == last or (k % 5 == 0 and n <= 100) or k % 10 == 0


@functools.lru_cache(maxsize=4)  # the same text, the same answer, worked out once: the LEDs page asks once a row, every second, and that was half of every second of the board's time (measured 2026-12-13 18:10, with it open under him: 28 readings, 519 ms). What comes back is one dict for all who ask: read, never changed
def glow_levers(text):
    """Hubba's list of the light's levers ("name=value # least most step", or "... # every word
    it can be") -> {name: (its value's place among its values, its values in order)}."""
    out = {}
    for line in text.splitlines():
        head, _, spec = line.partition("#")
        name, eq, value = head.partition("=")
        words = spec.split() or [value.strip()]  # (a Hubba from before the values were listed: the one it has, stepped by Hubba itself)
        if not eq:
            continue
        try:
            lo, hi, step = (float(w) for w in words)
            last = round((hi - lo) / step)
            values = ["%g" % (round(lo + n * step, 6) + 0.0) for n in range(last + 1) if last < LONG or listed_at(n, round(lo / step), last)]
            at = min(range(len(values)), key=lambda n: abs(float(values[n]) - float(value)))
        except ValueError:  # words
            values, at = words, words.index(value.strip()) if value.strip() in words else 0
        out[name.strip()] = (at, values)
    return out


def say(lines):  # to Hubba: the `say` file, written whole
    with open(RUN + "/say.new", "w") as f:
        f.write(lines + "\n")
    os.replace(RUN + "/say.new", RUN + "/say")


def half_turned(text):
    """The settings file's lines with the calibration's map turned half round with the picture (probe.py's half_turn):
    what Rotation changes beside `top`. The sensors are on the panel, so their map goes with the picture. The ball, the
    drum, A and B and the tilt chip are on the case's side and stay as they are in the file (Kevin, 2026-12-19: with
    those turned too, "the controls are inverted from the display"; 2026-12-26, of Auto rotate's turning of them: "the
    ball is correct in one orientation and not in the other"). deskd.py has the rest: `ball_top`, `controls_top`."""
    turned = {k: v for k, v in half_turn(dict(line.rstrip("\n").split("=", 1) for line in text.splitlines() if "=" in line)).items() if k == "probe_map"}
    return [line for line in text.splitlines(True) if line.partition("=")[0] not in turned] + [f"{k}={v}\n" for k, v in turned.items()]


def shown_top(text):
    """The `desk` file's text (deskd.py writes it: "LEVEL TOP CONTRAST FPS") -> the picture's top NOW, "left" or
    "right", which Auto rotate may have turned from the one the desktop began with; None when it does not say."""
    words = text.split()
    return words[1] if len(words) > 1 and words[1] in ("left", "right") else None


def put(name, value):
    """One setting into the file, as desk/set does it, without starting a shell for it: a
    held press steps a value several times a second, and a program started on this board
    takes a third of one."""
    whole([line for line in text_of(FILE).splitlines(True) if not line.startswith(name + "=")] + [f"{name}={value}\n"])


def knob_has(said):
    """Whether the brightness is the knob's: Hubba's file `level` says "<level> knob" (../desk.h: where a knob is
    found it alone is the Brightness. Kevin, 2026-12-30: "make the knob the one source of truth". On a PC, or with
    no knob wired, the file says "<level> setting" and the row sets it as any other)."""
    words = said.split()
    return len(words) == 2 and words[1] == "knob" and words[0].isdigit()


def level_shown(saved, said):
    """Brightness as the panel has it: the knob's where it is the knob's (knob_has), else the saved one."""
    return said.split()[0] if knob_has(said) else saved


def word_of(name, fresh_s=120.0):
    """What a calibration that runs by itself says it is at (iron.py, motion.py --level: one line of a file in the
    run folder), while that is news: after two minutes the row is back to what is kept. (iron's "magnet near" stood
    on its row for an hour, 2026-12-28, over a calibration that had since been kept.)"""
    try:
        return text_of(RUN + "/" + name).strip() if time.time() - os.stat(RUN + "/" + name).st_mtime < fresh_s else ""
    except OSError:
        return ""


def text_of(path):
    try:
        with open(path) as f:
            return f.read()
    except OSError:
        return ""


def read():
    out = {}
    try:
        for line in open(FILE):
            name, eq, value = line.strip().partition("=")
            if eq:
                out[name] = value
    except OSError:
        pass
    return out


net = {"ping": None, "at": -1e9, "is": "..."}


def internet():  # asked without waiting for the answer: the list stays live
    ping = net["ping"]
    if ping and ping.poll() is not None:
        net["is"], net["ping"] = (via() if ping.returncode == 0 else "no"), None
    if not net["ping"] and time.monotonic() - net["at"] > 15:
        net["at"] = time.monotonic()
        net["ping"] = subprocess.Popen(["ping", "-c1", "-W2", "1.1.1.1"], stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    return net["is"]


def via():  # "yes, usb0": the link the way out goes by
    words = subprocess.run(["ip", "-o", "route", "get", "1.1.1.1"], capture_output=True, text=True).stdout.split()
    return "yes, " + words[words.index("dev") + 1] if "dev" in words[:-1] else "yes"


def probe_z():  # the probe's height now, mm, or None with no fit (deskd.py's `pointer` file: x y z ok ...)
    w = text_of(RUN + "/pointer").split()
    return float(w[2]) if len(w) > 3 and w[3] == "1" else None


def lifted(taps, by):
    """The calibration's rests ("x,y,z,x,y,z,...") with every z `by` higher; None if they are not whole rests."""
    v = [w for w in re.split("[ ,]+", taps.strip()) if w]
    return ",".join("%.5g" % (float(w) + by) if n % 3 == 2 else w for n, w in enumerate(v)) if v and len(v) % 3 == 0 else None


def main():
    light = os.environ.get("DESK_SKIN") == "light"
    only = "--page" in sys.argv[1:-1]  # started on one page and for it alone (3 Body's corner: `--page body`): its way back leaves the app
    page = [sys.argv[sys.argv.index("--page") + 1] if only else "first"]  # which list shows: first, panel, magnets, toy, body, lights, one of PAGES, or ("rest", ...) and ("ask", ...) (entries())
    items = menu(text_of(MENU))

    def a_setting(word, name, values, names, default, again, words=""):  # -> (the row's word, its value now, what a tap or its editor does with it, its editor: with `words` about the setting under it, if it has an editor and they are given)
        now = read().get(name, default)
        by_knob = name == "level"  # the one setting a knob on the case also sets: shown as the panel has it, stepped from the place nearest that
        if by_knob:
            said = text_of(RUN + "/level")
            now = level_shown(now, said)
            if knob_has(said):  # the knob's, and a row cannot turn a knob: it shows what the knob makes, says whose it is, and a tap does nothing
                return word, f"knob {round(100 * int(now) / OWN)} %", lambda _steps: None, None
        # ponytail: a value set by hand to one the list has not stands at the default's place in its editor, and the first change (or Cancel
        # after one) makes the default of it, as a tap always did. The nearest place, if someone keeps such values
        editor = editor_of(nearest(values, now) if by_knob and now not in values else values.index(now if now in values else default), [names.get(v, v) for v in values], name not in STOPS)

        def tap(steps):
            now = read().get(name, default)
            if by_knob:
                now = level_shown(now, text_of(RUN + "/level"))
                now = now if now in values else values[nearest(values, now)]
            new = stepped(values, now, steps, default, editor is not None)
            if new != now and again:
                if name == "top":  # the picture goes half round, and the probe's map with it (half_turned), in one write, before the desktop ends
                    whole(half_turned(text_of(FILE)))
                subprocess.run([HERE + "/set", name, new, "again"])  # (it stops the X server: the desktop begins again with it)
            elif new != now and (name, new) == ("probe", "off"):  # the only pointer a person without a keyboard has: asked first (one tap, or a probe
                ask("Probe off till restart", lambda: put(name, new))  # held over the row, turned it off for good); `session` turns it on again at every start
            elif new != now:
                put(name, new)
                if by_knob:
                    say("level " + new)  # (Hubba is told too: the level may be the one the file already had, with the knob's showing)

        return word, names.get(now, now) if now in names or not by_knob else f"{round(100 * int(now) / OWN)} %", tap, (*editor, words) if editor and words else editor

    def any_colour():  # the desktop's colour from the picker every app has (picker.py), in place of the seven named ones
        import picker
        try:
            was = int(read().get("colour", "336699"), 16)
        except ValueError:
            was = 0x336699
        chosen = picker.pick(was, "Desktop")
        if chosen is not None:
            put("colour", "%06X" % chosen)

    def hubba(line="", listing="list", until=None):  # a line for Hubba, and its list asked for again; back as soon as the list is there (Hubba looks fifty times a second), so the page shows the answer
        file = RUN + "/" + {"list": "knobs", "glow list": "glow", "track list": "track"}[listing]

        def written():
            try:
                return os.stat(file).st_mtime_ns
            except OSError:
                return 0

        before = written()
        say((line + "\n" if line else "") + listing)
        for _ in range(40):  # (0.4 s at the most: a Hubba that is not there)
            time.sleep(0.01)
            if until() if until else written() != before:  # (until: the list has what was asked for. A list that is only a new one may be the answer to
                break  # the one asked for a moment before, with the value from before the line: that was then kept, and Hubba had another)

    def lever_step(kind, name, steps):  # the light's levers (kind "glow") and the tracking's ("track"): so many of its values on (one of two is turned over, any other stops at its ends); what Hubba then has is kept as KIND_NAME
        at, values = glow_levers(text_of(RUN + "/" + kind)).get(name, (0, []))
        if not values:
            return
        to = (at + steps) % 2 if len(values) == 2 else min(max(at + steps, 0), len(values) - 1)
        if to == at and len(values) > 1:
            return  # (at its end already)
        has = lambda: glow_levers(text_of(RUN + "/" + kind)).get(name, (None, []))[0] == to
        hubba(f"fit {kind} {name}={values[to] if len(values) > 1 else '+' if steps > 0 else '-'}", kind + " list", has if len(values) > 1 else None)
        at, values = glow_levers(text_of(RUN + "/" + kind)).get(name, (0, values))
        put(kind + "_" + name, values[at])

    def lever_defaults(kind):
        hubba(f"fit {kind} defaults", kind + " list")
        forget(kind + "_")

    def lever_set(kind, name, value):  # one of Hubba's levers to a value; what Hubba then has is kept as KIND_NAME
        def has():
            now = knobs(text_of(RUN + "/" + kind)).get(name, "")
            try:
                return float(now) == float(value)
            except ValueError:
                return now == value

        hubba(f"fit {kind} {name}={value}", kind + " list", has)
        put(kind + "_" + name, knobs(text_of(RUN + "/" + kind)).get(name, value))

    def lever_row(kind, item, have):
        """A live item of Testolomew's: its value from Hubba's list, its range, unit, words and help from Testolomew's menu. Every one
        opens an editor, a toggle too: its two words to tap, and the help."""
        _, label, what, lo, hi, step, unit, names, words = item
        name, now = lever(label), have[lever(label)]
        own = glow_levers(text_of(RUN + "/" + kind)).get(name, (0, []))[1]  # Hubba's own values for it, where it lists them: its steps may be finer than Testolomew's (the spot's are fortieths)
        values = (own if len(own) > 1 else span(lo, hi, step)) if what == "number" else names
        said = values if what == "number" or now in names else ["on", "off"]  # (a toggle with words of its own, steady and burst: Hubba's are on and off)
        at = nearest(values, now) if what == "number" else said.index(now) if now in said else 0

        def to(steps):
            new = min(max(at + steps, 0), len(values) - 1)
            if new != at:
                lever_set(kind, name, said[new])

        return label, values[at] + (" " + unit if unit and what == "number" else ""), to, (at, len(values) if what == "number" else values, words)

    def fresh():  # the numbers of Hubba's `magnet` file while there is a fit (written fifty times a second): [] when it is 0.3 s old
        try:
            return text_of(RUN + "/magnet").split() if time.time() - os.stat(RUN + "/magnet").st_mtime < 0.3 else []
        except OSError:
            return []

    def ask(name, then, note=""):  # a small page of its own before it is done: the name, Yes (and a word beside it, if there is one to say), Cancel
        page[0] = ("ask", name, then, page[0], note)

    def calibrate():
        subprocess.Popen([sys.executable, HERE + "/calibrate.py"], start_new_session=True)

    def iron():  # the involved calibration of the compass and the sixteen (iron.py): a program of its own, which lives through this app's being left; its row shows the one line it says
        subprocess.Popen([sys.executable, HERE + "/iron.py", "--run"], start_new_session=True)

    def level():  # the level, measured with the thing lying face down (motion.py --level): a program of its own; its row shows the one line it says
        subprocess.Popen([sys.executable, HERE + "/motion.py", "--level"], start_new_session=True)

    def glass():  # the calibration's second step alone: the tip slid over the glass (it follows the crosses by itself)
        subprocess.Popen([sys.executable, HERE + "/calibrate.py", "--glass"], start_new_session=True)

    def bound(item):  # an item of Testolomew's that is no lever: what stands behind it here (BOUND)
        _, label, what, lo, hi, step, unit, names, words = item
        have, magnet, nothing, help_only = read(), fresh(), lambda _: None, (0, [], words)
        if label == "state":
            return label, "track" if len(magnet) > 2 else "none", nothing, help_only
        if label == "fix":
            return label, "%.0f %.0f %.0f" % tuple(float(v) for v in magnet[:3]) if len(magnet) > 2 else "none", nothing, help_only
        if label == "surface":  # the glass over the sensors: the calibration's plane's first number, or the touch height less its 2 mm
            plane = re.split("[ ,]+", have["probe_plane"].strip()) if have.get("probe_plane") else []
            values = span(lo, hi, step)
            at = nearest(values, plane[0] if plane else float(have.get("probe_touch", "12")) - 2)

            def to(steps):
                new = values[min(max(at + steps, 0), len(values) - 1)]
                if not plane:
                    return put("probe_touch", "%g" % (float(new) + 2))
                # The glass's map goes with it: every rest of the calibration (probe_taps: x, y, z each) up or down by as
                # much. Hubba reads the height from the map when it has one, so the plane's number alone moved nothing
                # (2026-12-12: Kevin took "surface" from 10 to 14.5 and it did nothing).
                taps = lifted(have.get("probe_taps", ""), float(new) - float(plane[0]))
                if taps:
                    put("probe_taps", taps)
                # (no space in a value, ever: `session` reads the file as a shell does, and "7.5, -0.002, -0.003" made it run "-0.002," as a command, 2026-12-12)
                put("probe_plane", ",".join([new] + plane[1:]))

            return label, values[at] + " mm", to, (at, len(values), words)
        if label == "strength":
            return label, magnet[11] if len(magnet) > 11 else have["probe_strength"] + " held" if have.get("probe_strength") else "free", nothing, help_only
        if label == "learn strength":
            return label, "tap", lambda _: say("fit learn")
        if label == "forget strength":
            return label, ">", lambda _: ask(label, lambda: (say("fit strength=0"), forget("probe_strength=")))
        if label == "re-zero (away!)":
            return label, "lift it: %d" % max(1, round(zero_at[0] - time.monotonic())) if zero_at[0] else ">", lambda _: ask(label, lambda: zero_at.__setitem__(0, time.monotonic() + 3))
        if label == "sensors":  # "16/16 97/s" of the status's "fit 16 of 16 TMAG sensors: ..., 97 rounds a second"
            fit = next((line for line in text_of(STATUS).splitlines() if line.startswith("fit")), "")
            n, rounds = re.search(r"(\d+) of 16", fit), re.search(r"([\d.]+) rounds a second", fit)
            return label, (n.group(1) + "/16" if n else "-") + (" %.0f/s" % float(rounds.group(1)) if rounds else ""), nothing, help_only
        if label == "calibrate 12 taps":
            return label, "done" if "probe_map" in have else "not yet", lambda _: ask("Calibrate", calibrate)
        return label, ">", lambda _: ask(label, lambda: forget("probe_map=", "probe_plane=", "probe_taps=", "probe_strength=", "probe_grid="))  # reset calibration

    def go(to):
        page[0] = to
        for key in dict.fromkeys(key for key, _ in favorites_of(read().get("favorites", ""))) if to == "favorites" else [to]:  # (Favorites: each page that has a row there, so that none comes a second late)
            if key == "panel":
                hubba()
            if isinstance(key, str) and key in PAGES and PAGES[key][1]:
                hubba(listing=PAGES[key][1] + " list")

    def touch_here():
        z = probe_z()
        if z is not None and 5 <= z <= 20:  # (resting on the glass it reads 7 to 15: a probe lifted away by then would make everything under it a press)
            put("probe_touch", str(round(z + 2)))

    zero_at, touch_at = [0.0], [0.0]  # when the new zero is to be asked for, and the resting height read (0: neither is)
    ball = BallSetup()

    def entries():
        if zero_at[0] and time.monotonic() >= zero_at[0]:
            zero_at[0] = 0.0
            say("fit zero"), say("fit zero away")  # the probe is AWAY, as the row has just asked: the zero is taken for that whatever the kept zero says (../fit.cpp, "zero away", since 2026-12-28: a plain "zero" is held against the kept one, which is what a held button asks, deskd.py). Both lines: a Hubba from before then knows only the first
        if touch_at[0] and time.monotonic() >= touch_at[0]:
            touch_at[0] = 0.0
            touch_here()
        back = ("< Back", "", (lambda _: sys.exit(0)) if only else (lambda _: go("first")))
        if page[0][0] == "ask":  # an action that asks first: nothing is done before the Yes
            _, name, then, came, note = page[0]
            return [("< Back", name, lambda _: go(came)), ("Yes", note, lambda _: (then(), go(came))), ("Cancel", "", lambda _: go(came))]
        if page[0][0] == "rest":  # items with nothing behind them on Hubba: a tap shows what Testolomew says of one, and no more
            _, came, rest = page[0]
            return [("< Back", "", lambda _: go(came))] + [(label, mine if came == "system" else "", lambda _: None, (0, [], words or "Testolomew has no words about this one.")) for mine, label, _, _, _, _, _, _, words in rest]
        if isinstance(page[0], str) and page[0] in PAGES:  # a page of Testolomew's: its items in its order, by its labels; what is live is Hubba's lever or made by hand
            mine, kind = PAGES[page[0]]
            if kind and not os.path.exists(RUN + "/say"):
                say(kind + " list")
            have = knobs(text_of(RUN + "/" + kind)) if kind else {}
            made, rest = {}, []  # the rows, by Hubba's name for the lever where there is one; the items with nothing behind them here
            if page[0] == "LEDs":  # Hubba's own: Testolomew's light has no switch, and is never brighter than its screen nor told another speed than the probe's
                listed = glow_levers(text_of(RUN + "/glow"))
                if "on" in have:
                    made["on"] = ("light", have["on"], lambda _: lever_step("glow", "on", 1))
                for name, unit, words in (("boost", " x", BOOST), ("speed_scale", " x", SPEED)):
                    if name in listed:
                        at, values = listed[name]
                        made[name] = (name.replace("_", " "), values[at] + unit, lambda steps, name=name: lever_step("glow", name, steps), (at, len(values), words))
                if "sparkle_size" in listed:  # (a Hubba from before its own sparkles has no such page)
                    made["sparkles"] = ("sparkles", ">", lambda _: go("sparkles"))
            for n, item in enumerate(items):
                if item[0] in mine and where(item, have) == "rest":
                    rest.append(item)
                elif item[0] in mine:
                    live = where(item, have) == "lever"
                    made[lever(item[1]) if live else n] = lever_row(kind, item, have) if live else bound(item)
            rows = [back] + (in_order(made) if page[0] == "LEDs" else list(made.values())) + [("In apps", ">", lambda _: go("lights"))] * (page[0] == "LEDs")  # (In apps: the light app by app, full, dim or off)
            came = page[0]
            return rows + [(f"{len(rest)} not on Hubba", ">", lambda _: go(("rest", came, rest)))] * bool(rest) + [("Defaults", "tap", lambda _: lever_defaults(kind))] * (page[0] in ("Tracking", "LEDs"))
        if page[0] == "panel":
            if not os.path.exists(RUN + "/say"):  # (never over a line Hubba has not read yet)
                say("list")  # for the next time the rows are asked for: what is shown is a second old at the most
            have = knobs(text_of(RUN + "/knobs"))
            # (0, 0): what values each has only Hubba knows, and it steps them itself ("name=+", "name=-"). So "-" and "+" alone: no slider, and
            # no Cancel, which in listapp is so many places back, and these have no places known here. ponytail: Hubba's `say` does take
            # "name=value" too (../desk.h: set_by_text): a Cancel that says the value it was could be made of that, if it is missed
            return [back] + [a_setting(*row) for row in table(light) if row[1] in OF_PANEL] + [(word, have.get(name, "?"), lambda steps, name=name: hubba(f"{name}={'+' if steps > 0 else '-'}"), (0, 0)) for name, word in PANEL] + [
                ("Re-init panel", "tap", lambda _: hubba("re-init panel"))]
        if page[0] == "body":  # 3 Body's own, opened by the app's corner alone (`--page body`: no row of the first page leads here since 2026-12-28). "New system": a file written anew, which the app sees within a second
            return [back] + [a_setting(*row) for row in bodies()] + [("New system", "tap", lambda _: whole_to(RUN + "/3body-new", "%r\n" % time.time()))]
        if page[0] == "desktop":
            return [back] + [a_setting(*row) for row in table(light) if row[1] not in OF_PANEL] + [("Any colour", ">", lambda _: any_colour())] * (not light) + [("Top menu", ">", lambda _: go("tops"))]
        if page[0] == "tops":  # (a row of the Desktop page: the way back is to there)
            return [("< Back", "", lambda _: go("desktop"))] + [a_setting(*row) for row in tops(sorted(os.path.basename(p)[:-4] for p in glob.glob(HERE + "/apps/*.xpm")))]
        if page[0] == "system":
            return [back, ("Internet", internet(), lambda _: net.update(at=-1e9, **{"is": "..."})),  # (a tap asks again)
                    ("Testolomew only", ">", lambda _: go(("rest", "system", [item for item in items if item[0] in ("camera", "play", "controls", "commands")]))),
                    ("Reboot", "tap", lambda _: ask("Reboot", lambda: say("reboot"), "then wand away")),  # (Hubba does it, being root: ../desk.h. It takes a new zero as it starts: the wand that tapped Yes has to be gone by then)
                    ("Power off", "tap", lambda _: ask("Power off", lambda: say("power off"), "button starts")),  # (as Reboot: Hubba does it. On the power bank the 5 V goes half a minute later, and its key, or the board's own button, starts it again)
                    ("About", ">", lambda _: go("about"))]
        if page[0] == "about":  # what this is, and how to get into it (the names are asked of the board: they are right whatever it is called)
            import getpass, socket
            return [("< Back", "", lambda _: go("system"))] + [(a, b, lambda _: None) for a, b in (
                ("guyghtOS", "Guyght Phone"), ("the panel", "135 x 160 LEDs"), ("its computer", "PocketBeagle 2"), ("the wand", "16 sensors"),
                ("ssh " + getpass.getuser() + "@", ""), ("  " + socket.gethostname().lower() + ".local", ""), ("the guide", "~/README.md"), ("your tools", "~/tools"))]
        if page[0] == "sparkles":  # (a row of the LEDs page: the way back is to there)
            if not os.path.exists(RUN + "/say"):
                say("glow list")  # for the next time the rows are asked for, as on LEDs
            return [("< Back", "", lambda _: go("LEDs"))] + sparkle_rows(glow_levers(text_of(RUN + "/glow")), lambda lever, steps: lever_step("glow", lever, steps))
        if page[0] == "lights":  # (a row of the LEDs page: the way back is to there)
            return [("< Back", "", lambda _: go("LEDs"))] + [a_setting(*row) for row in lights(sorted(os.path.basename(p)[:-4] for p in glob.glob(HERE + "/apps/*.xpm")))]
        if page[0] == "toy":  # the Controls page: where each is soldered and how to try it is ../controls-wiring.html and Diagnostics' Ctrl page
            ball_steps = dict(line.split("\t")[::3] for line in text_of(RUN + "/controls").splitlines() if line.startswith("ball ") and line.count("\t") == 3)  # Hubba's count of each line's steps (../toy.h)
            found = ball.look(time.monotonic(), [int((ball_steps.get("ball " + way) or "0").split()[0]) for way in WAYS])
            if found:  # kept only with three ways found at the least: a stray tap and no rolling must not leave the ball dead
                ball.again = sum(letter != "-" for letter in found) < 3
                if not ball.again:
                    put("ball_map", found), put("ball_turn", "0")  # (the turn was set against the lines as they were named)
                    put("ball_top", shown_top(text_of(RUN + "/desk")) or TOP)  # (the lines are right at the top they were rolled at: deskd.py turns them at the other, probe.py's ball_map_at)
            lines = read().get("ball_map", "")
            lost = [way for way, letter in zip(WAYS, "udlr") if lines and letter not in lines]
            return [back] + [a_setting(*row) for row in controls()] + [
                # (Kevin, 2026-12-28: "add a calibration for level (the MPU probably isn't perfctly flat, but if we place it face down we know the guyghtphone is flat": after the Yes, lay it face down on a level table; a short click, then a long one when it is done)
                ("Level", word_of("leveling") or ("done" if os.path.exists(LEVEL) else "not yet"), lambda _: ask("Level", level, "then face down")),  # (its file is `leveling`: `level` in the run folder is Hubba's, the panel's brightness)
                ("Roll the ball" if ball.began else "Ball set-up", ball.says(time.monotonic()) if ball.began else "try again" if ball.again else "no " + lost[0] if len(lost) == 1 else "%d lost" % len(lost) if lost else "done" if lines else "tap, roll",
                 lambda _: ball.start(time.monotonic()))]
        if page[0] == "clicks":  # (a category of the first page since 2026-12-28; until then a row of the Controls page)
            return [back] + [a_setting(*row) for row in clicks()]
        if page[0] == "magnets":
            z, held = probe_z(), re.search(r"\(held (\d+)\)", text_of(STATUS))
            fit = next((line for line in text_of(STATUS).splitlines() if line.startswith("fit")), "")
            left = re.search(r"\((\d+) s\)", fit)
            holder = ("away! " + left.group(1) if "take the probe far away" in fit and left else "dock it: " + left.group(1) if "put the probe in its holder" in fit and left else
                      "wait" if "teaching the holder" in fit else "not felt" if "nothing felt" in fit else "taught" if os.path.exists(HERE + "/../data/dock") else "not yet")
            # What is DONE comes first, the zero and the holder at the very top, and what is set after it (Kevin, 2026-12-27:
            # "put the rezero, holder learn, etc options at the top of its settings menu"; until then the settings came first).
            return [back] + [
                ("Re-zero", "lift it: %d" % max(1, round(zero_at[0] - time.monotonic())) if zero_at[0] else "tap, lift", lambda _: zero_at.__setitem__(0, time.monotonic() + 3)),
                ("Probe holder", holder, lambda _: ask("Probe holder", lambda: say("fit dock learn"))),  # (after the Yes: the probe far away for six seconds, then into its holder; the row counts them down)
                *([("Forget holder", ">", lambda _: ask("Forget holder", lambda: say("fit dock forget")))] if holder == "taught" else []),  # (back to how it was before it was taught)
                ("Touch = here", "keep it there" if touch_at[0] else "no fit" if z is None else f"z {z:.0f} mm", lambda _: touch_at.__setitem__(0, time.monotonic() + 1)),
                ("Calibrate", "done" if "probe_map" in read() else "not yet", lambda _: ask("Calibrate", calibrate)),  # (asked first: one stray tap replaced the calibration from its third cross on)
                ("Trace glass", "done" if "probe_grid" in read() else "not yet" if "probe_map" in read() else "calibrate 1st", lambda _: ask("Trace glass", glass) if "probe_map" in read() else None),
                ("Learn strength", held.group(1) if held and held.group(1) != "0" else "none", lambda _: say("fit learn")),  # ("none yet" was a pixel too long for the mac skin's 125: the row lost its h)
                # (Kevin, 2026-12-28: "let me trigger a more involved hard and soft iron calibration. using the magnetometer array and the compass": after the Yes, the probe far away and the thing turned every way for a minute; the row counts it down)
                ("Iron calibrate", word_of("iron") or ("done" if os.path.exists(IRON) else "not yet"), lambda _: ask("Iron calibrate", iron, "probe away")),
                *([("Forget iron", ">", lambda _: ask("Forget iron", lambda: subprocess.run([sys.executable, HERE + "/iron.py", "--forget"])))] if os.path.exists(IRON) else [])
            ] + [a_setting(*row) for row in magnets()]
        if page[0] == "favorites":  # the rows A has been held on (hold()), each as its own page has it now
            # ponytail: every page that has a favorite is made whole each time the rows are asked for (once a second), for its one or two rows,
            # and with it that page's own askings of Hubba. Fine for a handful of pages; a row made by its name alone, if this page is ever slow
            theirs = favorite_rows(favorites_of(read().get("favorites", "")), page_of)
            known[:] = [None] + [fav for fav, _ in theirs]
            return [back] + [row for _, row in theirs]
        to = {"Favorites": "favorites", "Panel": "panel", "Desktop": "desktop", "Magnets": "magnets", "Controls": "toy", "Clicks": "clicks", "System": "system"}
        return [(name, ">", lambda _, name=name: go(to.get(name, name))) for name in first_rows(favorites_of(read().get("favorites", "")))]

    def page_of(key):  # another page's rows, as it would show them just now (the Favorites page's)
        was, page[0] = page[0], key
        made = entries()
        page[0] = was
        return made

    listed = []  # the entries as listapp last had them: a tap is one of those rows', not of a list made anew (which was all the files read once more for every step of a slide)
    known = []  # what each of those rows is known by as a favorite, its own page and word (on the Favorites page too); None for one that cannot be a favorite (favorable())
    flash = [None, "", 0.0]  # the row A was last held on, as it is known; what it says of that; until when

    def rows():  # (a row's fourth thing, if it has one, is its editor: editor_of())
        listed[:] = entries()
        if page[0] != "favorites":
            known[:] = [(page[0], e[0]) if favorable(page[0], e[0], e[1]) else None for e in listed]
        if time.monotonic() < flash[2] and flash[0] in known:  # the row just made a favorite, or one no more, says so where its value is, as Touch = here says "keep it there". For that
            n = known.index(flash[0])  # second it has no editor and a tap on it is nothing: the word is not its value, and an editor opened on it would have it for one
            listed[n] = (listed[n][0], flash[1], lambda _: None)
        return [e[:2] + e[3:4] if e[3:4] and e[3] else e[:2] for e in listed]

    def hold(row):  # A held on a row (listapp.py: `held`): a favorite made of it, or one no more
        fav = known[row] if row < len(known) else None
        if fav:
            favs = toggled(favorites_of(read().get("favorites", "")), fav)
            put("favorites", favorites_line(favs))
            flash[:] = fav, "+ fav" if fav in favs else "- fav", time.monotonic() + 1  # (listapp asks for the rows at once, and again a second after)

    listapp.run("Settings", rows, lambda row, steps: listed[row][2](steps), held=hold)


def shadowed(source):
    """The locals of the functions in this source that bear the name of one of its own top-level functions, arguments
    left out: Python takes such a name for the local in the WHOLE function, so a call of the function anywhere in it
    fails. (2026-12-19: a local `table` in the Controls page's branch, and the Panel and Desktop pages would not open.)"""
    import types
    code = compile(source, "settings.py", "exec")
    own = {c.co_name for c in code.co_consts if isinstance(c, types.CodeType)}
    def inside(c):
        for k in (k for k in c.co_consts if isinstance(k, types.CodeType)):
            given = set(k.co_varnames[:k.co_argcount + k.co_kwonlyargcount])
            yield from ((k.co_name, name) for name in (set(k.co_varnames) | set(k.co_cellvars)) - given if name in own)
            yield from inside(k)
    return sorted(inside(code))


def check():
    assert shown_top("24576 left 100 45\n") == "left" and shown_top("4096 right 100 45") == "right" and shown_top("") is None and shown_top("4096 sideways") is None  # the picture's top now, for Ball set-up's `ball_top`
    assert [r[0] for r in clicks()][-3:] == ["Soft ms", "Softer ms", "Fast roll +"] and clicks()[-1][3]["0"] == "off" and clicks()[-1][3]["6"] == "+6 ms" and clicks()[-2][2] == clicks()[-3][2] and "60" in clicks()[-2][2]
    assert shadowed(open(__file__).read()) == [] and shadowed("def table(): pass\ndef f(page):\n    if page: table = 1\n    return table()") == [("f", "table")]
    assert lifted("1,2,10, 3,4,9.5", 0.5) == "1,2,10.5,3,4,10" and lifted("1,2", 1) is None and lifted("", 1) is None  # "surface" takes the glass's map with it
    assert stepped(LEVELS, "4096", 1, "4096") == "6144" and stepped(LEVELS, "4096", -1, "4096") == "2048"
    assert stepped(CONTRASTS, "150", 1, "100") == "60" and stepped(CONTRASTS, "60", -1, "100") == "150"  # round at the ends, as a value of two is turned over
    assert stepped(LEVELS, LEVELS[-1], 1, "4096", True) == LEVELS[-1] and stepped(LEVELS, "1024", -1, "4096", True) == "1024" and "level" in STOPS  # in an editor the ends hold
    assert stepped(LEVELS, "1024", 3, "4096", True) == "6144" and stepped(LEVELS, "2048", 99, "4096", True) == LEVELS[-1] and stepped(LEVELS, "6144", -9, "4096", True) == "1024"  # a slide is many places at once
    assert stepped(LEVELS, "30000", 1, "4096") == "4096"  # set by hand to something else: back to the default, not up
    assert stepped(["mac", "light"], "light", 1, "mac") == "mac" and stepped(["mac", "light"], "mac", -1, "mac") == "light"
    assert len(FIRST) == 9 and len(set(FIRST)) == 9 and all(name in FIRST for name in PAGES)  # one screen: the mac skin's window shows nine rows in its frame, the light skin's eleven
    assert half_turned("level=4096\nball_map=ruld\nprobe_map=0,-0.8,67,0.8,0,79.5\ntop=left\n") == ["level=4096\n", "ball_map=ruld\n", "top=left\n", "probe_map=0,0.8,67,-0.8,0,79.5\n"]  # Rotation: the wand's map goes round with the picture; the ball, the tilt and the rest stay
    assert "".join(half_turned("".join(half_turned("ball_map=ruld\nprobe_map=0.1,0.79,66,0.81,-0.1,80\ntilt_turn=1\n")))) == "ball_map=ruld\ntilt_turn=1\nprobe_map=0.1,0.79,66,0.81,-0.1,80\n"  # ...and back again is as it was
    assert [r[1] for r in table(True) if r[1] in OF_PANEL] == ["level", "contrast", "fps", "top", "rotate_auto"] and [r[1] for r in table(False) if r[1] not in OF_PANEL] == ["skin", "colour", "startup", "dream_after", "sleep_after", "desk_mode", "off_after", "dream"]
    assert [(r[0], r[1], r[4]) for r in tops(["sand", "3body", "tools"])] == [("Sand", "top_sand", "no"), ("3 Body", "top_3body", "no"), ("Tools", "top_tools", "yes")] and all(r[2] == ["no", "yes"] for r in tops(["x"]))
    setup, counts, found = BallSetup(), [0, 0, 0, 0], None
    assert setup.look(5.0, counts) is None  # not begun
    setup.start(100.0)
    for second in range(1, 17):  # the row drawn once a second: each way a second to get going, then three of 15 steps each on its line
        if (second - 1) % 4:
            counts[(3, 1, 2, 0)[(second - 1) // 4]] += 15  # up is the line called right, right the line called up
        assert found is None and (setup.says(100.0 + second - 0.5).split()[0] == WAYS[(second - 1) // 4].upper())
        found = setup.look(100.0 + second, list(counts))
    assert found == "rdlu" and not setup.began and setup.look(120.0, counts) is None
    for rows in (table(False), table(True), magnets(), controls(), clicks()):
        for word, name, values, names, default, *_ in rows:
            assert default in values and len(set(values)) == len(values), word
    assert [(r[0], r[1], r[4]) for r in clicks()] == [("A", "click_a", "both"), ("B", "click_b", "both"), ("Drum turn", "click_step", "main"), ("Drum click", "click_drum", "both"), ("Ball roll", "click_roll", "off"),
                                                      ("Ball click", "click_ball", "both"), ("Probe tap", "click_tap", "main"), ("Apps", "click_ask", "main"), ("Soft ms", "click_long", "12"), ("Softer ms", "click_short", "3"), ("Fast roll +", "click_fast", "6")]
    assert all(r[2] == ["main", "soft", "softer", "both", "off"] and r[3] == {} for r in clicks()[:-3]) and clicks()[-2][2][0] == "1" and clicks()[-2][3]["4"] == "4 ms" and clicks()[-3][3]["12"] == "12 ms"
    assert [r[1] for r in table(True)].count("colour") == 0 and [r[1] for r in table(False)].count("colour") == 1
    probe_row = next(r for r in magnets() if r[1] == "probe")  # the word probe.py reads, and a tap either way turns it over
    assert stepped(probe_row[2], "on", 1, probe_row[4]) == "off" and stepped(probe_row[2], "off", 1, probe_row[4]) == "on" and probe_row[4] == "on"
    light = glow_levers("on=on # off on\nscheme=height # classic height sure aim rainbow\nbright=0.7 # 0.05 1 0.05\nbright_amount=0 # -1 1 0.05\nhue_start=280 # 0 355 5\nodd line\n")
    assert light["on"] == (1, ["off", "on"]) and light["scheme"] == (1, ["classic", "height", "sure", "aim", "rainbow"]) and light["bright"][0] == 13 and light["bright"][1][13] == "0.7"
    assert glow_levers("spot=1.2\n") == {"spot": (0, ["1.2"])}  # an older Hubba's list
    assert [r[1] for r in bodies()] == ["body_count", "body_edges", "body_reset", "body_size", "body_speed", "body_trails", "body_pull"] and all(r[4] in r[2] and set(r[3]) <= set(r[2]) for r in bodies() + lights(["sand", "3body", "hubba"]))
    import dream  # (the app that reads them: every value a row can set is one it takes, and each row's default is its own)
    assert all(set(r[2]) == set(dream.WISHES[r[1][5:]]) and r[4] == dream.WISHES[r[1][5:]][0] for r in bodies())
    assert [(r[0], r[1], r[4]) for r in lights(["sand", "3body", "hubba"])] == [("Sand", "light_in_sand", "full"), ("3 Body", "light_in_3body", "off"), ("Dim is", "light_dim", "0.2")]
    spot = glow_levers("spot=0.175 # 0.1 4 0.025\n")["spot"]  # the spot in fortieths, as Hubba lists it: the LEDs page takes Hubba's own steps where it has them
    assert spot[0] == 3 and spot[1][:5] == ["0.1", "0.125", "0.15", "0.175", "0.2"] and spot[1][-1] == "4" and len(spot[1]) == 157
    boost = glow_levers("boost=2.5 # 1 8 0.5\n")["boost"]  # the LEDs page's own row: 1 to 8 by halves, as Hubba lists it
    assert boost[0] == 3 and boost[1][0] == "1" and boost[1][-1] == "8" and len(boost[1]) == 15
    assert len(light["bright"][1]) == 20 and light["bright_amount"][1][light["bright_amount"][0]] == "0" and light["hue_start"] == (56, [str(5 * n) for n in range(72)]) and len(light) == 5 and "odd line" not in light
    listed = knobs("GCLK=25000                        # 50 to 25000, default 25000 kHz. the grey-scale clock\nDCLK edges=both   # rising only to both\nno such line\n")
    assert listed == {"GCLK": "25000", "DCLK edges": "both"} and all(name == name.strip() for name, _ in PANEL)  # Hubba's list, as ../../src/menu.h writes it
    assert level_shown("24576", "196608 knob\n") == "196608" and level_shown("24576", "24576 setting\n") == "24576" and level_shown("24576", "") == "24576" and level_shown("24576", "x knob") == "24576"
    assert knob_has("196608 knob\n") and not knob_has("24576 setting\n") and not knob_has("") and not knob_has("x knob")
    assert LEVELS[nearest(LEVELS, "30000")] == "32768" and (int(LEVELS[0]), int(LEVELS[-1])) == (1024, 196608)  # (../desk.h: KNOB_LEAST, KNOB_MOST are these two)
    assert int(LEVELS[-1]) <= 196608 and str(OWN) in LEVELS  # (the note above. Raised from 8192 to 24576, knowingly, on 2026-12-13: Kevin, "brightness should actually control the panel brightness"; and to the chips' top the same evening: "it should go higher than that")
    # Testolomew's menu: every line is nine things; the name Hubba knows an item by; and each item of the four pages is one thing only
    items = menu(text_of(MENU))
    assert len(items) > 100 and {i[2] for i in items} <= {"submenu", "action", "number-action", "toggle", "number", "choice", "info"} and {p for v in PAGES.values() for p in v[0]} <= {i[0] for i in items}
    assert lever("spot by height") == "spot_by_height" and lever("Hz halved at") == "hz_halved_at" and lever("LEDs on view") == "leds_on_view"
    assert span(0.05, 1, 0.05)[13] == "0.7" and len(span(0, 355, 5)) == 72 and span(-1, 1, 0.05)[20] == "0" and nearest(span(0, 60, 0.5), "9.6") == 19 and nearest(["a"], "x") == 0
    pretend = {"track": {"tracker_on", "cursor", "tip", "smoothing", "hz_halved_at", "rest_lock", "surface", "state"}, "glow": {"on", "scheme", "bright", "spot_by_height", "full_peak", "tail_hue", "strength"}, None: set()}
    for mine, kind in PAGES.values():
        sorts = [where(i, pretend[kind]) for i in items if i[0] in mine]
        assert sorts and set(sorts) <= {"bound", "lever", "rest"}, mine
        assert all((i[:3] in BOUND) + (i[:3] not in BOUND and lever(i[1]) in pretend[kind] and i[2] in ("number", "toggle", "choice")) + (where(i, pretend[kind]) == "rest") == 1 for i in items if i[0] in mine), mine
    # the LEDs page: every lever of the light that Testolomew's two pages have is in its order, with Hubba's three; in that order, whatever order they came in, anything else after them
    theirs = {lever(i[1]) for i in items if i[0] in ("LEDs", "colors") and i[2] in ("number", "toggle", "choice")}
    assert set(LED_ORDER) - theirs == {"on", "boost", "speed_scale", "sparkles"} and LED_ORDER.index("sparkle_by") + 1 == LED_ORDER.index("sparkles") and len(set(LED_ORDER)) == len(LED_ORDER) and LED_ORDER.index("spot_by_speed") + 1 == LED_ORDER.index("speed_scale")
    assert in_order({"scheme": 1, "new one": 2, "bright": 3, "on": 4}) == [4, 3, 1, 2] and in_order({}) == []
    # the Sparkles page: two rows a thing, by Hubba's own list; none of a Hubba's that has no such levers
    asked = []
    sparks = sparkle_rows(glow_levers("sparkle=0.8 # 0 30 0.1\nsparkle_size=1 # 1 6 1\nsparkle_size_to=4 # 1 6 1\nsparkle_bright=1 # 0.05 1 0.05\nsparkle_bright_to=0.3 # 0.05 1 0.05\nsparkle_fade=0.15 # 0.05 2 0.05\n"), lambda lever, steps: asked.append((lever, steps)))
    assert [r[:2] for r in sparks] == [("size", "1 px"), ("size to", "4 px"), ("bright", "1"), ("bright to", "0.3"), ("fade", "0.15 s")] and sparks[1][3][:2] == (3, 6) and "fewest" in sparks[1][3][2] and "most sparkles" in sparks[0][3][2]
    sparks[1][2](-2), sparks[4][2](1)
    assert asked == [("sparkle_size_to", -2), ("sparkle_fade", 1)] and len(SPARKLES) == 10 and sparkle_rows(glow_levers("sparkle=0.8 # 0 30 0.1\n"), None) == []
    # a long range is listed thinned, fine at its low end, and what is set is found in it; a shorter one whole, as it was
    wide = glow_levers("spot_by_speed=3.4 # 0 40 0.1\nsparkle=30 # 0 30 0.1\nspeed_scale=1 # 0.1 20 0.1\nspot=0.2 # 0.1 4 0.025\nspot_by_height=12.3 # 0 40 0.1\n")
    at, values = wide["spot_by_speed"]
    assert len(values) == 83 and values[at] == "3.4" and values[:3] == ["0", "0.1", "0.2"] and values[40:43] == ["4", "4.5", "5"] and values[52:54] == ["10", "11"] and values[-1] == "40"
    assert wide["sparkle"][1][-1] == "30" and wide["sparkle"][0] == len(wide["sparkle"][1]) - 1 == 72
    assert len(wide["speed_scale"][1]) == 200 and len(wide["spot"][1]) == 157 and wide["spot"][1][wide["spot"][0]] == "0.2"
    assert wide["spot_by_height"][1][wide["spot_by_height"][0]] == "12"  # (a value between two of them, said by other means: the nearest)
    assert glow_levers("spot=0.175 # 0.1 4 0.025\n") is glow_levers("spot=0.175 # 0.1 4 0.025\n") and glow_levers("spot=0.2 # 0.1 4 0.025\n")["spot"][0] == 4  # one reading of one text; another text, another answer
    assert BOUND <= {i[:3] for i in items}, BOUND - {i[:3] for i in items}  # (a label Testolomew has changed would be nothing here, without a word)
    assert [where(i, pretend["track"]) for i in items if i[:2] in (("tracking", "surface"), ("tracking", "tip"), ("tracking", "accel"), ("tracking", "fit load"))] == ["bound", "lever", "rest", "rest"]
    assert [where(i, set()) for i in items if i[:2] == ("tools", "sensors")] == ["bound", "rest"]  # two of the name: the one that only tells is made by hand
    # hold to click: off, then every 0.05 s to 3 s; what the file had before these (0.8, 1.2, 2) is among them, as it was written
    assert len(DWELLS) == 61 and len(set(DWELLS)) == 61 and DWELLS[0] == "0" and DWELLS[1] == "0.05" and DWELLS[7] == "0.35" and DWELLS[-1] == "3" and {"0.8", "1.2", "2"} <= set(DWELLS)
    assert all(abs(float(b) - float(a) - 0.05) < 1e-9 for a, b in zip(DWELLS, DWELLS[1:]))
    dwell = next(r for r in magnets() if r[1] == "probe_dwell")
    assert (dwell[3]["0"], dwell[3]["0.35"], dwell[3]["1.2"], dwell[3]["3"]) == ("off", "0.35 s", "1.20 s", "3.00 s") and stepped(DWELLS, "1.2", -17, "1.2", True) == "0.35" and stepped(DWELLS, "0.35", -30, "1.2", True) == "0"
    # which editor each has: two values are turned over by a tap, numbers are slid along, words are chosen from
    how = {name: editor_of(values.index(default), [names.get(v, v) for v in values], name not in STOPS) for rows in (table(False), magnets()) for _, name, values, names, default, *_ in rows}
    assert how["skin"] is None and how["probe"] is None and how["level"] == (2, len(LEVELS)) and how["contrast"] == (2, 5) and how["fps"] == (4, 6) and how["probe_dwell"] == (24, 61) and how["fit_sense"] == (3, 5) and how["probe_touch"] == (3, 18)
    assert how["colour"] == (0, list(COLOURS.values())) and how["startup"][1][0] == "Desktop" and how["probe_flip"] == (1, ["none", "x", "y", "xy"])
    assert editor_of(1, ["12 %", "100 %"], False) == (1, 2) and editor_of(1, ["12 %", "100 %"]) is None  # the brightness cut to two steps: still no tap from the least to the most
    assert [editor_of(*light[n]) for n in ("on", "scheme", "bright", "bright_amount")] == [None, (1, ["classic", "height", "sure", "aim", "rainbow"]), (13, 20), (20, 41)] and editor_of(0, ["1.2"]) == (0, 1)
    global FILE, IRON, LEVEL, RUN  # the file's writers: a setting put, changed, taken out; nothing left beside the file
    IRON = LEVEL = RUN = "/nowhere/at/all"  # (the device's own calibration and what it says of one are not this check's)
    import tempfile
    with tempfile.TemporaryDirectory() as folder:
        FILE = folder + "/desk"
        put("a", "1"), put("b", "2"), put("a", "3"), forget("b")
        assert text_of(FILE) == "a=3\n" and os.listdir(folder) == ["desk"]
        # Settings itself on that file, listapp's window left out (and with it the "< Back" listapp puts over the first page: its own check has that): A held on rows of the Controls page, the first page with its Favorites, a favorite stepped on the Favorites page and made one no more there
        got = {}
        real, listapp.run = listapp.run, lambda title, rows, tap, held: got.update(rows=rows, tap=tap, held=held)
        try:
            main()
            first = got.copy()
            sys.argv, was = ["settings.py", "--page", "body"], sys.argv  # ...and as 3 Body's corner starts it: that page alone, which no row of the first page leads to (2026-12-28)
            main()
            sys.argv, got, alone = was, first, got
        finally:
            listapp.run = real
        assert [r[:2] for r in alone["rows"]()][:3] == [("< Back", ""), ("Bodies", "3"), ("Edges", "open")] and "3 Body" not in FIRST and [r[0] for r in got["rows"]()] == FIRST
        got["held"](0), got["tap"](FIRST.index("Controls"), 1)  # (A held on a category: nothing)
        toy = got["rows"]()
        got["held"](0), got["held"](1), got["held"](2)  # "< Back": nothing; Ball turn and Ball speed: favorites
        assert toy[1] == ("Ball turn", "0/4 turn", (0, 4)) and read()["favorites"] == "toy/Ball%20turn,toy/Ball%20speed" and got["rows"]()[1:3] == [toy[1], ("Ball speed", "+ fav")]  # (the row says so, and for that second has no editor)
        got["tap"](2, 1), got["tap"](0, 1)  # (a tap on it meanwhile: nothing.) Back: the first page has Favorites, first
        assert "ball_speed" not in read() and [r[0] for r in got["rows"]()] == ["Favorites"] + FIRST
        got["tap"](0, 1)
        assert got["rows"]()[:2] == [("< Back", ""), toy[1]]  # the Favorites page: the row as its own page has it, value and editor
        got["tap"](1, 1)  # ...and its tap: a step of its editor
        assert read()["ball_turn"] == "1" and got["rows"]()[1] == ("Ball turn", "1/4 turn", (1, 4))
        got["held"](1)  # A held on it here: one no more, and gone from the page
        assert read()["favorites"] == "toy/Ball%20speed" and [r[0] for r in got["rows"]()] == ["< Back", "Ball speed"]
        got["held"](1)  # the last one
        assert read()["favorites"] == "" and got["rows"]() == [("< Back", "")]
        got["held"](1), got["tap"](0, 1), forget("ball_turn")  # (A held on a row that is not there: nothing)
        assert [r[0] for r in got["rows"]()] == FIRST and os.listdir(folder) == ["desk"]  # none left: the first page as it was
        # Clicks, a category (2026-12-28; until then the last row of Controls, which has it no more): a relay for each kind of click as they come; a tap steps one and it is in the file; back is the first page
        got["tap"](FIRST.index("Controls"), 1)
        toy = [r[0] for r in got["rows"]()]
        got["tap"](0, 1), got["rows"](), got["tap"](FIRST.index("Clicks"), 1)  # (a tap is on the rows as they were last asked for)
        assert toy[-2] == "Level" and toy.index("Tilt turn") < toy.index("Level")  # (the level's measuring, after the tilt sensor's setting and before the ball's set-up)
        assert toy[0] == "< Back" and "Clicks" not in toy and toy[-1] in ("Ball set-up", "Roll the ball") and [r[:2] for r in got["rows"]()] == [("< Back", ""), ("A", "both"), ("B", "both"), ("Drum turn", "main"), ("Drum click", "both"), ("Ball roll", "off"), ("Ball click", "both"), ("Probe tap", "main"), ("Apps", "main"), ("Soft ms", "12 ms"), ("Softer ms", "3 ms"), ("Fast roll +", "+6 ms")]  # (every value word small, as "never" and "off" always were: Kevin's film of 2026-12-30 had "On", "off" and "Off" on one page)
        got["tap"](7, 1)
        assert read()["click_tap"] == "soft" and got["rows"]()[7][:2] == ("Probe tap", "soft")
        got["tap"](7, 1), got["tap"](10, -1), got["tap"](9, 1), got["tap"](11, -1)  # (the next word on is "softer"; its length a step down, Soft's a step up, by a millisecond since 2026-12-27; the fast roll's more a step down)
        assert read()["click_tap"] == "softer" and read()["click_short"] == "2" and read()["click_long"] == "13" and read()["click_fast"] == "5" and [r[:2] for r in got["rows"]()][7:] == [
            ("Probe tap", "softer"), ("Apps", "main"), ("Soft ms", "13 ms"), ("Softer ms", "2 ms"), ("Fast roll +", "+5 ms")]
        forget("click_short", "click_long", "click_fast", "click_tap"), got["tap"](0, 1)
        assert [r[0] for r in got["rows"]()] == FIRST and os.listdir(folder) == ["desk"]
        # Magnets: what is done comes first, the zero and the holder at the very top, and what is set after it (2026-12-27)
        got["tap"](FIRST.index("Magnets"), 1)
        names = [r[0] for r in got["rows"]()]
        assert names[:3] == ["< Back", "Re-zero", "Probe holder"] and names.index("Calibrate") < names.index("Learn strength") < names.index("Iron calibrate") < names.index("Magnet probe") and names[-2:] == ["Corners", "Compass in fit"], names
        assert "Forget iron" not in names and dict((r[0], r[1]) for r in got["rows"]())["Iron calibrate"] == "not yet"  # (none kept in the check's folder, and nothing running)
        got["tap"](0, 1)
        assert [r[0] for r in got["rows"]()] == FIRST
    # the favorites' line: read and written (no space, no bracket, no comma or slash of a word's own), a row made one and one no more, the first page, the rows of the page
    favs = toggled(toggled(toggled([], ("panel", "Brightness")), ("Tools", "re-zero (away!)")), ("panel", "Data kbit/s"))
    assert favs == [("panel", "Brightness"), ("Tools", "re-zero (away!)"), ("panel", "Data kbit/s")] and toggled(favs, favs[0]) == favs[1:] and toggled(favs[1:], favs[0]) == favs[1:] + favs[:1]
    assert favorites_line(favs) == "panel/Brightness,Tools/re-zero%20%28away%21%29,panel/Data%20kbit%2Fs" and favorites_of(favorites_line(favs)) == favs and re.fullmatch(r"[\w./%,~-]*", favorites_line(favs))
    assert favorites_of("") == [] and favorites_of("panel/Brightness,junk,/x,panel/,panel/Brightness,magnets/Hold%20to%20click") == [("panel", "Brightness"), ("magnets", "Hold to click")]
    assert first_rows([]) == FIRST and first_rows(favs) == ["Favorites"] + FIRST
    assert favorable("panel", "Brightness", "17 %") and favorable("system", "Reboot", "tap") and not any(favorable(*r) for r in (("first", "Panel", ">"), ("panel", "< Back", ""), ("desktop", "Top menu", ">"), (("ask", "Reboot"), "Yes", ""), ("favorites", "Brightness", "17 %")))
    there, sought = {"panel": [("< Back", ""), ("Brightness", "17 %", 1), ("Contrast", "100 %", 2)], "magnets": [("< Back", ""), ("Touch at", "12 mm", 3)]}, []
    assert favorite_rows([("magnets", "Touch at"), ("panel", "Gone"), ("panel", "Contrast"), ("favorites", "x"), ("first", "Panel"), ("nowhere", "y")], lambda key: sought.append(key) or there.get(key, [])) == [
        (("magnets", "Touch at"), ("Touch at", "12 mm", 3)), (("panel", "Contrast"), ("Contrast", "100 %", 2))] and sought == ["magnets", "panel", "nowhere"]  # in the order they were made; one that is gone left out; each page asked once, and never this page of itself
    print("settings.py: all of it passed")


if __name__ == "__main__":
    check() if "--check" in sys.argv else main()
