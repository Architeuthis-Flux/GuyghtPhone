#!/usr/bin/env python3
"""Draw power-guide.html: the cells, the panel's switch, the charger module, the clicker, the cell's tap and the knob as one
picture to solder from, with the breakout pad beside every header pin.

  python3 power_guide.py > power-guide.html        (or: make power-guide.html)

Why each part is there, its circuit and the module's four bench tests are in power-wiring.html; this page is only where
the wires go. The board is wiring.py's drawing and the pads are controls_wiring.py's. The switch's pin, the tap
and the pot are read from board/link.h, so a pin moved there moves here. One list, WIRES, is the picture, the
lit pins and the table; another, LADDER, is the buttons' chain, what each button reads and the check of it. The photos in
power-guide/ are Kevin's, of 2026-12-15.
"""
import base64, itertools, re
from pathlib import Path
import wiring
from wiring import place, PAD, PITCH, TOP, INK, PIN, wire_name
from controls_wiring import pad, by_name, SUPPLY, GROUND

HERE = Path(__file__).parent
POWER = wiring.POWER   # the panel's supply switch, from board/link.h
POT, TAP, CTRL = PIN[26], PIN[27], PIN[13]
CLICK = wiring.CLICK   # the clicker's pin, from link.h as the switch's is
CLICK_SOFT = wiring.CLICK_SOFT   # ...and the second, softer clicker's (2026-12-26)
# The two relays are Songle SRD-03VDC-SL-C, their coils on the cells through a resistor each: enough of it that full
# cells stay within what the coil takes, little enough that it still pulls in on the lowest cells the board runs on.
COIL, RATED, SERIES = 25.0, 3.0, 2.5   # the coil's ohms (NOT MEASURED YET: the usual figure for a 3 V, 0.36 W coil), its rated volts, the resistor's ohms
def coil_gets(cells, lost): return (cells - lost) * COIL / (COIL + SERIES)   # volts on the coil, with that much lost in the transistor
assert coil_gets(4.2, 0.1) <= 1.3 * RATED, "on full cells the coil gets over 130 % of its rating: more in series"
assert coil_gets(2.9, 0.3) >= 0.75 * RATED, "on the lowest cells the board runs on the coil gets less than it pulls in at: less in series"
def lowest_cells(series): return 0.75 * RATED * (COIL + series) / COIL + 0.3   # the cells' volts under which a coil behind so many ohms no longer pulls in (0.3 V lost in the transistor)
SOFT_RS = (4.7, 10.0)   # the soft clicker's series resistor, two to try by ear: the softer it is, the sooner it stops on cells that run down
assert lowest_cells(SOFT_RS[0]) <= 3.0 < lowest_cells(SOFT_RS[1]) < 3.5, "the page says in words where each of the two stops"
assert POWER[:2] == CLICK[:2] == "P2" and POT[:2] == TAP[:2] == "P1", "the picture has the switch's pin and the clicker's on P2 and the two analog pins on P1"

W, H, BX, BY = 1180, 740, 440, 120   # the picture, and where the board's corner is in it
BUS, JX = 26, 300                    # the ground lead down the left edge; the cells' + lead, after the fuse

def gap(row): return BY + TOP + (row - 0.5) * PITCH   # between this row of pins and the next

def into(pin, above=True):
    """Where a wire meets its pin: the height it comes in at, and the end of its path. An outer pin is met from
    the side; an inner one from the gap between two rows, the one above it or the one below."""
    x, y, row, header, left = place(pin, BX, BY)
    if (header == "P2") == left: return y, f"H{x + (-PAD if header == 'P2' else PAD) / 2}"
    return gap(row - 1 if above else row), f"H{x} V{y + (-PAD if above else PAD) / 2}"

def where(pin): return f"{pin[:2]} breakout, {'pad' if pin.startswith('P2') else 'hole'} <b>{pad(pin)}</b> <span class='dim'>({pin})</span>"

y14, t14 = into("P2.14"); gG, tG = into("P2.15"); gI, tI = into("P2.23"); gL, tL = into(POWER); yK, tK = into(CLICK)
yT, tT = into(TAP); gT, tTg = into("P1.22", above=False)
gA, tA = into("P1.14"); yW, tW = into(POT); gC, tC = into("P1.16", above=False)

# colour, heavy, state, the path, from, to, (header pin, its name on the board, its colour group)
WIRES = [
    ("red", True, "relay", f"M190,90 H{JX} V440", "cells +", "the panel's relay: its common pin. The fuse, 5 A, in this lead, close to the cells", None),
    ("red", True, "relay", f"M{JX},550 V610", "the panel's relay: NO, the pin that is open at rest", "panel +", None),
    ("black", True, "relay", f"M200,670 H{BUS} V90 H50", "panel −", "cells −. Straight back to the cells: not through the PocketBeagle, not through the module", None),
    ("black", False, "relay", f"M200,510 H{BUS}", "the panel's relay board: GND", "cells −", None),
    ("purple", False, "today", f"M380,{gI} {tI}", "the panel's relay board: IN", "3.3 V, where it went first: the panel has its supply whenever the PocketBeagle is on", ("P2.23", "3V3", "pwr")),
    ("purple", False, "later", f"M432,{gI} V{gL} {tL}", "the panel's relay board: IN", "the same wire's end, moved here: the panel then has its supply only while Hubba runs. First a meter on the pad: 3.3 V while Hubba runs", (POWER, "switch", "ctrl")),
    ("red", False, "tests", f"M200,255 H{JX}", "the joint after the fuse", "module: BATT", None),
    ("black", False, "tests", f"M200,325 H232 V368 H{BUS}", "module: GND", "cells −", None),
    ("orange", False, "tests", "M70,170 V200", "the USB-C port: V+ (VBUS)", "module: the 5V pad beside its socket", None),
    ("black", False, "tests", "M100,170 V200", "the USB-C port: GND", "module: the GND pad beside its socket", None),
    ("red", False, "now", f"M{JX},428 H170 V540", "the joint after the fuse", "the clicker's board: +, its coil's supply", None),
    ("black", False, "now", f"M40,610 H{BUS}", "the clicker's board: GND", "cells −", None),
    ("blue", False, "now", f"M180,{yK} {tK}", "the clicker's board: IN", "a pin of its own; silent until Hubba clicks it. Never on 3.3 V: there the relay is held in", (CLICK, "click", "ctrl")),
    ("red", False, "today", f"M{JX},90 H410 V{y14} {t14}", "the joint after the fuse", "the battery pin: the lead that is there today, now behind the fuse", ("P2.14", "cells +", "pwr")),
    ("black", False, "today", f"M{BUS},90 V40 H395 V{gG} {tG}", "cells −", "ground: the lead that is there today. Drawn on P2.15; leave it on the ground pin it is on", ("P2.15", "GND", "gnd")),
    ("yellow", False, "now", f"M410,90 H1130 V{yT} {tT} M830,{yT} V486 M900,{yT} V494", f"cells +, through R5 100 k. P2 breakout pad {pad('P2.14')} is the handy place, with R5 at that end", "analog 1", (TAP, "cell tap", "clk")),
    ("black", False, "now", f"M900,512 V540 H775 V{gT} {tTg} M830,514 V540", f"{TAP}, through R6 100 k and C2 100 n side by side", f"ground. The two holes are neighbours: R6 and C2 both bridge P1's holes {pad(TAP)} and {pad('P1.22')}", ("P1.22", "GND", "gnd")),
    ("grey", False, "now", "", "the knob: one outer leg", f"3.3 V on the P2 breakout, pad <b>23</b>. Not P1's hole {pad('P1.14')}: that one is the sensors' supply", None),
    ("grey", False, "now", f"M990,400 V{yW} {tW}", "the knob: the middle leg", "analog 0", (POT, "pot", "clk")),
    ("grey", False, "now", "", "the knob: the other outer leg", f"ground on the P2 breakout, pad <b>21</b>. Not P1's hole {pad('P1.16')}: that one is the sensors' ground", None),
]
STATE = {"relay": "once the relay's board is built", "tests": "after the module's three tests", "today": "today", "later": "later",
         "now": "can be wired now", "there": "as wiring.html has it"}
