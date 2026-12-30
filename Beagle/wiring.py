#!/usr/bin/env python3
"""Draw wiring.html: what is on every pin of the PocketBeagle 2's two headers, from the code's own pin tables.

  python3 wiring.py > wiring.html        (or: make wiring.html)

The header pins are read from the three tables the program itself runs on, so a pin moved there moves
here: board/link.h (the panel, the drum, two buttons' pins, the knob, the cell tap, the panel's switch and the two clickers),
toy_pins.h (A, B, the trackball, the motion sensor) and tmag_pins.h (the sixteen Hall sensors). What no
table has is below: the panel's FPC tails, and the header's own supply, ground and USB pins, which are
sheet 16 of the board's schematic (../pocketbeagle-2-main/pocketbeagle2_sch.pdf; checked 2026-12-18).

The board is drawn from the face its two header sockets are on, the one with the microSD slot and the
UART connector (../pocketbeagle-2-main/images/pocketbeagle2-back.jpg, turned a quarter so that pins 1
and 2 are at the top): P2 on the left with its even pins outermost, P1 on the right with its odd pins
outermost. Seen from the processor's face the two headers change sides: the page's last drawing is that view.
"""
import re
from pathlib import Path

HERE = Path(__file__).parent
# main.cpp's pin number -> header pin, by the number in each row's comment
link, toy, tmag = ((HERE / name).read_text() for name in ("board/link.h", "toy_pins.h", "tmag_pins.h"))
PIN = {int(n): pin for pin, n in re.findall(r'\{"(P[12]\.\d\d)",.*//\s*(\d+) ', link)}
assert sorted(PIN) == [n for n in range(19) if n != 17] + [26, 27], "board/link.h's PINS table is not the shape this expects"  # (17, Back: no pin since 2026-12-26; its P2.19 is the soft clicker's)
POWER, CLICK, DRUM_C = (re.search(r'constexpr Pin %s = \{"(P[12]\.\d\d)"' % name, link).group(1) for name in ("POWER", "CLICK", "DRUM_C"))  # the panel's switch, the clicker, and the drum's middle leg
CLICK_SOFT = re.search(r'constexpr Pin CLICKS\[2\] = \{CLICK, \{"(P[12]\.\d\d)"', link).group(1)  # the second, softer clicker (2026-12-26)
TOY = re.findall(r'\{"([^"]+)", "(P[12]\.\d\d)", \d+, \d+, 0x[0-9A-F]+, (?:0x[0-9A-F]+|0), "([^"]+)"\}', toy)  # name, header pin, the part's pin
TOY_SUPPLY, TOY_GROUND = re.search(r'SUPPLY\[\] = "(P2\.\d\d)", GROUND\[\] = "(P2\.\d\d)"', toy).groups()
SENSORS = re.findall(r'^\s+\{"(P1\.\d\d)",.*// S(\d+)', tmag, re.M)  # header pin, the sensor's number
SENSOR_CLOCK = re.search(r'SCL = \{"(P1\.\d\d)"', tmag).group(1)
SENSOR_SUPPLY, SENSOR_GROUND = re.search(r'SUPPLY\[\] = "(P1\.\d\d)", GROUND\[\] = "(P1\.\d\d)"', tmag).groups()
assert len(TOY) == 10 and len(SENSORS) == 16, "toy_pins.h or tmag_pins.h is not the shape this expects"

# ---- what goes where ----
# the panel's FPC tail -> (signal, colour group, main.cpp's pin)
SIGNALS = {1: ("DATA1", "data", 0), 3: ("DATA2", "data", 1), 5: ("DATA3", "data", 2), 7: ("DATA4", "data", 3), 9: ("DATA5", "data", 4),
           11: ("A", "addr", 8), 13: ("B", "addr", 9), 15: ("C", "addr", 10), 17: ("D", "addr", 11), 19: ("E", "addr", 12),
           21: ("DCLK", "clk", 6), 23: ("LAT", "clk", 5), 25: ("GCLK", "clk", 7), 26: ("CTRL", "ctrl", 13)}
UNUSED = {2: "CS", 4: "SPCK", 6: "MOSI", 8: "MISO"}
PANEL_GROUNDS = {10: "P2.15", 22: "P2.21"}  # the two ground tails the ribbon has a wire on, to P2's two ground pins
# Everything else on the two headers, for the third drawing: (what it is, colour group, header pin, its short name on the board)
TOY_SHORT = {"A": "btn A", "B": "btn B", "ball up": "ball ↑", "ball down": "ball ↓", "ball left": "ball ←", "ball right": "ball →",
             "ball push": "ball btn", "drum push": "drum btn", "tilt clock": "tilt SCL", "tilt data": "tilt SDA"}
def toy_part(name, part):
    """toy_pins.h's own words for a line, short enough for the drawing: 'A button, through 1 k', 'the trackball's RHT through 1 k'."""
    if name.startswith("ball"): return part
    if name == "drum push": return "the drum's own push, through 1 k"
    return f"{name} button, through 1 k" if len(name) == 1 else "the motion sensor's " + part.split("'s ")[1]
