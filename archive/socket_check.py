#!/usr/bin/env python3
"""Draw socket-check.html: the empty socket, hole by hole as Kevin sees it, and the checks before a board goes in.

  python3 socket_check.py > socket-check.html        (run by hand: the Makefile has no rule for it)

Kevin, 2026-12-25, 14:37, a second PocketBeagle dead: "yes the mac was plugged in. and add a visual guide on the socket
check and everything". The page was written by hand on the 21st. Its lists are now made here from the pin tables
(wiring.py, controls_wiring.py), and every number is controls_wiring.pad()'s: the one printed beside the hole on the
side that shows. Every picture lies as his photo of 13:55 does (socket-check/socket.jpg, a crop of it): the USB-C end
at the top, the breakout with the white socket (header P1) at the left, the one that says FPC-40P 1.0MM (P2) at the
right, each pair of holes with its odd number at the left. The look is wiring.py's page, dark as the other guides are.

Kevin, 16:49, the board out and a cable in: "it's 0v everywhere except ~4.5 on Usb Vbus. the 5V in is connected to the
vbus on one of the power banks Usb A port. I get like ~1.5 - 2V from that, I think because the bank board shuts off the
ports, I can get 5V if I press the button on the bank for a second". So left 39 and left 35 are two wires (the page
had them as one from 14:18), and the bridge check is by volts. The bank's chip opens that port by itself when a load is
put on it (its datasheet, HANDOFF.md, 12-20): a board pushed on is such a load. Hence the break in the lead to left 39,
which is asked of him and not his word yet.
"""
import base64, re
from pathlib import Path
import wiring as w
import controls_wiring as c
from wiring import INK
from wiring_guide import short

HERE = Path(__file__).parent
STYLE = re.search(r"<style>(.*?)</style>", w.PAGE, re.S).group(1)  # the look of wiring.html
DARK = re.search(r"prefers-color-scheme: dark\) \{\s*:root \{(.*?)\}", STYLE, re.S).group(1)

# ---- what each of the 72 header pins must read with no board in the socket ----
VIN, SENSE, CELL, TAP = "P1.01", "P1.05", "P2.14", c.OWN[27]   # the board's 5 V in, the cable's 5 V (it only looks), the battery pin, the cell tap
DATA = ("P1.09", "P1.11")                                       # USB1's pair: straight to the processor, nothing to protect them
CABLE = {SENSE: "red", "P1.09": "white", "P1.11": "green", "P1.15": "black"}   # the case's cable at the header, as the photo shows it
LIVE = [VIN, SENSE, CELL, TAP]   # CELL stays until Kevin says the cells' lead is off right 14 (16:49: "0v everywhere", not said of that hole); then to ZERO, in the same change as wiring.py's "cells +"
GROUNDS = sorted(w.HEADER_GROUNDS, key=lambda p: (p[:2], -c.pad(p) if p[1] == "1" else c.pad(p)))
ZERO = [  # pass 1: (what, its pins)
    ("The board's 3.3 V output and its reference", [w.SENSOR_SUPPLY, c.SUPPLY, "P1.18"]),
    ("The board's main supply output", ["P1.24", "P2.13"]),
    ("The board's own USB socket's 5 V pin (the red wire came off it)", ["P1.07"]),
    ("USB data and its control pin", [*DATA, "P1.03"]),
    ("The sixteen Hall sensors and their clock", [w.SENSOR_CLOCK] + sorted(pin for pin, _ in w.SENSORS)),
    ("The panel's data, address and clock lines", [c.OWN[n] for n in range(14)]),
    ("Buttons, drum, trackball, motion sensor", [c.OWN[n] for n in (14, 15, 16, 18)] + [w.DRUM_C] + [pin for pin, _ in c.by_name.values()]),
    ("The knob's wiper", [c.OWN[26]]),
    ("The panel's switch and the two clickers: their drive pins", [w.CLICK, w.CLICK_SOFT, w.POWER]),
    ("Power button, reset, battery temperature, the analog reference's minus", ["P2.12", "P2.26", "P2.16", "P1.17"]),
]
KIND = {**{pin: "zero" for _, pins in ZERO for pin in pins}, **{pin: "gnd" for pin in GROUNDS}, **{pin: "live" for pin in LIVE}}
assert set(KIND) == {f"P{h}.{n:02d}" for h in (1, 2) for n in range(1, 37)} and len(LIVE) + len(GROUNDS) + sum(len(pins) for _, pins in ZERO) == 72, \
    "a header pin is in no list of this page, or in two"