pins = [w[6][0] for w in WIRES if w[6]]
assert len(set(pins)) == len(pins) and all(re.fullmatch(r"P[12]\.(0[1-9]|[12]\d|3[0-6])", p) for p in pins), "two wires on one pin, or a pin that is not on a header"
assert abs(pad(TAP) - pad("P1.22")) == 1, "the tap's two pads are drawn as neighbours"
assert (TAP, pad(TAP), pad("P1.14"), pad("P1.16")) == ("P1.21", 19, 28, 26), "the page's own words name these holes by number"
for *_, (pin, name, group) in (w for w in WIRES if w[6]): wiring.used[pin] = (name, group, "power")  # lights the pin in board()


# The buttons' wire. A chain of resistors from the wire, and each button from its place on the chain to ground: a
# pressed button shorts out all that comes after it, so two at once read as the one nearer the pin and never as a
# third. Back and Next are carbon buttons, 100 ohms pressed lightly and 30 pressed hard (Kevin, 2026-12-16). The
# values are low so that this shows at the pin; those two are last because a carbon button slides to its reading
# through every reading above it, and a plain switch's reading must be one that no carbon button passes through.
PULL, GUARD = 470, 1000   # ohms: up to 3.3 V; and between the wire and the pin, where it carries next to nothing and keeps a button from shorting the pin
LADDER = [("OK", 100, False), ("A", 100, False), ("B", 100, False), ("Back", 100, True), ("Next", 510, True)]  # the button, the resistor before it, carbon
SOFT, HARD, LIGHT, CONTACT = 100, 30, 200, 10   # ohms. A carbon button pressed lightly and hard, and the most that still counts; a plain switch's own, at the most
EDGE, ROOM, TOLERANCE = 100, 50, 0.01           # counts either side of a button's readings that are still it; how far inside a real press must stay; the resistors' 1 %
PLACE = list(itertools.accumulate(r for _, r, _ in LADDER))   # the ohms of chain before each button

def reads(ohms, pull=PULL): return 4095 * ohms / (pull + ohms)   # the pin, of 4095, with that many ohms from the wire to ground
def ohms_at(reading): return PULL * reading / (4095 - reading)
def band(n): return reads(PLACE[n]) - EDGE, reads(PLACE[n] + (LIGHT if LADDER[n][2] else CONTACT)) + EDGE   # the readings that count as button n
def swing(n): return round(reads(PLACE[n] + SOFT)) - round(reads(PLACE[n] + HARD))   # how far a carbon button's reading moves between a light press and a hard one

def check_ladder():
    """Every button, alone or with any button after it held too, reads inside its own band with room to spare, with
    each resistor at either end of its tolerance and the ADC's measure as far off again."""
    bands = [band(n) for n in range(len(LADDER))]
    assert bands[0][0] > EDGE and bands[-1][1] < 4095 - 5 * EDGE and all(a[1] < b[0] for a, b in zip(bands, bands[1:])), "two buttons' readings meet, or one meets the wire at ground or at rest"
    assert all(swing(n) >= ROOM for n, b in enumerate(LADDER) if b[2]), "a carbon button pressed harder hardly moves the reading"
    for k in itertools.product((1 - TOLERANCE, 1 + TOLERANCE), repeat=len(LADDER) + 2):
        pull, scale, chain = PULL * k[0], k[1], [r * t for (_, r, _), t in zip(LADDER, k[2:])]
        for n, (name, _, carbon) in enumerate(LADDER):
            for own in ((HARD, SOFT) if carbon else (0, CONTACT)):
                for also in [None, *range(n + 1, len(LADDER))]:   # alone; with a later button pressed as hard as it goes
                    beside = None if also is None else sum(chain[n + 1:also + 1]) + (HARD if LADDER[also][2] else 0)
                    ohms = own if beside is None or not own else 1 / (1 / own + 1 / beside)
                    reading = scale * reads(sum(chain[:n + 1]) + ohms, pull)
                    assert bands[n][0] + ROOM < reading < bands[n][1] - ROOM, f"{name} can read {reading:.0f}, too near the edge of its {bands[n][0]:.0f} to {bands[n][1]:.0f}"

check_ladder()


def lead(colour, d, heavy=False, later=False):
    """A wire in the colour to use, cased like wiring.py's ribbon wires so black and white show on any background."""
    k = (" heavy" if heavy else "") + (" later" if later else "")
    return [f'<path class="halo{k}" d="{d}"/>', f'<path class="casing{k}" d="{d}"/>', f'<path class="wire{k}" style="stroke:{INK[colour]}" d="{d}"/>']