OTHERS = ([("the drum, A", "ctrl", PIN[14], "drum A"), ("the drum, B", "ctrl", PIN[15], "drum B"),
           ("the drum's C leg, held low", "ctrl", DRUM_C, "drum C"), ("OK button", "ctrl", PIN[16], "OK"),
           ("Next button", "ctrl", PIN[18], "Next"),
           ("the knob's wiper (analog 0)", "clk", PIN[26], "knob"), ("the cell tap (analog 1)", "clk", PIN[27], "cell tap"),
           ("the panel's supply switch", "ctrl", POWER, "switch"), ("the clicker", "ctrl", CLICK, "click"), ("the soft clicker", "ctrl", CLICK_SOFT, "soft clk")]
          + [(toy_part(name, part), "ctrl" if len(name) == 1 or name == "drum push" else "addr", pin, TOY_SHORT[name]) for name, pin, part in TOY]
          + [("the sensors' clock", "data", SENSOR_CLOCK, "SCL")] + [(f"sensor {n}", "data", pin, f"S{n}") for pin, n in SENSORS]
          + [("3.3 V: the sixteen sensors", "pwr", SENSOR_SUPPLY, "3V3"), ("ground: the sixteen sensors", "gnd", SENSOR_GROUND, "GND"),
             ("ground: the cell tap's resistor", "gnd", "P1.22", "GND"), ("3.3 V: ball, motion sensor, knob", "pwr", TOY_SUPPLY, "3V3"),
             ("ground: ball, motion sensor, knob", "gnd", TOY_GROUND, "GND"), ("cells + (the battery pin)", "pwr", "P2.14", "cells +"),
             ("ground: cells' − (if it is here)", "gnd", "P2.15", "GND")])
# The ribbon soldered to the panel on 2026-12-11: the colour of the wire on each tail (a tail left
# out has no wire). Read off Kevin's photo and confirmed by him; change it here if the ribbon changes.
RIBBON = {1: "blue", 2: "purple", 3: "grey", 4: "white", 5: "black", 6: "brown", 7: "red", 8: "orange", 9: "yellow", 10: "green",
          11: "blue", 13: "purple", 15: "grey", 17: "white", 19: "black",       # these fifteen are one flat piece
          21: "blue", 22: "purple", 23: "grey", 25: "white", 26: "black"}       # these five a separate one
def wire_name(tail):
    """'2nd blue': the colours repeat, so each is counted from the silkscreen 1."""
    colour = RIBBON[tail]
    same = [t for t in sorted(RIBBON) if RIBBON[t] == colour]
    return colour if len(same) == 1 else f'{("1st", "2nd", "3rd")[same.index(tail)]} {colour}'
INK = {"brown": "#8a5a33", "red": "#d93a2b", "orange": "#ee8a1c", "yellow": "#f0cd1f", "green": "#1ea86a", "blue": "#2f62d8",
       "purple": "#7b45c4", "grey": "#9da3a9", "white": "#f4f4f1", "black": "#16181a"}
# What the header itself makes of the rest (the schematic's sheet 16): its five grounds, its two 3.3 V pins and the battery's
HEADER_GROUNDS, HEADER_SUPPLIES = {"P1.15", "P1.16", "P1.22", "P2.15", "P2.21"}, {"P1.14", "P2.23", "P2.14"}
NEVER = {"P1.01": "5V", "P1.03": "USB", "P1.05": "USB", "P1.07": "5V", "P1.09": "USB", "P1.11": "USB", "P1.17": "ref", "P1.18": "ref",
         "P1.24": "VOUT", "P2.12": "btn", "P2.13": "VOUT", "P2.16": "bat", "P2.26": "reset"}
# 5 V in (VIN, VIN.USB), the second USB port's four pins, the analog reference, the board's supply out (VOUT: 5 V, or the
# cells' own volts), the power button, the battery's temperature pin, reset: no signal wire here
LEAVE = {}  # no pin is left out of the tables: P2.31 is Next's (board/link.h), a button that is not fitted, so nothing is on it; P2.19, Back's until 2026-12-26, is the soft clicker's

# every header pin that carries something: pin -> (short name, group, the drawings that light it)
used = {}
for tail, (name, group, n) in SIGNALS.items(): used[PIN[n]] = (name, group, "panel")
for tail, pin in PANEL_GROUNDS.items(): used[pin] = ("GND", "gnd", "panel")
for what, group, pin, short in OTHERS:
    assert pin not in used or pin in PANEL_GROUNDS.values(), f"{pin} has two things on it: {used[pin][0]} and {what}"
    used[pin] = (short, group, "panel other" if pin in used else "other")
GROUND = sorted(HEADER_GROUNDS - set(used))  # the ground pins with nothing on them
assert all((group == "gnd") == (pin in HEADER_GROUNDS) and (group == "pwr") == (pin in HEADER_SUPPLIES) for pin, (_, group, _) in used.items()), \
    "a signal is on one of the header's supply or ground pins, or a supply on a signal's"
assert not set(used) & (set(NEVER) | set(LEAVE)), "a pin is both in use and marked as never or free"
assert len(used) + len(GROUND) + len(NEVER) + len(LEAVE) == 72, "a pin of the two headers has no account here"

# ---- the board ----
PITCH, PAD, COL = 28, 16, 24   # a row of pins, a pad, the two columns of a header
BW, BH, TOP = 340, 584, 54     # the board's width and height, and where row 1 is below its top edge