def beside(pin):
    """The holes a blob of solder on this one could reach: the one across from it, and the pairs above and below."""
    r = (int(pin[3:]) - 1) // 2
    return {f"{pin[:3]}{n:02d}" for rr in (r - 1, r, r + 1) if 0 <= rr < 18 for n in (2 * rr + 1, 2 * rr + 2)} - {pin}


AROUND = sorted((beside(VIN) | beside(SENSE) | set(DATA)) - {VIN, SENSE}, key=lambda p: -c.pad(p))   # step 1's eight holes
assert [c.pad(p) for p in AROUND] == [40, 38, 37, 36, 34, 33, 31, 29] and all(KIND[p] == "zero" for p in AROUND), "step 1's holes are not the eight the page names"
BY_VIN, BY_SENSE = (sorted(beside(pin), key=lambda p: -c.pad(p)) for pin in (VIN, SENSE))   # the holes a bridge from each red joint could reach
assert [c.pad(p) for p in BY_VIN] == [40, 38, 37] and [c.pad(p) for p in BY_SENSE] == [38, 37, 36, 34, 33], "the holes beside the two red joints are not the ones step 1 names"


def said(pins):
    """Pins as Kevin finds them: 'left 28, 24 · right 23'."""
    sides = [(word, [str(c.pad(p)) for p in pins if p.startswith(header)]) for word, header in (("left", "P1"), ("right", "P2"))]
    return " &middot; ".join(f"{word} {', '.join(ns)}" for word, ns in sides if ns)


# ---- the pictures ----
PITCH, Y0, WIDE = 26, 96, 960
X = {"P1": (300, 340), "P2": (640, 680)}      # each breakout's two columns of holes: (its odd numbers, its even numbers)
BODY = {"P1": (40, 384), "P2": (590, 920)}    # each breakout's body: its left and right edge
# In the photo (pixels of socket.jpg): each column's hole in the top pair and in the bottom pair. The holes between lie on the line.
COL = {("P1", 1): ((387, 100), (378, 923)), ("P1", 0): ((432, 100), (423, 922)), ("P2", 1): ((858, 95), (837, 950)), ("P2", 0): ((902, 95), (883, 950))}