def text(x, y, s, cls="lbl", anchor="start", turned=False):
    return f'<text class="{cls}" x="{x}" y="{y}" text-anchor="{anchor}"{f" transform=\'rotate(-90 {x},{y})\'" if turned else ""}>{s}</text>'

def joint(x, y, colour): return f'<circle class="joint" cx="{x}" cy="{y}" r="4.6" style="fill:{INK[colour]}"/>'
def end(x, y): return f'<rect class="term" x="{x - 5}" y="{y - 5}" width="10" height="10" rx="1.5"/>'


def whole():
    out = [f'<svg id="whole" viewBox="0 0 {W} {H}" role="img" aria-label="Every wire of the battery supply, the two relays, the USB-C port, the cell tap and the knob, to the PocketBeagle header pins">']
    out += wiring.board(BX, BY, "power")
    # the parts
    out += ['<rect class="box" x="50" y="60" width="140" height="60" rx="10"/>', '<line class="rule" x1="50" y1="90" x2="190" y2="90"/>',
            text(120, 80, "2 × 18650", "hd", "middle"), text(120, 108, "in parallel", "sub", "middle"), text(196, 82, "+", "hd"), text(36, 82, "−", "hd")]
    out += ['<rect class="box" x="40" y="130" width="120" height="40" rx="5"/>', text(100, 147, "USB-C port", "hd", "middle"), text(100, 161, "on the case", "sub", "middle"),
            text(168, 146, "CC1 and CC2:", "sub"), text(168, 159, "5.1 k each to GND", "sub"),
            '<rect class="box" x="40" y="200" width="160" height="140" rx="5"/>', text(50, 282, "Charger module", "hd"), text(50, 296, '"1.2A CHARGE"', "sub"),
            text(50, 310, "own socket: empty", "sub"), text(70, 218, "5V", "lbl", "middle"), text(100, 218, "GND", "lbl", "middle"),
            text(190, 259, "BATT", "lbl", "end"), text(190, 299, "5V", "lbl dim", "end"), text(190, 329, "GND", "lbl", "end"),
            '<rect class="spare" x="195" y="290" width="10" height="10" rx="1.5"/>']
    out += ['<rect class="box" x="200" y="440" width="180" height="110" rx="5"/>', text(290, 492, "Panel relay", "hd", "middle"), text(290, 528, "SRD-03 and its driver", "sub", "middle"),
            text(309, 458, "common"), text(309, 543, "NO"), text(209, 514, "GND"), text(371, gI + 4, "IN", "lbl", "end")]
    out += ['<rect class="box" x="40" y="540" width="140" height="100" rx="5"/>', text(104, 590, "Clicker", "hd", "middle"), text(104, 604, "SRD-03 and its driver", "sub", "middle"),
            text(162, 558, "+", "lbl", "end"), text(48, 628, "GND"), text(172, yK + 4, "IN", "lbl", "end")]
    out += ['<rect class="box" x="200" y="610" width="180" height="100" rx="5"/>', text(290, 668, "LED panel", "hd", "middle"), text(309, 628, "+", "hd"), text(209, 674, "−", "hd")]
    out += ['<circle class="box" cx="990" cy="330" r="45"/>', '<circle class="part" cx="990" cy="330" r="15"/>', '<line class="rule" x1="990" y1="330" x2="990" y2="317"/>']
    out += [f'<rect class="part" x="{x - 3}" y="372" width="6" height="28"/>' for x in (960, 990, 1020)]
    for colour, heavy, state, d, *_ in WIRES: out += lead(colour, d, heavy, state == "later")
    # what sits on a wire, the joints, the ends
    out += ['<rect class="rbody" x="217" y="82" width="46" height="16" rx="5"/>', text(240, 76, "fuse 5 A", "sub", "middle"),
            '<rect class="rbody" x="546" y="84" width="28" height="12" rx="3"/>', text(560, 76, "R5 100 k", "sub", "middle"),
            '<rect class="rbody" x="824" y="486" width="12" height="28" rx="3"/>', text(842, 497, "R6", "sub"), text(842, 510, "100 k", "sub"),
            f'<circle class="rbody" cx="900" cy="503" r="9"/>', text(916, 500, "C2", "sub"), text(916, 513, "100 n", "sub")]
    out += [joint(JX, 90, "red"), joint(JX, 255, "red"), joint(410, 90, "red"), joint(BUS, 90, "black"), joint(BUS, 368, "black"), joint(BUS, 510, "black"), joint(BUS, 610, "black"), joint(JX, 428, "red"),
            joint(830, yT, "yellow"), joint(900, yT, "yellow"), joint(830, 540, "black")]
    out += [end(200, 255), end(200, 325), end(70, 170), end(100, 170), end(70, 200), end(100, 200), end(JX, 440), end(JX, 550), end(200, 510), end(380, gI), end(JX, 610), end(200, 670),
            end(170, 540), end(40, 610), end(180, yK)]
    # what state each part of it is in, said in the picture
    out += [text(40, 396, "THREE BENCH TESTS FIRST", "stamp"), text(40, 411, "for the module: power-wiring.html, A", "sub"),
            text(388, gI - 7, "today", "sub"), text(426, 545, "later", "sub", "end"), text(428, 250, "as today", "sub", "middle", turned=True), 
            text(12, 380, "ground: everything's − meets at the cells' −", "sub", "middle", turned=True),
            text(990, 240, "Brightness knob", "hd", "middle"), text(990, 254, "outer legs: P2 pads 23 and 21", "sub", "middle"),
            text(790, 572, "The cell's tap: can be wired now", "good"), text(790, 587, "R6 and C2 across the two pads; R5 at the cells' end", "sub")]
    return "\n".join(out + ["</svg>"])


def table():
    rows = []
    for colour, heavy, state, d, frm, to, pin in WIRES:
        swatch = f'<span class="swatch" style="background:{INK[colour]}{";height:10px" if heavy else ""}"></span>'
        rows.append(f'<tr class="{state}"><td>{swatch}{colour}{", heavy" if heavy else ""}</td><td>{frm}</td><td>{to}</td>'
                    f'<td>{where(pin[0]) if pin else ""}</td><td class="st">{STATE[state]}</td></tr>')
    return "\n".join(rows)


def photo(name): return "data:image/jpeg;base64," + base64.b64encode((HERE / "power-guide" / name).read_bytes()).decode()