def place(pin, bx, by, mirror=False):
    """A header pin's pad centre, and whether it is in the column nearer the left edge of its header.
    mirror: the board seen from its other face, the processor's, where left and right change places."""
    header, n = pin[:2], int(pin[3:])
    row, even = (n + 1) // 2, n % 2 == 0
    left = even  # from the sockets' face, both headers: the even pins are the left column
    x = (bx + 34 if header == "P2" else bx + BW - 34 - COL) + (0 if left else COL)
    if mirror: x, left = 2 * bx + BW - x, not left
    return x, by + TOP + (row - 1) * PITCH, row, header, left

def board(bx, by, drawing, mirror=False):
    """The board with its two headers. drawing: whose pins are lit ("panel", "other", "power"; None: every pin in use).
    mirror: seen from the processor's face, so P1 is on the left."""
    face, top, bottom = ("processor side", "USB-C end, by the two buttons", "JTAG pads end") if mirror else ("socket side", "USB-C and microSD end", "UART connector end")
    out = [f'<rect class="part" x="{bx}" y="{by}" width="{BW}" height="{BH}" rx="56"/>']
    out.append(f'<text class="hd" x="{bx + BW / 2}" y="{by + 26}" text-anchor="middle">PocketBeagle 2, {face}</text>')
    out.append(f'<text class="sub" x="{bx + BW / 2}" y="{by + 41}" text-anchor="middle">{top}</text>')
    out.append(f'<text class="sub" x="{bx + BW / 2}" y="{by + BH - 14}" text-anchor="middle">{bottom}</text>')
    for header in ("P2", "P1"):
        x0 = place(header + (".01" if mirror else ".02"), bx, by, mirror)[0]  # the header's left column
        out.append(f'<rect class="strip" x="{x0 - 13}" y="{by + TOP - 14}" width="{COL + 26}" height="{17 * PITCH + 28}" rx="4"/>')
        out.append(f'<text class="hd" x="{x0 + COL / 2}" y="{by + TOP + 17 * PITCH + 32}" text-anchor="middle">{header}</text>')
        for row in range(1, 19):
            names = []
            for n in (2 * row - 1, 2 * row) if mirror else (2 * row, 2 * row - 1):  # left column, then right
                pin = f"{header}.{n:02d}"
                x, y, *_ = place(pin, bx, by, mirror)
                kind = used[pin][1] if pin in used else "gnd" if pin in GROUND else "never" if pin in NEVER else "leave"
                on = pin in used and (drawing is None or drawing in used[pin][2])
                out.append(f'<rect class="pad {kind}{" on" if on else ""}" x="{x - PAD / 2}" y="{y - PAD / 2}" width="{PAD}" height="{PAD}" rx="2"/>')
                out.append(f'<text class="pn{" on" if on else ""}" x="{x}" y="{y + 3.4}" text-anchor="middle">{n}</text>')
                if pin in used: names.append((used[pin][0], used[pin][1] if on else "dim"))
                elif pin in NEVER: names.append(("× " + NEVER[pin], "never"))
                elif pin in LEAVE: names.append((LEAVE[pin], "dim"))
                elif pin in GROUND: names.append(("GND", "dim"))
            if names:  # inside the board, beside the header
                y = by + TOP + (row - 1) * PITCH + 4
                spans = '<tspan class="dim"> · </tspan>'.join(f'<tspan class="{group}">{name}</tspan>' for name, group in names)
                fit = ' textLength="93" lengthAdjust="spacingAndGlyphs"' if len(" · ".join(name for name, _ in names)) > 14 else ""  # half the room between the headers: "click · drum btn" and "S11 · ball btn" met in the middle and printed over each other
                if (header == "P2") != mirror: out.append(f'<text class="lbl in" x="{x0 + COL + 16}" y="{y}"{fit}>{spans}</text>')  # the header at the left
                else: out.append(f'<text class="lbl in" x="{x0 - 16}" y="{y}" text-anchor="end"{fit}>{spans}</text>')
    return out

def ribbon_wire(colour, d):
    """A wire in its own colour, cased so that a white or a black one shows on any background."""
    return [f'<path class="halo" d="{d}"/>', f'<path class="casing" d="{d}"/>', f'<path class="wire" style="stroke:{INK[colour]}" d="{d}"/>']

def wire(group, d, resistor=None):
    out = [f'<path class="halo" d="{d}"/>', f'<path class="wire {group}" d="{d}"/>']
    if resistor: out.append(f'<rect class="res {group}" x="{resistor[0] - 12}" y="{resistor[1] - 5}" width="24" height="10" rx="3"/>')
    return out

class Gaps:
    """Wires to an inner column, or across the board, run between two rows of pins: one wire to a gap."""
    def __init__(self): self.taken = set()
    def beside(self, row):
        for gap in (row - 1, row):  # above the row, else below it
            if gap not in self.taken:
                self.taken.add(gap)
                return gap
        raise SystemExit(f"no free gap beside row {row}: move a ground, or teach wiring.py to share one")