def at(pin):
    """Where a header pin's hole is drawn: on both breakouts pins 1 and 2 are the top pair, the odd pin in the left column."""
    n = int(pin[3:])
    return X[pin[:2]][(n + 1) % 2], Y0 + PITCH * ((n - 1) // 2)


def seen(pin):
    """Where that hole is in the photo."""
    n = int(pin[3:])
    (x0, y0), (x1, y1) = COL[pin[:2], n % 2]
    return round(x0 + (x1 - x0) * ((n - 1) // 2) / 19), round(y0 + (y1 - y0) * ((n - 1) // 2) / 19)


def text(x, y, s, cls="lbl", anchor="start"): return f'<text class="{cls}" x="{x}" y="{y}" text-anchor="{anchor}">{s}</text>'
def lead(colour, d, cls=""): return [f'<path class="halo" d="{d}"/>', f'<path class="casing" d="{d}"/>', f'<path class="wire {cls}" style="stroke:{INK[colour]}" d="{d}"/>']
def ring(pin, kind): return f'<circle class="ring {kind}" cx="{at(pin)[0]}" cy="{at(pin)[1]}" r="11.5"/>'
def cross(x, y): return [f'<path class="cuth" d="M{x - 8},{y - 8} L{x + 8},{y + 8} M{x - 8},{y + 8} L{x + 8},{y - 8}"/>', f'<path class="cut" d="M{x - 8},{y - 8} L{x + 8},{y + 8} M{x - 8},{y + 8} L{x + 8},{y - 8}"/>']
def badge(x, y, n): return [f'<circle class="badge" cx="{x}" cy="{y}" r="10"/>', text(x, y + 4, n, "bn", "middle")]
def says(lines, y=Y0 + 2): return [text(396, y + 18 * k, line, "hd" if bold else "sub") for k, (bold, line) in enumerate(lines)]   # a few lines in the gap between the breakouts


def socket(rows, label, names=False, over=()):
    """The two breakouts' first `rows` pairs of holes from the USB-C end, as they lie in the photo; `over` goes on top."""
    high = Y0 + PITCH * (rows - 1) + (40 if rows == 20 else 16)
    out = [f'<svg viewBox="0 0 {WIDE} {high}" role="img" aria-label="{label}">']
    out += [f'<rect class="board" x="{x0}" y="{Y0 - 30}" width="{x1 - x0}" height="{PITCH * 19 + 60}" rx="6"/>' for x0, x1 in BODY.values()]
    out += [text(WIDE / 2, 22, "&uarr; the USB-C end of the PocketBeagle is at this end &uarr;", "hd", "middle"),
            text(BODY["P1"][0], 54, "LEFT: the white socket and the tape (header P1)", "hd"), text(BODY["P2"][0], 54, "RIGHT: says FPC-40P 1.0MM (header P2)", "hd"),
            f'<rect class="fpc" x="62" y="{Y0 + PITCH * 5 - 6}" width="46" height="{PITCH * 9}" rx="3"/>', text(85, Y0 + PITCH * 5 - 12, "white socket", "sub", "middle"),
            f'<rect class="fpc" x="838" y="{Y0 + PITCH * 4 - 6}" width="34" height="{PITCH * 13}" rx="3"/>', text(855, Y0 + PITCH * 4 - 12, "wide pads", "sub", "middle")]
    words = [] if rows == 20 else [text((BODY["P1"][1] + BODY["P2"][0]) / 2, high - 6, "the top eight pairs of each", "sub", "middle")]   # the numbers go on last: a wire into a hole passes under its number
    for header in ("P1", "P2"):
        for n in range(1, 2 * rows + 1):
            pin, odd = f"{header}.{n:02d}", n % 2
            (x, y), kind = at(pin), KIND.get(pin, "past")
            out.append(f'<circle class="hole {kind}" cx="{x}" cy="{y}" r="7.5"/>')
            words.append(text(x - 16 if odd else x + 16, y + 4, c.pad(pin), "n", "end" if odd else "start"))
            if names: words.append(text(x - 56 if odd else x + 56, y + 4, short(pin) if n <= 36 else "no pin", "sub", "end" if odd else "start"))
    return "\n".join(out + list(over) + words + ["</svg>"])


def cable():
    """The case's cable arriving from the left, as in the photo."""
    out = []
    for pin, colour in CABLE.items():
        x, y = at(pin)
        out += lead(colour, f"M124,{y} H{x - 8}") + [text(126, y - 6, f"case cable: {colour}" if pin == SENSE else colour, "sub")]
    return out


def bank(closed):
    """The power bank's 5 V out coming onto left 39, and the break asked for in that wire: closed, or open."""
    x, y = at(VIN)
    out = ['<rect class="box" x="456" y="62" width="134" height="32" rx="4"/>', text(523, 76, "the bank's 5 V out:", "sub", "middle"), text(523, 89, "a USB-A's VBUS pad", "sub", "middle")]
    out += lead("orange", "M456,78 H434") + lead("orange", f"M404,78 H{x} V{y - 8}")
    out += lead("orange", "M434,78 H404") if closed else ['<path class="blade" d="M404,78 L431,63"/>']
    out += [f'<circle class="joint" cx="{cx}" cy="78" r="4.6" style="fill:{INK["orange"]}"/>' for cx in (434, 404)]
    return out + [text(392, 50, "the break: closed" if closed else "the break: OPEN", "sub" if closed else "hd")]


def the_map():
    return socket(20, "Both breakouts with the PocketBeagle out: every hole, the number printed beside it, what is on it, and what it must read", names=True)


def step1():
    over = cable() + bank(True) + [ring(VIN, "red"), ring(SENSE, "red")] + [ring(p, "amber") for p in AROUND]
    over += says([(True, "Red rings: 5 V on both."), (False, "39: key just pressed, no cable."), (False, "35: then a cable in the case."), (True, "Amber rings: 0 V, all eight."), (False, "A bridged hole is live too.")], Y0 + 28)
    return socket(8, "Step 1: with 5 V on left 39 and on left 35, the eight holes around them and the two data holes must each read 0 V", over=over)


def feeds():
    xc, yc = at(CELL)
    over = cable() + bank(False) + [ring(VIN, "red"), ring(SENSE, "red")]
    over += lead("red", f"M{xc + 8},{yc} H828") + [text(752, yc - 6, "the cells' lead", "sub")] + cross(730, yc)
    over += says([(True, "39: the bank's 5 V out, and"), (True, "a break to put in that wire."), (False, "35: the case cable's red."), (False, "Right 14: nothing on it now.")], Y0 + 28)
    return socket(8, "What feeds the socket: the bank's 5 V out on left 39 through a break in its wire, the case cable's red on left 35, nothing on right 14", over=over)


def dead():
    over = bank(False) + [ring(p, "red") for p in (VIN, SENSE, CELL)] + [ring(p, "black") for p in GROUNDS if (int(p[3:]) - 1) // 2 < 8]
    over += says([(True, "Break open, no cable in."), (True, "White rings: black probe, any."), (True, "Red rings: red probe, each."), (False, "All three must read 0 V"), (False, "before a board is pushed on.")], Y0 + 28)
    return socket(8, "The dead-socket check: the break open and no cable in, left 39, left 35 and right 14 each read 0 V against a ground hole", over=over)


def photo():
    href = "data:image/jpeg;base64," + base64.b64encode((HERE / "socket-check" / "socket.jpg").read_bytes()).decode()
    calls = [(VIN, "39: 5 V in"), ("P1.03", "37: a processor pin"), (SENSE, "35: the cable's red"), ("P1.09", "31: white"), ("P1.11", "29: green"),
             (w.SENSOR_SUPPLY, "28: 3.3 V"), ("P1.15", "25: black, ground"), ("P1.36", "6: the last pair of pins"),
             (CELL, "14: the battery pin"), ("P2.15", "15: ground"), (c.SUPPLY, "23: 3.3 V"), ("P2.36", "36: the last pair of pins")]
    M = 310   # a margin each side of the photo, for the words
    out = [f'<svg id="photo" viewBox="0 0 {1300 + 2 * M} 1010" role="img" aria-label="Kevin\'s photo of the socket with the board out, some holes ringed and named by the number printed beside them">',
           f'<image href="{href}" x="{M}" y="0" width="1300" height="1010"/>']
    for pin, words in calls:
        (x, y), left = seen(pin), pin.startswith("P1")
        x += M
        line = f"M{x - 13 if left else x + 13},{y} H{M - 8 if left else M + 1308}"
        out += [f'<path class="callc" d="{line}"/>', f'<path class="call" d="{line}"/>', f'<circle class="callc" cx="{x}" cy="{y}" r="13"/>', f'<circle class="call" cx="{x}" cy="{y}" r="13"/>',
                text(M - 16 if left else M + 1316, y + 8, words, "hd", "end" if left else "start")]
    return "\n".join(out + ["</svg>"])


def zero_rows(): return "\n".join(f"  <tr><td>{what}</td><td>{said(pins)}</td><td></td></tr>" for what, pins in ZERO)


PAGE = """<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Guyght Phone: check the empty socket before a new board goes in</title>
<!-- Drawn by socket_check.py. Change it there and run `python3 socket_check.py > socket-check.html`; do not edit this file. -->
<style>__STYLE__
:root {__DARK__ --amber: #ffd24a; }
main { max-width: 1240px; }
p, li { max-width: 80ch; }
td { white-space: normal; } td:last-child { min-width: 90px; }
.fix { border-left: 4px solid var(--power); padding: 4px 14px; } .fix b { color: var(--power); }
svg { min-width: 900px; } #photo .hd { font-size: 24px; }
.board { fill: color-mix(in srgb, var(--addr) 16%, var(--surface)); stroke: var(--addr); stroke-width: 1.5; }
.fpc { fill: var(--surface); stroke: var(--muted); }
.hole { fill: var(--surface); stroke: var(--muted); stroke-width: 1.5; }
.hole.gnd { fill: var(--bg); stroke: var(--ink); stroke-width: 3; } .hole.live { fill: var(--power); stroke: var(--power); } .hole.past { fill: none; stroke-dasharray: 3 3; }
.ring { fill: none; stroke-width: 3.2; } .ring.red { stroke: var(--power); } .ring.amber { stroke: var(--amber); } .ring.black { stroke: var(--ink); }
svg .n { font: 600 12.5px var(--mono); paint-order: stroke; stroke: color-mix(in srgb, var(--addr) 16%, var(--surface)); stroke-width: 4px; }
svg .bn { font: 700 12px var(--sans); fill: var(--bg); }
.badge { fill: var(--ink); } .joint { stroke: var(--muted); stroke-width: 0.8; }
.blade { stroke: var(--ink); stroke-width: 3; fill: none; stroke-linecap: round; }
.cut { stroke: var(--power); stroke-width: 3.5; fill: none; stroke-linecap: round; } .cuth { stroke: var(--surface); stroke-width: 8; fill: none; stroke-linecap: round; }
.call { stroke: #fff; stroke-width: 2.5; fill: none; } .callc { stroke: #000; stroke-width: 6; fill: none; opacity: 0.7; }
.chip.h { width: 11px; height: 11px; border-radius: 50%; background: var(--surface); border: 1.5px solid var(--muted); }
.chip.h.live { background: var(--power); border-color: var(--power); } .chip.h.gnd { background: var(--bg); border: 3px solid var(--ink); } .chip.h.past { background: none; border-style: dashed; }
</style>
<main>
<header>
  <p class="eyebrow">Guyght Phone · the socket</p>
  <h1>Check the empty socket before a new board goes in</h1>
  <p><b>2026-12-26, what has changed since this page was drawn, and it matters here:</b> the cells' + is on the battery pin
  (P2's pad 14), so <b>the socket is LIVE even with every cable out: take the cells out before a board goes on or comes
  off.</b> The bank's 5 V has no wire to P1's hole 39 any more (where the lists below still expect it, read "nothing").
  P2's pad 19 is no longer Back's: it is the soft clicker's, an output to a transistor's base. The panel's switch on pad 33
  is a MOSFET's driver. What is true now: <a href="wiring-guide.html">wiring-guide.html</a>.</p>
  <p>Two PocketBeagle 2 boards have died in this socket. The first (2026-12-20) had a short on one of its internal
  supply rails; what caused it is not known. The second (2026-12-25) went as it was pushed in, and its 3.3 V rail is
  now shorted to ground, which is what 5 V into a signal pin leaves.</p>
  <p class="fix"><b>The second board went onto a live socket.</b> The Mac was in the case's USB-C, so 5 V was on left 35
  and a computer was on the two data holes; the cells' lead was on right 14; and left 39, the board's supply pin, was
  fed as well (by that cable or by the bank, which opens its socket when a load is put on it). A board pushed onto
  that is hot-plugged: its pins do not all touch at once, so voltage can arrive before ground does. <b>That is the
  likely cause, not a found one.</b> Solder between a red joint and a hole beside it would leave the same dead board,
  and would kill the next one in a dead socket too: step 1 looks for it. No board in until step 3 passes.</p>
  <p class="open"><b>Read by you at 16:49 on the 25th, the board out and a cable in:</b> 0 V everywhere but left 35, at
  about 4.5 V. Left 39 is on the VBUS of one of the bank's USB-A sockets: 1.5 to 2 V with the bank asleep, 5 V after
  its key is held a second. So left 39 and left 35 are two wires. This page had them as one from 14:18 (your "the USB
  5V next to it", which I took for left 35's wire). Whether a link was lifted since or I read that wrong, the box above
  stands.</p>
  <p class="open"><b>Every number here is the one printed beside the hole on the side you see with the PocketBeagle
  out</b> (since 2026-12-25, 14:00; your photo of 13:55). Before, the left breakout's holes went by the numbers on its
  underside ("printed 6" and so on), which are other holes on the side that shows: readings taken by those were on
  other pins.</p>
</header>

<section>
  <h2>The socket as you see it</h2>
  <p>The PocketBeagle out, its USB-C end away from you. <b>Left</b> is the breakout with the white socket and the tape:
  its numbers run from 39 and 40 at the USB-C end down to 1 and 2, and from this side they are upside down. <b>Right</b>
  is the one that says FPC-40P 1.0MM, with the panel's wires on its wide pads: its numbers are the header's own, 1 and
  2 at the USB-C end. On both, the odd number of a pair is the left hole. The last two pairs of each have no pin.</p>
  <div class="tablewrap">__MAP__</div>
  <ul class="legend">
    <li><span class="chip h"></span>must read 0 V with no board in</li>
    <li><span class="chip h live"></span>may be live: left 39 from the bank, left 35 with a cable in, right 14 only if the cells' lead is still on it, left 19 a fraction of the cell</li>
    <li><span class="chip h gnd"></span>ground: the black probe</li>
    <li><span class="chip h past"></span>no pin: past the end of the header</li>
  </ul>
  <p>Not to scale: the gap between the two is drawn wide, for the names. The names are the pin tables' (S1 to S16 the
  Hall sensors, DATA and addr the panel's lines, × a pin nothing may go on).</p>
  <div class="tablewrap">__PHOTO__</div>
  <p>Your photo of 13:55. The four wires of the case's cable are where they belong: red in 35, white in 31, green in 29,
  black in 25. Left 5 is joined in solder to 3, and a wire is in 4: both past the header, a tie point.</p>
</section>

<section>
  <h2>Step 1: is a red joint touching a hole beside it?</h2>
  <p><b>By volts, the board out, now that the two red joints are two wires.</b> A hole bridged to a live joint reads
  what the joint reads; a clean one reads 0 V. Ohms from left 39 says nothing while the bank's wire is on it: the
  sleeping bank holds 1.5 to 2 V there. Left 37 sits between the two red joints and is a processor pin; left 31 and 29
  are the data pair, with nothing on the board to protect them.</p>
  <div class="tablewrap">__STEP1__</div>
  <div class="tablewrap"><table>
    <tr><th>Volts, black probe on a ground hole</th><th>Should read</th><th>Reading</th></tr>
    <tr><td>A cable in the case's USB-C, so left 35 is live: left __BY_SENSE__</td><td><b>0 V, all five</b></td><td>16:49: "0v everywhere" but left 35, if these five were among them</td></tr>
    <tr><td><b>Nothing in the case's USB-C</b>, the bank's key just pressed, so left 39 is at 5 V: left __BY_VIN__. Then left 39 again</td><td><b>0 V, all three</b>, and left 39 still at 5 V after them. If it has dropped, press and read again: the bank lets go after about half a minute with no load, and after half of that while it charges</td><td></td></tr>
    <tr><td>In both of those: left 31 (white) and left 29 (green)</td><td>under 0.5 V</td><td></td></tr>
    <tr><th>Ohms, nothing plugged in</th><th>Should read</th><th>Reading</th></tr>
    <tr><td>Left 31 (white) to left 29 (green)</td><td>open</td><td></td></tr>
    <tr><td>Left 31 and left 29, each to ground (left 25, black)</td><td>open (megohms)</td><td></td></tr>
    <tr><td>The cable's foil and bare drain wire to the red wire, at the case's USB-C breakout</td><td>open: in the photo of that breakout the foil lies against the solder where red, green and white sit side by side</td><td></td></tr>
  </table></div>
</section>

<section>
  <h2>Step 2: what feeds the socket, and a break to put in the bank's wire</h2>
  <p>As read at 16:49. The board runs from the bank's 5 V out and from nothing else. With no board in, three holes
  can be live:</p>
  <div class="tablewrap">__FEEDS__</div>
  <ul>
    <li><b>Left 39: the bank's 5 V out</b>, from the VBUS pad of one of its USB-A sockets. 1.5 to 2 V with the bank
    asleep, 5 V after its key.</li>
    <li><b>Left 35: the case cable's red</b>, live only with a cable in. That pin only tells the board a cable is in.</li>
    <li><b>Right 14: nothing.</b> "0v everywhere" is taken to include it, which means the cells' lead is off it. If it
    reads the cell's 3 to 4.2 V, the lead is still on. The panel's + and the relays stay on the cell, behind the fuse.</li>
  </ul>
  <p class="fix"><b>Asked of you, not done: a break in the red wire to left 39.</b> The bank's chip (SW6201) opens a
  USB-A socket by itself when a load is put on it: that is its datasheet, as noted on the 20th, and not tried here. A
  board pushed onto the socket is such a load. The 5 V would then switch on while the board's pins are still finding
  their holes: the hot-plug again, with no cable in and nobody at the key. The 1.5 to 2 V on the sleeping socket fits
  a chip that is looking for a load, which is a fit and not a proof. My notes of its datasheet have no way to turn that off.</p>
  <ul>
    <li><b>What:</b> the wire cut, a piece of socket strip on one end and a header pin on the other. The socket half
    goes on the bank's end, so the end that can come live is not a bare pin. A switch does it too if it is good for an
    amp: the slide switches on the parts list are 50 to 300 mA parts.</li>
    <li><b>When:</b> open before a board goes on and before one comes off. Closed once the board is seated.</li>
    <li><b>With no part at hand:</b> lift the wire at the bank's pad, not at left 39, and solder it back there once the
    board is seated.</li>
  </ul>
  <p>The whole of the bank's wiring, wire by wire: <a href="morning.html">morning.html</a>. The case's USB-C socket:
  <a href="usb-guide.html">usb-guide.html</a>.</p>
</section>

<section>
  <h2>Step 3, every time: the socket is dead before a board is pushed on</h2>
  <p class="fix"><b>Nothing in the case's USB-C. The break in the bank's wire open.</b> Then the meter, volts: left 39,
  left 35 and right 14, each against a ground hole. <b>All three 0 V, or no board goes in.</b> With the bank's wire
  closed this cannot pass: left 39 sits at 1.5 to 2 V, and the bank answers a load with 5 V. It is the meter that says
  the socket is dead, each time, and not the bank's display.</p>
  <div class="tablewrap">__DEAD__</div>
  <p>Then the board on, all the way down, and the break closed: the bank may start the board by itself, and if not,
  its key does. <b>A board comes off the same way round:</b> shut down, the cable out, the break open, then pull.</p>
</section>

<section>
  <h2>The socket powered, no board in: volts</h2>
  <p>The rule behind every row: with the board out, the only holes allowed to be live are the ones that feed the board.
  The board makes its own 3.3 V and drives or reads every signal pin, so with no board in the socket those must all
  sit at 0 V. Black probe on a ground hole (__GROUNDS__).</p>
  <p>Yours of 16:49, a cable in: "0v everywhere" but left 35.</p>
  <div class="tablewrap"><table>
    <tr><th>The bank on, then a charger or the Mac in the case's USB-C</th><th>Should read</th><th>Reading</th></tr>
    <tr><td>Left __NEAR__: the holes around the red, white and green joints</td><td>0 V. <b>Anything above 0.3 V is a finding</b></td><td></td></tr>
    <tr><td>Left 31 (white) and left 29 (green)</td><td>under 0.5 V. <b>Anything near 5 V is a finding</b></td><td></td></tr>
    <tr><td>Left 28 and right 23: the two 3.3 V holes</td><td>0 V</td><td></td></tr>
    <tr><td>Left 35 (red)</td><td>about 5 V with a cable in, never over 5.5 V. <b>With nothing in the case's socket: 0 V.</b> If it is live then, the bank's USB-C is feeding the red wire backwards</td><td>16:49: about 4.5 V, the Mac in (the bank charges from the same wire). With nothing in: not read</td></tr>
    <tr><td>Left 39: the bank's 5 V out</td><td>4.8 to 5.3 V with the bank awake, the same with and without a cable in the case's socket. Never over 5.5 V. Asleep, 1.5 to 2 V. The break open, 0 V. (With no board in, the bank lets go about half a minute after its key: press it just before you read)</td><td>16:49: 5 V after the key, 1.5 to 2 V asleep</td></tr>
    <tr><td>Right 14: the board's battery pin</td><td>0 V: nothing is on it. The cell's own 3.0 to 4.2 V here means the cells' lead is still on</td><td>16:49: 0 V, if it was among "everywhere"</td></tr>
    <tr><td>Every hole with a wire that is new since the 23rd (the drum's push, the buttons moved)</td><td>0 V</td><td></td></tr>
  </table></div>
</section>

<section>
  <h2>Pass 1: every hole that must read 0 V</h2>
  <p>Written on the 21st for the first board's socket. Yours of 16:49 was with a cable in: "0v everywhere" but left
  35. The bank on, no cable in. Anything above about
  0.3 V is a finding: write down the hole and the voltage. These are the plain holes of the map.</p>
  <div class="tablewrap"><table>
    <tr><th>What</th><th>Holes</th><th>Any above 0.3 V?</th></tr>
__ZERO__
  </table></div>
</section>

<section>
  <h2>Pass 2: how hard can a live hole push?</h2>
  <p>For left __TAP__ (the cell tap, through its resistors: a fraction of the cell's voltage, under 3.3 V), and for any
  hole of pass 1 that read above 0.3 V: the meter on milliamps, from that hole to ground.</p>
  <ul>
    <li><b>A few microamps up to about 0.1 mA:</b> it comes through large resistors and cannot hurt a chip.</li>
    <li><b>A milliamp or more:</b> a real feed into a pin of an unpowered board. Find where it comes from before a board goes in.</li>
    <li><b>Never the milliamp meter on left 39, left 35 or right 14.</b> Those are supplies and the meter is a short
    across them. On left 39 it is also a load: the bank opens its socket into that short.</li>
  </ul>
</section>

<section>
  <h2>Pass 3: ohms, everything unpowered</h2>
  <ul>
    <li>Left 33 to 31, and left 31 to 29: no continuity. They sit one under the other, and 5 V bridged onto a data pin is one way the first board could have been hurt.</li>
    <li>Left 28 to ground and right 23 to ground: not a short. Expect hundreds of ohms or more from the sensors and controls.</li>
    <li>The five ground holes (__GROUNDS__): all connected to each other.</li>
  </ul>
  <p>From a hole to the header pin: right n is P2's pin n; left odd n is P1's pin 40 &minus; n, left even n is P1's pin
  42 &minus; n (left 39 is P1.01, left 40 is P1.02, left 5 is P1.35, left 6 is P1.36).</p>
</section>
</main>
"""

if __name__ == "__main__":
    near = sorted({c.pad(p) for p in AROUND} - {c.pad(p) for p in DATA} | {c.pad(p) for d in DATA for p in beside(d) if KIND[p] == "zero" and p not in DATA}, reverse=True)
    print(PAGE.replace("__STYLE__", STYLE).replace("__DARK__", DARK).replace("__MAP__", the_map()).replace("__PHOTO__", photo()).replace("__STEP1__", step1())
          .replace("__FEEDS__", feeds()).replace("__DEAD__", dead()).replace("__ZERO__", zero_rows())
          .replace("__AROUND__", ", ".join(str(c.pad(p)) for p in AROUND)).replace("__NEAR__", ", ".join(map(str, near)))
          .replace("__GROUNDS__", said(GROUNDS)).replace("__TAP__", str(c.pad(TAP)))
          .replace("__BY_VIN__", ", ".join(str(c.pad(p)) for p in BY_VIN)).replace("__BY_SENSE__", ", ".join(str(c.pad(p)) for p in BY_SENSE)))