def module():
    """Kevin's photo of the module, each pad named. The photo is at 190,0 and 570 by 480."""
    def call(x, y, tx, ty):  # a ring on a pad and a line out to its words
        return [f'<path class="callc" d="M{tx},{ty} L{x},{y}"/>', f'<path class="call" d="M{tx},{ty} L{x},{y}"/>',
                f'<circle class="callc" cx="{x}" cy="{y}" r="15"/>', f'<circle class="call" cx="{x}" cy="{y}" r="15"/>']
    out = ['<svg id="module" viewBox="0 0 960 480" role="img" aria-label="The charger module, each pad named">', f'<image href="{photo("module.jpg")}" x="190" y="0" width="570" height="480"/>']
    out += call(627, 311, 772, 246) + call(634, 234, 772, 246) + call(667, 364, 772, 338) + call(668, 414, 772, 430) + call(332, 364, 186, 372) + call(329, 420, 186, 372)
    out += [text(782, 228, "BATT", "hd"), text(782, 244, "the cells' +, after"), text(782, 259, "the fuse. One of these"), text(782, 274, "two: the meter says"),
            text(782, 328, "5V", "hd"), text(782, 344, "nothing on it now"),
            text(782, 420, "GND", "hd"), text(782, 436, "the cells' −"),
            text(8, 340, "5V and GND again:", "hd"), text(8, 356, "the separate USB-C"), text(8, 371, "port's V+ and GND."), text(8, 386, "Your red and black"),
            text(8, 401, "leads are on these."),
            '<rect class="pill" x="322" y="14" width="180" height="22" rx="11"/>', text(412, 29, "its own socket: left empty", "sub", "middle")]
    return "\n".join(out + ["</svg>"])


# The trackball's four lights, each bridged at the trackball to one of the ball's own four outputs: Kevin's word,
# 2026-12-18 ("i'm just wiring the leds directly to the udlr out"). No pin, no chip, no program: a light changes each
# step the ball rolls its way. Which light is on which output is his: this order only keeps the bridges from crossing.
BALL_PINS = "BLU RED GRN WHT UP DWN LFT RHT BTN GND VCC".split()   # along the trackball's edge, as read off his photo of 2026-12-16
LIGHTS = [("WHT", "white", "UP"), ("GRN", "green", "DWN"), ("RED", "red", "LFT"), ("BLU", "blue", "RHT")]   # the light's pin, its colour, the output it is bridged to
BALL_GOES = {part.split("'s ")[1].split()[0]: (pin, "1 k" in part) for name, (pin, part) in by_name.items() if name.startswith("ball")} | {"GND": (GROUND, False), "VCC": (SUPPLY, False)}
assert set(BALL_PINS) == set(BALL_GOES) | {name for name, _, _ in LIGHTS} and {to for _, _, to in LIGHTS} <= set(BALL_GOES), "a trackball pin with no place to go, or a light on a pin that is no output"

def lights():
    def x(name): return 120 + 66 * BALL_PINS.index(name)
    PINS, PADS = 200, 300
    out = ['<svg id="lights" viewBox="0 0 900 350" role="img" aria-label="The trackball: seven wires to the P2 breakout, and each of its four lights bridged to one of its own four outputs">']
    out += [f'<rect class="box" x="84" y="{PINS - 20}" width="732" height="40" rx="5"/>']
    for n, (name, colour, to) in enumerate(LIGHTS):
        out += lead(colour, f"M{x(name)},{PINS} V{140 - 28 * n} H{x(to)} V{PINS}")
    for name, (pin, guarded) in BALL_GOES.items():
        out += lead({"GND": "black", "VCC": "orange"}.get(name, "grey"), f"M{x(name)},{PINS} V236 M{x(name)},264 V{PADS}" if guarded else f"M{x(name)},{PINS} V{PADS}")
        out += [f'<rect class="rbody" x="{x(name) - 6}" y="236" width="12" height="28" rx="3"/>', text(x(name) + 11, 254, "1 k", "sub")] if guarded else []
        out += [end(x(name), PADS), text(x(name), PADS + 22, f"pad {pad(pin)}", "hd", "middle"), text(x(name), PADS + 36, pin, "sub", "middle")]
    out += [s for name in BALL_PINS for s in (end(x(name), PINS), text(x(name) - 9, PINS + 4, name, "lbl", "end"))]
    out += [text(350, PADS + 22, "P2 breakout:", "hd", "end"), text(350, PADS + 36, "header pin:", "sub", "end"),
            text(96, 246, "THE TRACKBALL", "hd"), text(96, 261, "its lights' four pins get no wire to the board", "sub"),
            text(816, PINS - 28, "its pins, as printed on it", "sub", "end"),
            text(620, 50, "ONE BRIDGE FIRST", "stamp"), text(620, 65, "then roll that way: its steps must still count", "sub"),
            text(620, 88, "330 Ω IN EACH BRIDGE", "stamp"), text(620, 103, "unless the breakout has resistors of its own", "sub"),
            text(620, 126, "ANY LIGHT ON ANY OUTPUT", "stamp"), text(620, 141, "this order only keeps the bridges apart", "sub")]
    return "\n".join(out + ["</svg>"])


def ball_table():
    rows = [(name, f"P2 breakout, pad <b>{pad(pin)}</b> ({pin})" + (", through 1 k" if guarded else "") + (": 3.3 V. Never 5 V" if name == "VCC" else "")) for name, (pin, guarded) in BALL_GOES.items()]
    rows += [(name, f"bridged to <b>{to}</b>, at the trackball's own pins") for name, _, to in LIGHTS]
    return "\n".join(f'    <tr><td class="m">{a}</td><td>{b}</td></tr>' for a, b in sorted(rows, key=lambda r: BALL_PINS.index(r[0])))