def panel_drawing():
    fx, fy, FP = 196, 62, 24  # the FPC strip: its left edge, its first tail, its pitch
    bx, by = 430, 78
    W, H = 800, fy + 25 * FP + 28
    out = [f'<svg id="panel" viewBox="0 0 {W} {H}" role="img" aria-label="Panel wiring: the FPC tails to the header pins">']
    out.append(f'<text class="hd" x="{fx + 20}" y="20" text-anchor="middle">FPC-26 on the panel</text>')
    out.append(f'<text class="sub" x="{fx + 20}" y="35" text-anchor="middle">tail 1 at the silkscreen 1</text>')
    out.append(f'<text class="sub" x="20" y="35">goes to</text>')
    out.append(f'<rect class="box" x="{fx}" y="{fy - 16}" width="40" height="{25 * FP + 32}" rx="5"/>')
    wires, gaps, edge = [], Gaps(), place("P2.02", bx, by)[0] - PAD / 2
    for tail in range(1, 27):
        y = fy + (tail - 1) * FP
        name, group, pin = (*SIGNALS[tail][:2], PIN[SIGNALS[tail][2]]) if tail in SIGNALS else ("GND", "gnd", PANEL_GROUNDS[tail]) if tail in PANEL_GROUNDS else (None, "nc", None)
        label = name or (UNUSED[tail] + " · not used" if tail in UNUSED else "GND · spare")
        out.append(f'<text class="lbl{"" if name else " dim"}" x="{fx - 24}" y="{y + 4}" text-anchor="end">{label}</text>')
        out.append(f'<rect class="tail {group}" x="{fx - 14}" y="{y - 5}" width="11" height="10" rx="1.5"/>')
        out.append(f'<text class="num" x="{fx + 20}" y="{y + 3.6}" text-anchor="middle">{tail}</text>')
        out.append(f'<rect class="tail {group}" x="{fx + 43}" y="{y - 5}" width="11" height="10" rx="1.5"/>')
        if not pin: continue
        out.append(f'<text class="to" x="20" y="{y + 4}">{pin}</text>')
        x, py, row, header, left = place(pin, bx, by)
        sx, rx = fx + 54, edge - 44  # the wire's start; where its resistor sits
        if header == "P2" and left:  # the column facing the panel: straight in
            d = f"M{sx},{y} C{sx + 90},{y} {rx - 100},{py} {rx - 12},{py} H{x - PAD / 2}"
            wires.append(wire(group, d, None if group == "gnd" else (rx, py)))
        else:  # between two rows, then up or down to the pad
            gy = by + TOP + (gaps.beside(row) - 0.5) * PITCH
            d = f"M{sx},{y} C{sx + 90},{y} {rx - 100},{gy} {rx - 12},{gy} H{x} V{py + (PAD / 2 if gy > py else -PAD / 2)}"
            wires.append(wire(group, d, None if group == "gnd" else (rx, gy)))
    out += board(bx, by, "panel")
    for w in wires: out += w
    out.append("</svg>")
    return "\n".join(out)