def buttons():
    taps = [370 + 100 * n for n in range(len(LADDER))]
    cuts = [215] + [x - 50 for x in taps]   # the resistors in the wire: the one at the pin, then the chain's
    out = [f'<svg id="buttons" viewBox="0 0 870 290" role="img" aria-label="Later: five buttons in a chain on one wire to {CTRL}">']
    out += lead("red", "M170,40 H270 V56 M270,84 V110") + lead("blue", "M170,110 " + " ".join(f"H{x - 14} M{x + 14},110" for x in cuts) + f" H{taps[-1]}")
    out += lead("black", f"M170,250 H{taps[-1]}")
    for x, ohms in zip(cuts, [GUARD] + [r for _, r, _ in LADDER]):
        out += [f'<rect class="rbody" x="{x - 14}" y="104" width="28" height="12" rx="3"/>', text(x, 96, "1 k" if ohms == 1000 else f"{ohms} Ω", "sub", "middle")]
    for x, (name, _, carbon) in zip(taps, LADDER):
        out += lead("blue", f"M{x},110 V172") + lead("black", f"M{x},196 V250")
        out += [f'<rect class="box" x="{x - 15}" y="172" width="30" height="24" rx="4"/>', f'<circle class="part" cx="{x}" cy="184" r="7"/>',
                text(x + 22, 182, name, "hd"), text(x + 22, 197, "carbon" if carbon else "", "sub")]
        if x < taps[-1]: out += [joint(x, 110, "blue"), joint(x, 250, "black")]
    out += ['<rect class="rbody" x="264" y="56" width="12" height="28" rx="3"/>', text(282, 74, f"{PULL} Ω", "sub"), joint(270, 110, "blue"),
            text(215, 132, "at the pin", "sub", "middle"), end(170, 40), end(170, 110), end(170, 250),
            text(160, 36, "3.3 V", "hd", "end"), text(160, 50, f"P2 pad {pad('P2.23')} (P2.23)", "sub", "end"),
            text(160, 106, "the buttons' wire", "hd", "end"), text(160, 120, f"P2 pad {pad(CTRL)} ({CTRL})", "sub", "end"),
            text(160, 246, "ground", "hd", "end"), text(160, 260, "any ground pad", "sub", "end"),
            text(430, 30, "DO NOT WIRE YET", "stamp"), text(430, 45, f"Hubba holds {CTRL} low today, for the panel's CTRL", "sub")]
    return "\n".join(out + ["</svg>"])


def ladder_table():
    def volts(reading): return f"{reading * 3.3 / 4095:.2f} V"
    rows = [("nothing", "open", "3.30 V", "4095", "any reading that is no button's")]
    for n, (name, _, carbon) in enumerate(LADDER):
        low, high = (round(x) for x in band(n))
        if carbon:
            a, b = round(reads(PLACE[n] + SOFT)), round(reads(PLACE[n] + HARD))
            rows.append((f"{name}, lightly → hard", f"{PLACE[n] + SOFT} → {PLACE[n] + HARD} Ω", f"{volts(a)} → {volts(b)}", f"{a} → {b}", f"{low} to {high}"))
        else:
            rows.append((name, f"{PLACE[n]} Ω", volts(reads(PLACE[n])), str(round(reads(PLACE[n]))), f"{low} to {high}"))
    rows.append(("the wire at ground: a short, or the pin held low", "0 Ω", "0.00 V", "0", "nothing"))
    return "\n".join("    <tr>" + "".join(f"<td>{cell}</td>" for cell in r) + "</tr>" for r in rows)


STYLE = re.search(r"<style>(.*?)</style>", wiring.PAGE, re.S).group(1)  # the look of wiring.html
DARK = re.search(r"prefers-color-scheme: dark\) \{\s*:root \{(.*?)\}", STYLE, re.S).group(1)  # ...and its dark colours, which this page wears always (Kevin, 2026-12-16)
PAGE = """<!doctype html>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Guyght Phone on batteries: where each wire goes</title>
<!-- Drawn by power_guide.py. Change it there and run `make power-guide.html`; do not edit this file. -->
<style>__STYLE__
:root {__DARK__}
main { max-width: 1240px; }
p, li { max-width: 78ch; }
#whole { min-width: 1000px; } #module { max-width: 960px; } #buttons { max-width: 870px; } #lights { max-width: 900px; }
.wire.heavy { stroke-width: 5.5; } .casing.heavy { stroke-width: 7.6; } .halo.heavy { stroke-width: 11; }
.wire.later, .casing.later { stroke-dasharray: 7 6; stroke-linecap: butt; }
.joint { stroke: var(--muted); stroke-width: 0.8; }
.term { fill: var(--ink); } .spare { fill: var(--surface); stroke: var(--muted); stroke-width: 1.2; }
.rbody { fill: var(--surface); stroke: var(--ink); stroke-width: 1.6; }
.rule { stroke: var(--rule); stroke-width: 1.5; }
svg .stamp { font: 700 12.5px var(--sans); fill: var(--warn); letter-spacing: 0.05em; }
svg .good { font: 600 12.5px var(--sans); fill: var(--addr); }
.call { stroke: #fff; stroke-width: 2; fill: none; } .callc { stroke: #000; stroke-width: 5; fill: none; opacity: 0.7; }
.pill { fill: var(--surface); stroke: var(--rule); }
.pair { display: flex; gap: 10px; flex-wrap: wrap; } .pair img { width: 425px; max-width: 100%; height: auto; border-radius: 4px; }
#list td { white-space: normal; } #list td:first-child, #list td.st { white-space: nowrap; }
#list tr.later td, #list tr.there td, #list tr.wait td { color: var(--muted); }
.dim { color: var(--muted); }
.swatch.dash { background: repeating-linear-gradient(90deg, var(--ctrl) 0 5px, transparent 5px 9px); border: 0; }
</style>
<main>
<header>
  <p class="eyebrow">Guyght Phone · PocketBeagle 2 on two 18650s</p>
  <h1>Where each wire goes</h1>
  <p>The plan of <a href="power-wiring.html">power-wiring.html</a> as a picture to solder from: the cells, the fuse, the
  two 3 V relays (one the panel's switch, one the clicker), the "1.2A CHARGE" module with its USB-C port on the case, the
  panel, the cell's tap, the knob, and the trackball, its four lights on its own outputs. Each header pin is given with the pad it is on your breakouts, since that is where
  the iron goes. The why of each part, the relay boards' circuit and the module's three bench tests are on that page.</p>
  <p class="open"><b>This page is the plan of 2026-12-16, and the device is NOT wired this way any more (2026-12-26).</b>
  What is true now is on <a href="wiring-guide.html">wiring-guide.html</a>, every wire in one drawing. What differs from the
  picture below: the "1.2A CHARGE" module was never used (the power bank's board charges the cells); the board itself runs
  from the cells on pad 14; <b>the panel's relay is gone for a P-MOSFET switch</b>, <a href="mosfet-switch.html">mosfet-switch.html</a>,
  on the same four ends (cells +, panel +, ground, pad __PPOWER__); the cell tap and the knob are in; and <b>a second, softer
  clicker has pad __PCLICK2__</b> (section 4). What still holds: the relay board's circuit, which both clickers use, and the pads of
  the tap, the knob, the switch and the first clicker.</p>
</header>

<section>
  <h2>1. All of it</h2>
  <figure>
    <div class="fig">__WHOLE__</div>
    <figcaption>The PocketBeagle is drawn as in <a href="wiring.html">wiring.html</a>: from the face its sockets are on, pins 1 and 2 at the top, P2 on the left. Lit pins
    are this page's; the names in grey are wires that are on the board already. A wire to an inner column is drawn between
    two rows of pins.</figcaption>
  </figure>
  <ul class="legend">
    <li><span class="swatch" style="background:#d93a2b;height:10px"></span>heavy: carries the panel's amps. The wire the panel has today, or thicker</li>
    <li><span class="swatch" style="background:#d93a2b"></span>thin: hook-up wire will do</li>
    <li><span class="swatch dash"></span>dashed: later, the same wire with its end moved</li>
    <li><span class="chip r"></span>a part in the wire: the fuse, a resistor, the capacitor</li>
  </ul>
  <ul>
    <li><b>The panel's relay today and later.</b> With its input on 3.3 V (pad __P23__) the panel has its supply whenever
    the board is on. Hubba has raised __POWER__ as it starts, and let it go as it stops, since the build of 2026-12-18; no
    meter has been on that pad yet. Once pad __PPOWER__ reads 3.3 V against pad 21 while Hubba runs, that one end moves to it.</li>
    <li><b>The clicker's input is never on 3.3 V.</b> There the relay is held in for as long as the board is on. It goes
    on pad __PCLICK__ (__CLICK__) and is silent until Hubba clicks it.</li>
    <li><b>Both relays run from the cells,</b> through a small resistor each. Nothing is on the module's 5V pad any more.</li>
    <li><b>The knob's outer legs are on the P2 breakout,</b> pads 23 and 21, not on P1's holes 28 and 26, which are the
    sensors' supply and ground. Pad 23 takes two wires for now: the knob's leg and the panel relay's input.</li>
    <li><b>The panel's − goes straight to the cells' −.</b> Its amps must not come back through a header pin or the module.</li>
    <li><b>Never more than one cell's volts on the tap.</b> R5 and R6 halve it for a pin that takes 3.3 V at the most.</li>
    <li><b>Before the knob is given the job "brightness", set "pot level top".</b> As it comes it is 32768, twice the level
    the panel runs at now, and on the cells a sag is the board going off.</li>
  </ul>
</section>

<section>
  <h2>2. The same, as a list</h2>
  <div class="tablewrap"><table id="list">
    <tr><th>Wire</th><th>From</th><th>To</th><th>Solder at</th><th>When</th></tr>
__TABLE__
  </table></div>
  <p>P2's breakout has pad n on pin n. P1's holes go by the number printed beside them on the side that shows (its 0.5MM
  side, the white socket), so P1.21 is hole 19 (as on <a href="controls-wiring.html">controls-wiring.html</a>, since 2026-12-25).</p>
</section>

<section>
  <h2>3. The charger module's pads</h2>
  <figure>
    <div class="fig">__MODULE__</div>
    <figcaption>Your photo of 2026-12-15. The cells go on BATT and a GND, down the edge away from the socket. Which of
    the two ringed pads is BATT is for the meter: see below.</figcaption>
  </figure>
  <ul>
    <li><b>The red and black leads in the photo are on the 5V and GND pads beside the socket,</b> not on the cells' pad.
    A cell does not go on a 5V pad.</li>
    <li><b>Which pad is BATT I cannot tell from the photo.</b> Two are by the lettering: the clean five-sided one beside
    it, and the tinned, scorched one just above, by the plated hole, which looks as if it had a wire on it once.
    With nothing connected, do they beep together? Then either. If not: a charger in the socket and no cell on the
    module, and BATT is the one that sits near a full cell's volts (about 4.2 V) against GND. A 5V pad reads 5 V.</li>
    <li><b>The separate USB-C port goes on the 5V and GND pads beside the socket,</b> where those two leads are. I take
    them to be the socket's own supply pads, which is not proven. To prove it, with nothing powered, put a C-to-A cable in the module's own socket and leave its far end loose. Of the A plug's four contacts the two outer ones are its 5 V and its ground: one of them should beep to this 5V pad and the other to the GND pad. If they do not, say so before wiring the port.</li>
  </ul>
</section>

<section>
  <h2>4. The relay boards: the two clickers</h2>
  <p>The Songle SRD-03VDC-SL-C relays off your relay board, each on a scrap of board with the same five parts:
  drawings 1 and 5 on <a href="power-wiring.html">power-wiring.html</a>. Their coils run from the cells, so none needs
  5 V. <b>Since 2026-12-26 the panel's switch is not one of these</b> (its rows below are how it was): it is the MOSFET of
  <a href="mosfet-switch.html">mosfet-switch.html</a>. <b>The second, softer clicker is one more of the same board,</b> with more
  ohms at Rs. <b>A header pin never drives a coil itself:</b> 25 Ω on 3 V is 120 mA, and on 2026-12-16 the first clicker's coil
  on its pad held the pin low. The pin goes to R3.</p>
  <div class="tablewrap"><table>
    <tr><th>Part, on each board</th><th>What</th><th>Where</th></tr>
    <tr><td class="m">relay</td><td>SRD-03VDC-SL-C</td><td>its coil between + (through Rs) and the transistor's collector</td></tr>
    <tr><td class="m">Rs</td><td>__SERIES__ Ω: one 2.2 or 2.7 Ω, or four 10 Ω side by side</td><td>in series with the coil</td></tr>
    <tr><td class="m">D1</td><td>1N4148</td><td>across the coil, its band to the + end</td></tr>
    <tr><td class="m">Q</td><td>BC337</td><td>collector to the coil, emitter to GND</td></tr>
    <tr><td class="m">R3</td><td>680 Ω</td><td>from IN to the transistor's base</td></tr>
    <tr><td class="m">R4</td><td>10 k</td><td>from IN to GND</td></tr>
  </table></div>
  <div class="tablewrap"><table>
    <tr><th>Board</th><th>End</th><th>On the board</th><th>Goes to</th></tr>
    <tr><td>the panel's relay (gone, 2026-12-26)</td><td class="m">common</td><td>the relay's common pin, and Rs to the coil</td><td>the cells' + after the fuse, heavy</td></tr>
    <tr><td></td><td class="m">NO</td><td>the pin that is open at rest</td><td>the panel's +, heavy</td></tr>
    <tr><td></td><td class="m">IN</td><td>R3 and R4</td><td>3.3 V today (pad __P23__), __POWER__ later (pad __PPOWER__)</td></tr>
    <tr><td></td><td class="m">GND</td><td>the emitter and R4</td><td>the cells' −</td></tr>
    <tr><td>the clicker</td><td class="m">+</td><td>Rs to the coil</td><td>the joint after the fuse, thin</td></tr>
    <tr><td></td><td class="m">IN</td><td>R3 and R4</td><td>__CLICK__ (pad __PCLICK__). Never 3.3 V</td></tr>
    <tr><td></td><td class="m">GND</td><td>the emitter and R4</td><td>the cells' −</td></tr>
    <tr><td></td><td class="m">contacts</td><td>all three</td><td>nothing in this plan. On the built unit each relay is wired to an LED nood that flashes with its click (blue on the soft one, pink on the first); where it joins is not drawn</td></tr>
    <tr><td>the soft clicker (2026-12-26)</td><td class="m">+</td><td>a bigger Rs to the coil: __SOFTA__ Ω still pulls in on cells down to __LOWA__ V; __SOFTB__ Ω is softer and stops under about __LOWB__ V (by the 25 Ω figure, not measured). By ear</td><td>the joint after the fuse, thin</td></tr>
    <tr><td></td><td class="m">IN</td><td>R3 and R4</td><td>__CLICK2__ (pad __PCLICK2__), which was Back's. Never 3.3 V, never the coil itself. Not before the build of 2026-12-26 is on the board: until then that pin is a button's input</td></tr>
    <tr><td></td><td class="m">GND</td><td>the emitter and R4</td><td>the cells' −</td></tr>
    <tr><td></td><td class="m">contacts</td><td>all three</td><td>nothing in this plan. On the built unit each relay is wired to an LED nood that flashes with its click (blue on the soft one, pink on the first); where it joins is not drawn</td></tr>
  </table></div>
  <ul>
    <li><b>The coil's ohms are not measured yet.</b> Rs is worked out for a 25 Ω coil: full cells must stay within 130 %
    of its 3 V, and the lowest cells the board runs on must still pull it in. Read me one coil's ohms and this page's
    own check is run again with it.</li>
    <li><b>The relay's pins, by meter:</b> the two that read tens of ohms are the coil. Of the other three, one pair beeps at rest: common and the pin that is closed at rest. The one left over is NO. To tell common from the other, put the cells on the coil through Rs: the pin that now beeps to NO is common.</li>
    <li><b>Each board on the bench:</b> the cells on + and GND, IN touched to 3.3 V: a click, and common beeps to NO.
    While it is in, the transistor's collector should read under 0.3 V against GND; if it reads more, R3 becomes 470 Ω.</li>
    <li><b>The wand must not open the panel's relay.</b> With it held in, pass the wand's magnet right over it: the
    contact has to stay closed, or the panel goes dark at a touch. Mount both relays away from the sixteen sensors.</li>
    <li><b>The contact closes onto the panel's capacitors</b> while the board runs from the same cells. If the board
    restarts the moment the relay closes, say so: the board's lead then gets its own run to the cells.</li>
    <li><b>Neither relay may click before Hubba starts,</b> once they are on their own pins.</li>
    <li><b>A click with the wand away</b> must leave the status at "no magnet".</li>
  </ul>
</section>

<section>
  <h2>5. The USB-C port on the case</h2>
  <p class="open"><b>Since 2026-12-25 this socket has a page of its own, <a href="usb-guide.html">usb-guide.html</a>:</b>
  the charger is the power bank's board now, the socket also carries the data to the header, and its breakout's pads
  are known. What follows is the module's plan of the 15th.</p>
  <p>I could not open the listing you linked (Amazon refused the page), so this is by what such ports have, not by
  yours. I take it to be the charging port, wired to the module. Tell me what is printed at its pads, or how many
  wires it has.</p>
  <div class="tablewrap"><table>
    <tr><th>On the port</th><th>Goes to</th></tr>
    <tr><td class="m">V+ (VBUS, VCC, the red wire)</td><td>the module's 5V pad beside its socket</td></tr>
    <tr><td class="m">GND (the black wire)</td><td>the module's GND pad beside its socket</td></tr>
    <tr><td class="m">CC1, CC2</td><td>5.1 k from each to the port's GND, unless the port has two small resistors on it already</td></tr>
    <tr><td class="m">D+, D−</td><td>nothing</td></tr>
  </table></div>
  <ul>
    <li><b>Without the two 5.1 k a C-to-C cable gives no power.</b> A port with only two wires and no resistors inside
    charges from an A-to-C cable and from nothing else.</li>
    <li><b>Never a cable in this port and one in the module's own socket at once.</b></li>
    <li><b>This port only charges.</b> The Mac still reaches the PocketBeagle through the PocketBeagle's own socket. If
    that is the socket you meant, say so.</li>
  </ul>
</section>

<section>
  <h2>6. Later: the five buttons on one wire</h2>
  <figure>
    <div class="fig">__BUTTONS__</div>
    <figcaption>Not before Hubba has let go of __CTRL__. That pad carries the panel's CTRL today (the ribbon's __CTRLWIRE__
    wire), which first moves to a ground pad. Hubba does not read this wire yet either: that is written once the CTRL wire
    has moved.</figcaption>
  </figure>
  <ul>
    <li><b>A chain, not five branches.</b> Each resistor sits between one button and the next, and each button goes from
    its place on the chain to ground. A pressed button shorts out all that comes after it, so two at once read as the
    one nearer the pin, never as a third. Held together, A hides B: if a game needs both at once, those two stay on
    their own pins and come off the chain.</li>
    <li><b>Back and Next go last, in that order.</b> They are the carbon ones, and a carbon button slides down to its
    reading through every reading above it. Last in the chain, there is only Next's above Back's and nothing above
    Next's. OK, A and B are taken to be plain switches: if one of them is carbon too, the order changes.</li>
    <li><b>How hard:</b> the values are low so that a carbon button's own 100 to 30 Ω shows at the pin. Back's reading
    moves __SWINGBACK__ of 4095 between a light press and a hard one, Next's __SWINGNEXT__.</li>
    <li><b>The 1 k at the pin</b> carries next to nothing, so it moves a reading by a few counts at the most. With it no
    button can short the pin, whatever the pin is made to do.</li>
    <li><b>1 % resistors,</b> as the kits are. With 5 % ones a reading can stray out of its button's band. If a kit lacks a
    value, put the nearest in <code>LADDER</code> in power_guide.py and run it: its check says whether that holds.</li>
    <li><b>What it cannot tell:</b> Back touched far too lightly to count (about __FROM__ to __TO__ Ω) and held still there
    reads as Next. A press on its way down passes through that in a moment: the reading, when it is written, waits
    for a press to stop moving before it takes it.</li>
  </ul>
  <div class="tablewrap"><table>
    <tr><th>Pressed</th><th>From the wire to ground</th><th>At the pin</th><th>Reading (of 4095)</th><th>Counts as it</th></tr>
__LADDER__
  </table></div>
  <p>The readings are worked out, not measured: how the ADC's measure sits against this 3.3 V is not known, and the
  check allows it 1 %. With the chain on, the first thing is to read each button raw and trim the bands.</p>
  <p>This frees the five buttons' pins: __FREED__. The drum's two turning lines stay on theirs: an analog input is read
  some hundred times a second, enough for a button and not for a knob being spun.</p>
</section>

<section>
  <h2>7. The trackball: its eleven wires, the four lights on its own outputs</h2>
  <figure>
    <div class="fig">__LIGHTS__</div>
    <figcaption>Each light is bridged to one of the ball's four outputs, at the trackball's own pins. No pin of the
    board, no chip, no program. The pin order is as I read it off your photo of 2026-12-16, seen small: go by the
    print on the board.</figcaption>
  </figure>
  <ul>
    <li><b>What the lights do.</b> An output changes level once for each step the ball rolls its way. So a light
    blinks while the ball rolls that way, and rests lit or dark as the roller stopped. Hubba cannot switch them:
    P2.31 carries nothing: it is Next's, a button that is not fitted. P2.19, Back's until 2026-12-26, is the soft clicker's (section 4); P1.29 has the ball's press.</li>
    <li><b>The same four lines are what the board reads.</b> A light that drags its line's level makes that
    direction stop counting. Whether one does cannot be told from here: what the ball's outputs can feed is not
    known, nor whether the breakout has resistors for its lights. So:</li>
    <li><b>One bridge first, through 330 Ω.</b> Roll the ball that way: the light changes with each step. Then, on
    the panel, Diagnostics, the Ctrl page: that line's steps must still count as they did, and the pointer still
    move that way. With a meter from that line to ground, its two levels should be over 2.4 V and under 0.6 V
    (the board's inputs need about 2.0 V and 0.8 V: these leave some room). Then the other three, each checked the same.</li>
    <li><b>If the steps stop counting:</b> a larger resistor in that bridge, 1 k to 2.2 k (dimmer, less drag).
    If no value both lights and counts, the lights need a transistor each, or pins of their own.</li>
    <li><b>The 330 Ω stays in each bridge</b> unless the breakout has resistors of its own. To find out, with RED and
    no other (a white or a blue one stays under 20 mA with no resistor at all): RED's pin to 3.3 V (or to ground,
    if that is what lights it) through the meter on its mA range, for a moment. Under 20 mA: it has, and the
    bridges can be plain wire. Over 20 mA: take it off at once, it has none.</li>
    <li><b>High or low.</b> A light may be the one that glows when touched to 3.3 V or the one that glows when
    touched to ground. Either works here: it only says on which level of its line it is lit.</li>
    <li><b>Bridge at the trackball, not at the breakout pads.</b> RHT's 1 k stays between the bridge and
    P2 pad 25: the board itself may drive that pin until Hubba starts.</li>
    <li><b>Red will be the bright one.</b> White, blue and perhaps green need about 3 V themselves, so from a
    3.3 V output they may be faint or dark. Red needs the least, and is the one most able to drag its line.</li>
    <li><b>BTN before it is soldered:</b> it must not beep to GND with the ball at rest. Two of the breakout's leads
    look black in the photo.</li>
  </ul>
  <div class="tablewrap"><table>
    <tr><th>The trackball's pin</th><th>Goes to</th></tr>
__BALL__
  </table></div>
</section>

<section>
  <h2>Not on this page</h2>
  <ul>
    <li><b>The green CN3302 board ("2S 3S 4S"): never on this pack.</b></li>
    <li>The black YW-B02 power-bank board: not used, it can run backwards through a C-to-C cable.</li>
    <li>The tiny black charger (LTH7R): not used.</li>
    <li>Your Zettler relay board: not used now. The two 3 V relays do both jobs from the cells.</li>
  </ul>
</section>
</main>
"""