def pin_map(mirror=False):
    """The board, and beside each row of pins what its pins carry, the even pin of a row above the odd one.
    As it is: from the sockets' face, P2's at the left, everything that is not the panel's lit.
    mirror: from the processor's face, P1's at the left, every pin in use lit and the panel's listed too."""
    W, H = 950, 660
    bx, by = (W - BW) / 2, 44
    rows = OTHERS + [(f"panel {name} (tail {tail})", group, PIN[n], name) for tail, (name, group, n) in SIGNALS.items()] if mirror else OTHERS
    out = [f'<svg id="{"front" if mirror else "others"}" viewBox="0 0 {W} {H}" role="img" aria-label="The two headers pin by pin, from the {"processor" if mirror else "socket"} side">']
    out += board(bx, by, None if mirror else "other", mirror)
    for header in ("P2", "P1"):
        at_left = (header == "P2") != mirror
        x, anchor = (bx - 14, "end") if at_left else (bx + BW + 14, "start")
        for row in range(1, 19):
            here = sorted((w for w in rows if w[2][:2] == header and (int(w[2][3:]) + 1) // 2 == row), key=lambda w: w[2], reverse=True)
            assert len(here) <= 2, f"{here[0][2]}'s row has more to say than its two lines"
            for k, (what, group, pin, _) in enumerate(here):
                y = by + TOP + (row - 1) * PITCH + 4 + (k - (len(here) - 1) / 2) * 13
                spans = [f'<tspan class="{group}">{what}</tspan>', f'<tspan class="dim">{pin}</tspan>']  # the pin's number next to the board
                out.append(f'<text class="lbl" x="{x}" y="{y}" text-anchor="{anchor}">{" ".join(spans if at_left else spans[::-1])}</text>')
    out.append("</svg>")
    return "\n".join(out)

# From either face P2's even pins and P1's odd ones are the outer columns and each pin keeps its row; only the sides change
for mirror in (False, True):
    off = lambda pin: place(pin, 0, 0, mirror)[0] - BW / 2  # how far right of the board's middle line
    assert abs(off("P2.02")) > abs(off("P2.01")) and abs(off("P1.01")) > abs(off("P1.02")), "an inner column is drawn outermost"
    assert (off("P2.02") < 0) == (off("P1.01") > 0) == (not mirror), "from the sockets' face P2 is on the left, from the processor's on the right"
    assert place("P1.35", 0, 0, mirror)[1] == place("P1.35", 0, 0)[1] > place("P1.01", 0, 0, mirror)[1], "the mirror moved a row"

def breakout_drawing():
    """The ribbon from the panel's tails onto an FPC-40 breakout whose pad n is P2's pin n."""
    W, H = 800, 566
    tx, TP = 100, 24       # the panel's tails: the first one's x, their pitch
    px, PP = 69, 17        # the breakout's fine pads likewise
    ty, py = 162, 338      # the tails' row and the pads' row
    out = [f'<svg id="breakout" viewBox="0 0 {W} {H}" role="img" aria-label="The ribbon from the panel onto the FPC breakout">']
    out.append(f'<text class="hd" x="{W / 2}" y="16" text-anchor="middle">The panel\'s FPC-26 tails (the ribbon), tail 1 at the left</text>')
    out.append(f'<rect class="box" x="{tx - 16}" y="{ty - 12}" width="{25 * TP + 32}" height="24" rx="5"/>')
    out.append(f'<rect class="part" x="{px - 26}" y="{py - 18}" width="{39 * PP + 52}" height="222" rx="8"/>')
    out.append(f'<text class="hd" x="{W / 2}" y="{py + 192}" text-anchor="middle">FPC-40 breakout: pad n and hole n are P2\'s pin n</text>')
    wires = []
    for tail in range(1, 27):
        x = tx + (tail - 1) * TP
        name, group, pin = (*SIGNALS[tail][:2], PIN[SIGNALS[tail][2]]) if tail in SIGNALS else ("GND", "gnd", PANEL_GROUNDS[tail]) if tail in PANEL_GROUNDS else (None, "nc", None)
        label = name or (UNUSED[tail] + " · not used" if tail in UNUSED else "GND · spare")
        out.append(f'<text class="lbl{"" if name else " dim"}" transform="translate({x + 4},{ty - 22}) rotate(-90)">{label}</text>')
        out.append(f'<rect class="tail {group}" x="{x - 5}" y="{ty + 13}" width="10" height="11" rx="1.5"/>')
        out.append(f'<text class="num" x="{x}" y="{ty + 4}" text-anchor="middle">{tail}</text>')
        colour = RIBBON.get(tail)
        if colour:  # the wire that is on this tail, by its colour
            out.append(f'<text class="to" transform="translate({x + 3.5},{ty + 30}) rotate(-90)" text-anchor="end">{colour}</text>')
            out.append(f'<rect class="tail" style="fill:{INK[colour]};stroke:var(--muted)" x="{x - 5}" y="{ty + 13}" width="10" height="11" rx="1.5"/>')
        if pin and pin[:2] == "P2":
            to = px + (int(pin[3:]) - 1) * PP
            d = f"M{x},{ty + (72 if colour else 24)} C{x},{ty + 130} {to},{py - 80} {to},{py - 11}"
            wires += ribbon_wire(colour, d) if colour else wire(group, d)
        elif colour:  # a wire with nowhere to go: left loose
            wires += ribbon_wire(colour, f"M{x},{ty + 72} V{ty + 96}")
    for n in range(1, 41):
        x, pin = px + (n - 1) * PP, f"P2.{n:02d}"
        on = pin in used and "panel" in used[pin][2]
        kind = "nc" if n > 36 else used[pin][1] if pin in used else "never" if pin in NEVER else "leave"
        text, style = ("past P2", "dim") if n > 36 else (used[pin][0], used[pin][1] if on else "dim") if pin in used else ("× " + NEVER[pin], "never") if pin in NEVER else (LEAVE[pin], "dim")
        out.append(f'<rect class="pad {kind}{" on" if on else ""}" x="{x - 5}" y="{py - 11}" width="10" height="24" rx="2"/>')
        out.append(f'<text class="num" x="{x}" y="{py + 27}" text-anchor="middle">{n}</text>')
        if text: out.append(f'<text class="lbl" transform="translate({x + 4},{py + 36}) rotate(-90)" text-anchor="end"><tspan class="{style}">{text}</tspan></text>')
        # the hole of the same number: two rows, the even ones above, as printed on the board
        hx, hy = px + ((n - 1) // 2) * 2 * PP + PP / 2, py + 144 - (13 if n % 2 == 0 else -13)
        out.append(f'<circle class="pad {kind}{" on" if on else ""}" cx="{hx}" cy="{hy}" r="8.5"/>')
        out.append(f'<text class="pn{" on" if on else ""}" x="{hx}" y="{hy + 3.2}" text-anchor="middle">{n}</text>')
    out += wires
    out.append("</svg>")
    return "\n".join(out)

def p2_table():
    """The panel's wires in the order of P2's pins: for a ribbon soldered to a breakout that plugs onto P2."""
    wires = [(PIN[n], name, group, tail) for tail, (name, group, n) in SIGNALS.items()] + [(pin, "GND", "gnd", tail) for tail, pin in PANEL_GROUNDS.items()]
    def colour(tail):
        c = RIBBON.get(tail)
        return f'<span class="swatch" style="background:{INK[c]}"></span>{wire_name(tail)}' if c else ("no wire on this tail" if RIBBON else "")
    rows = [f'<tr><td class="m">{int(pin[3:])}</td><td><span class="chip {group}"></span>{name}</td><td class="m">{tail}</td><td>{colour(tail)}</td></tr>' for pin, name, group, tail in sorted(wires) if pin[:2] == "P2"]
    rows += [f'<tr><td class="m">{pin}</td><td><span class="chip {group}"></span>{name}</td><td class="m">{tail}</td><td>{colour(tail)} (not on P2)</td></tr>' for pin, name, group, tail in sorted(wires) if pin[:2] != "P2"]
    return "\n".join(rows)

def table():
    rows = []
    for tail in range(1, 27):
        if tail in SIGNALS:
            name, group, n = SIGNALS[tail]
            rows.append(f'<tr><td class="m">{tail}</td><td><span class="chip {group}"></span>{name}</td><td class="m">{PIN[n]}</td><td class="m">GP{n}</td></tr>')
        elif tail in PANEL_GROUNDS:
            rows.append(f'<tr><td class="m">{tail}</td><td><span class="chip gnd"></span>GND</td><td class="m">{PANEL_GROUNDS[tail]}</td><td></td></tr>')
    menu = {pin: n for n, pin in PIN.items()}  # main.cpp's number for the pins that have one
    for what, group, pin, _ in OTHERS:
        rows.append(f'<tr><td></td><td><span class="chip {group}"></span>{what}</td><td class="m">{pin}</td><td class="m">{"GP%d" % menu[pin] if pin in menu else ""}</td></tr>')
    return "\n".join(rows)

PAGE = """<!doctype html>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Guyght Phone: Hubba on the PocketBeagle 2, wiring</title>
<!-- Drawn by wiring.py from board/link.h. Change the pins there and run `make wiring.html`; do not edit this file. -->
<style>
:root {
  --bg: #f3f5f4; --surface: #ffffff; --ink: #1a2126; --muted: #5d6871; --rule: #d3d9dc;
  --data: #1c6dd0; --addr: #0b8468; --clk: #cf6a00; --ctrl: #8440c4; --gnd: #48525a; --power: #c62f42; --warn: #a85a00;
  --sans: "IBM Plex Sans", system-ui, -apple-system, "Segoe UI", sans-serif;
  --mono: "IBM Plex Mono", ui-monospace, Menlo, Consolas, monospace;
}
@media (prefers-color-scheme: dark) {
  :root {
    --bg: #13171b; --surface: #1b2126; --ink: #e4e9ec; --muted: #97a2aa; --rule: #333c43;
    --data: #62a6ff; --addr: #3ec9a5; --clk: #ffa24f; --ctrl: #c292ff; --gnd: #a3aeb6; --power: #ff7080; --warn: #f0a548; color-scheme: dark;
  }
}
body { background: var(--bg); color: var(--ink); font: 15px/1.55 var(--sans); margin: 0; }
main { max-width: 860px; margin: 0 auto; padding: 28px 16px 56px; display: grid; gap: 36px; }
header, section { display: grid; gap: 12px; }
header > *, section > * { margin: 0; min-width: 0; }
p, li { max-width: 70ch; }
h1 { font: 600 30px/1.15 var(--sans); letter-spacing: -0.01em; }
h2 { font: 600 20px/1.25 var(--sans); }
.eyebrow { font: 500 11.5px var(--mono); letter-spacing: 0.08em; text-transform: uppercase; color: var(--muted); }
.open b { color: var(--warn); }
ul { padding-left: 1.3em; display: grid; gap: 6px; }
code { font: 0.92em var(--mono); }
figure { display: grid; gap: 8px; margin: 0; }
.fig { overflow-x: auto; background: var(--surface); border: 1px solid var(--rule); border-radius: 6px; padding: 14px; }
figcaption { color: var(--muted); font-size: 13.5px; max-width: 70ch; }
svg { display: block; width: 100%; height: auto; min-width: 640px; }
.data { --c: var(--data); } .addr { --c: var(--addr); } .clk { --c: var(--clk); } .ctrl { --c: var(--ctrl); }
.gnd { --c: var(--gnd); } .pwr { --c: var(--power); } .never { --c: var(--power); } .nc, .leave { --c: var(--rule); }
svg text { font-family: var(--mono); fill: var(--ink); }
svg .hd { font: 600 13px var(--sans); }
svg .sub { font: 400 11px var(--sans); fill: var(--muted); }
svg .lbl { font-size: 12px; font-weight: 500; }
svg .lbl.in { font-size: 11px; }
svg .lbl tspan { fill: var(--c, var(--ink)); }
svg .num { font-size: 10.5px; fill: var(--muted); }
svg .to { font-size: 11px; fill: var(--muted); }
svg .pn { font-size: 8.5px; fill: var(--muted); }
svg .pn.on { fill: var(--surface); font-weight: 600; }
circle.pad { fill: var(--surface); stroke: var(--c); stroke-width: 1.5; }
circle.pad.on { fill: var(--c); }
svg text.dim, svg tspan.dim { fill: var(--muted); font-weight: 400; }
svg tspan.never { fill: var(--power); font-weight: 400; }
.part { fill: var(--bg); stroke: var(--ink); stroke-width: 1.5; }
.box { fill: var(--surface); stroke: var(--ink); stroke-width: 1.5; }
.strip { fill: var(--surface); stroke: var(--rule); }
.wire { fill: none; stroke: var(--c); stroke-width: 2.2; stroke-linecap: round; stroke-linejoin: round; }
.halo { fill: none; stroke: var(--surface); stroke-width: 6; stroke-linejoin: round; }
.casing { fill: none; stroke: var(--muted); stroke-width: 3.8; stroke-linecap: round; }
.swatch { display: inline-block; width: 18px; height: 6px; border-radius: 3px; border: 1px solid var(--muted); margin-right: 8px; vertical-align: middle; }
.res { fill: var(--surface); stroke: var(--c); stroke-width: 1.6; }
rect.tail { fill: var(--c); }
rect.pad { fill: var(--surface); stroke: var(--c); stroke-width: 1.5; }
rect.pad.on { fill: var(--c); }
.legend { list-style: none; padding: 0; display: flex; flex-wrap: wrap; gap: 6px 18px; font-size: 13px; color: var(--muted); }
.legend li { display: flex; align-items: center; gap: 7px; }
.chip { display: inline-block; width: 18px; height: 4px; border-radius: 2px; background: var(--c); flex: none; }
.chip.r { height: 9px; background: var(--surface); border: 1.6px solid var(--ink); }
td .chip { margin-right: 8px; vertical-align: middle; }
.tablewrap { overflow-x: auto; }
table { border-collapse: collapse; width: 100%; font-size: 13.5px; font-variant-numeric: tabular-nums; }
th { text-align: left; font: 600 11px var(--sans); letter-spacing: 0.06em; text-transform: uppercase; color: var(--muted); }
th, td { padding: 6px 12px 6px 0; border-bottom: 1px solid var(--rule); white-space: nowrap; }
td.m { font-family: var(--mono); }
</style>
<main>
<header>
  <p class="eyebrow">Guyght Phone · PocketBeagle 2 to the 160×135 LED panel</p>
  <h1>Wiring</h1>
  <p>Fourteen signal wires and two grounds from the panel's FPC-26 tails to the PocketBeagle 2, then everything else on
  its two headers: the drum and the buttons, the trackball, the motion sensor, the sixteen Hall sensors, the knob, the
  cell tap, the panel's switch and the two clickers. These are the pins the build in this folder uses, read from its own tables
  (<code>board/link.h</code>, <code>toy_pins.h</code>, <code>tmag_pins.h</code>). The header's supply, ground and USB
  pins are sheet 16 of the board's schematic.</p>
  <p>Every panel wire is on P2, for a ribbon soldered to a breakout that plugs onto P2, in the order of P2's pins as far
  as the PRUs allow: DATA5 and DCLK land a few places out of the ribbon's order, and LAT and GCLK swap at the end.</p>
  <p class="open"><b>Wired this way on 2026-12-11, and the panel shows the right picture.</b> CTRL must not float: this
  build holds it low, because high takes the blue out of the picture and floating drifts. Which end of the FPC is tail 1, and the panel's power, are as for the RP2350:
  see <a href="../wiring.html">../wiring.html</a>.</p>
</header>

<section>
  <p class="eyebrow">Drawing 1</p>
  <h2>The panel</h2>
  <figure>
    <div class="fig">
__PANEL__
    </div>
    <figcaption>The board seen from the face its two header sockets are on: the one with the microSD slot, the UART
    connector and the beagleboard.org print (BeagleBoard's photos call it the back). It is turned so that pins 1 and 2
    of both headers are at the top, the USB-C end. P2 is then on the left with its even pins in the outer row, P1 on the
    right with its odd pins in the outer row; seen from the processor's face the two headers change sides. The board has
    1, 2, 35 and 36 printed at the ends of each header: go by those. Filled pads are the ones this drawing wires; the
    grey names are what drawing 3 has on the other pins. A wire to an inner column is drawn between two rows of pins.
    Pins marked × are 5 V in, the board's supply out (VOUT), the second USB port, the analog reference, the battery's
    temperature pin, the power button and reset. Next's pin carries nothing: that button is not fitted (nor are OK and Back; Back has no pin since 2026-12-26).</figcaption>
  </figure>
  <ul class="legend">
    <li class="data"><span class="chip"></span>DATA1 to DATA5</li>
    <li class="addr"><span class="chip"></span>row address A to E</li>
    <li class="clk"><span class="chip"></span>DCLK, LAT, GCLK</li>
    <li class="ctrl"><span class="chip"></span>CTRL</li>
    <li class="gnd"><span class="chip"></span>ground</li>
    <li><span class="chip r"></span>series resistor, 100 to 220 Ω, if you have them</li>
  </ul>
</section>

<section>
  <p class="eyebrow">Drawing 2</p>
  <h2>The ribbon on the FPC breakout</h2>
  <figure>
    <div class="fig">
__BREAKOUT__
    </div>
    <figcaption>The same wires as drawing 1, as they land on an FPC-40 breakout plugged onto P2 with its hole 1 on P2's
    pin 1 and hole 2 on pin 2. Check that with the breakout in your hand: if its socket is on the other face, the two
    rows change places and every pad is one off. Pads marked × are the power button, the board's supply out, the
    battery's temperature pin and reset: nothing is soldered there. Pads 37 to 40 hang past the end of P2. Each wire is drawn in its own colour, as on the
    ribbon in the photo of 2026-12-11 (Kevin confirmed which tail each is on): fifteen in one flat piece, then five in
    a separate one. The colours repeat, so go by the tail as well. The four short stubs (purple, white, brown, orange:
    tails 2, 4, 6, 8) are soldered to nothing. The grey names are what drawing 3 has on the same header.</figcaption>
  </figure>
</section>

<section>
  <p class="eyebrow">Drawing 3</p>
  <h2>Everything else on the headers</h2>
  <figure>
    <div class="fig">
__OTHERS__
    </div>
    <figcaption>The same board with every other pin in use lit, and beside each row what its pins carry: P2's at the
    left, P1's at the right, a row's even pin on the upper line. Each button and each contact of the drum is a switch
    from its pin to ground (the pins' own pull-ups are on); its other leg goes to any ground. This is where each thing
    goes, not a record of what is soldered: what is not wired reads as nobody touching it. The cells' − lead is drawn
    on P2.15 and may be on another ground pin: leave it where it is. How each
    part is soldered, breakout pad by breakout pad: the controls, the trackball and the motion sensor in
    <a href="controls-wiring.html">controls-wiring.html</a>, the sensors in <a href="tmag-wiring.html">tmag-wiring.html</a>,
    the cells, the panel's switch, the two clickers, the cell tap and the knob in <a href="power-guide.html">power-guide.html</a>.</figcaption>
  </figure>
  <ul class="legend">
    <li class="ctrl"><span class="chip"></span>buttons and the drum (switches to ground; the drum's C is the ground it switches to, an output held low); the panel's switch and the two clickers (outputs)</li>
    <li class="addr"><span class="chip"></span>the trackball, the motion sensor</li>
    <li class="clk"><span class="chip"></span>analog inputs, 0 to 3.3 V</li>
    <li class="data"><span class="chip"></span>the Hall sensors: one clock, a data line each</li>
    <li class="pwr"><span class="chip"></span>3V3, the cells' +</li>
    <li class="gnd"><span class="chip"></span>ground</li>
  </ul>
</section>

<section>
  <p class="eyebrow">Drawing 4</p>
  <h2>The same pins from the other face</h2>
  <figure>
    <div class="fig">
__FRONT__
    </div>
    <figcaption><b>This is the way the board sits on the panel's back:</b> processor side up, on the two breakouts
    (the photo of 2026-12-19). Drawing 3 mirrored, for work from the processor's face (BeagleBoard's "front": the USB-C socket, the
    two buttons, the JTAG pads), with every pin in use lit and the panel's fourteen listed too. Pins 1 and 2 are still
    at the USB-C end, and each header's outer row is still the same pins (P2's even, P1's odd), but <b>P1 is now on the
    left and P2 on the right</b>. The 1, 2, 35 and 36 are printed on the sockets' face; BeagleBoard's photo of this
    face shows none, so from here find pin 1 by the USB-C end. P2.15 and P2.21 also carry the panel's two ground tails (10 and 22). Colours as in drawings 1 and 3.</figcaption>
  </figure>
</section>

<section>
  <h2>Before switching on</h2>
  <ul>
    <li><b>3.3 V only on every signal pin.</b> The pins marked × are 5 V in, the board's supply out, the second USB
    port, the analog reference, the battery's temperature pin, the power button and reset: no signal wire goes there.</li>
    <li><b>No voltage on a pin while the PocketBeagle is off.</b> BeagleBoard.org's own rule. The panel's inputs do not
    drive back, but a part with a supply of its own would: every part here takes its 3.3 V from the PocketBeagle
    (P1.14, P2.23), which is off when the board is.</li>
    <li><b>Never more than 3.3 V on P1.19 or P1.21,</b> the two analog inputs. (LAT and CTRL are on two more pins that
    are also analog inputs, P2.35 and P2.36. That is fine: the board only drives them.)</li>
    <li><b>Grounds:</b> two, the two ground tails the ribbon has wires on (10 and 22), to P2's two ground pins. Any even
    tail from 10 to 24 is ground; if the picture is noisy, more of them to P1's ground pins (P1.15, P1.16, P1.22) is
    the first thing to try.</li>
    <li><b>Keep DCLK and GCLK short.</b> At 25 MHz on loose wires they are the first to suffer, and there is no scope here
    to see it.</li>
    <li><b>P2.33, P2.30 and P2.19 are outputs:</b> the panel's supply switch (a P-MOSFET since 2026-12-26: <a href="mosfet-switch.html">mosfet-switch.html</a>), the clicker
    and, since 2026-12-26, a second, softer clicker on what was Back's pin (<a href="power-guide.html">power-guide.html</a>). Each goes to a transistor's base through 1 k, never to a coil. <b>One pin carries nothing:</b> P2.31 is Next's, a button that is not fitted (since 2026-12-25 the ball's press is on P1.29, the drum's middle leg on P1.08). P2.31 was found driven high
    until Hubba starts (<code>toy_pins.h</code>): a part on it wants 1 k in series, as A and B have.</li>
    <li>The panel's own supply (4.2 V, current-limited) and which blades of J1 are ground: as in
    <a href="../wiring.html">../wiring.html</a>.</li>
  </ul>
</section>

<section>
  <h2>In the order of P2's pins</h2>
  <p>For soldering the ribbon to a breakout whose pad n is P2's pin n. No ribbon wire on pads 12, 13, 14, 16, 23 or 26: they are
  the power button, the board's supply out, the battery (two), 3V3 and reset. The colours repeat along the ribbon, so "2nd blue" is the
  second blue wire counted from the silkscreen 1; the 3rd of each is in the separate group of five. Left loose: the 1st
  purple, 1st white, the brown and the orange (tails 2, 4, 6, 8).</p>
  <div class="tablewrap">
  <table>
    <tr><th>P2 pin</th><th>Signal</th><th>FPC tail</th><th>Ribbon wire</th></tr>
__P2TABLE__
  </table>
  </div>
</section>

<section>
  <h2>Wire list</h2>
  <div class="tablewrap">
  <table>
    <tr><th>FPC tail</th><th>Signal</th><th>Header pin</th><th>The menu calls it</th></tr>
__TABLE__
  </table>
  </div>
</section>
</main>
"""

if __name__ == "__main__":
    print(PAGE.replace("__PANEL__", panel_drawing()).replace("__OTHERS__", pin_map()).replace("__FRONT__", pin_map(mirror=True)).replace("__BREAKOUT__", breakout_drawing()).replace("__P2TABLE__", p2_table()).replace("__TABLE__", table()))