if __name__ == "__main__":
    print(PAGE.replace("__STYLE__", STYLE).replace("__DARK__", DARK).replace("__SERIES__", f"{SERIES:g}").replace("__WHOLE__", whole()).replace("__TABLE__", table()).replace("__MODULE__", module())
          .replace("__BUTTONS__", buttons()).replace("__LIGHTS__", lights()).replace("__BALL__", ball_table())
          .replace("__LADDER__", ladder_table())
          .replace("__SWINGBACK__", str(swing(3))).replace("__SWINGNEXT__", str(swing(4)))
          .replace("__FROM__", str(int(round(ohms_at(band(4)[0]) - PLACE[3], -1)))).replace("__TO__", str(int(round(ohms_at(band(4)[1]) - PLACE[3], -1))))
          .replace("__FREED__", ", ".join([PIN[16], PIN[18], by_name["A"][0], by_name["B"][0]]))  # (Back, 17: no pin since 2026-12-26)
          .replace("__CLICK2__", CLICK_SOFT).replace("__PCLICK2__", str(pad(CLICK_SOFT))).replace("__SOFTA__", f"{SOFT_RS[0]:g}").replace("__SOFTB__", f"{SOFT_RS[1]:g}")
          .replace("__LOWA__", f"{lowest_cells(SOFT_RS[0]):.1f}").replace("__LOWB__", f"{lowest_cells(SOFT_RS[1]):.2f}")
          .replace("__POWER__", POWER).replace("__PPOWER__", str(pad(POWER))).replace("__CLICK__", CLICK).replace("__PCLICK__", str(pad(CLICK))).replace("__P23__", str(pad("P2.23")))
          .replace("__CTRLWIRE__", wire_name(26)).replace("__CTRL__", CTRL))
