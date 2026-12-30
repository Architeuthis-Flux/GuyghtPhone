#!/usr/bin/env python3
"""Draw usb-guide.html: the one USB-C socket on the case, pad by pad: what charges the power bank, what reaches the
PocketBeagle, and the two places a CC line matters.

  python3 usb_guide.py > usb-guide.html        (run by hand: the Makefile has no rule for it)

Kevin, 2026-12-25: "I'm connecting the power bank board via my usb port on the board, but it doesn't seem to be
charging from it. Do I need to connect the blue SBU / cc pin on the port to get it to trigger charging? let's make a
USB wiring guide". The header pins and the numbers printed at them are wiring_guide.py's (its cards "usb" and "bank"
say the same wires in a line each); the look is wiring.py's page, dark as the other guides are. One list, WIRES, is
the picture and the table. The photo in usb-guide/ is Kevin's, of that day. What the bank is (an SW6201 board whose
USB-C socket works both ways and prefers to be the supply) is HANDOFF.md's, 2026-12-20.
"""
import base64, re
from pathlib import Path
import wiring
from wiring import INK
from wiring_guide import where

HERE = Path(__file__).parent
STYLE = re.search(r"<style>(.*?)</style>", wiring.PAGE, re.S).group(1)  # the look of wiring.html
DARK = re.search(r"prefers-color-scheme: dark\) \{\s*:root \{(.*?)\}", STYLE, re.S).group(1)

SENSE, DP, DM, GND, OWN5V, VIN = "P1.05", "P1.11", "P1.09", "P1.15", "P1.07", "P1.01"
RD, RP = "5.1 k", "12 k"   # a sink's resistor from CC to ground; a supply's from CC to its 5 V: 56 k offers USB's own half amp, 22 k 1.5 A, 10 k 3 A. Kevin put 12 k in (2026-12-25): it reads as 3 A
RP_VOLTS = 5 * 5.1 / (12 + 5.1)   # what the bank then reads on its CC, against its own 5.1 k
assert 1.31 < RP_VOLTS < 2.04, "12 k against 5.1 k is not inside the band a sink takes for 3 A (1.31 to 2.04 V)"

# The socket's pads, as its breakout prints them, down the picture: (key, y, what is printed, what it is)
ROWS = [("vbus", 100, "A4 A9 B4 B9", "VBUS: the 5 V coming in"), ("cc1", 150, "A5", "CC1"), ("cc2", 190, "B5", "CC2"), ("gnd", 240, "A1 A12 B1 B12", "GND"),
        ("dp", 300, "A6 and B6", "D+"), ("dm", 340, "A7 and B7", "D−"), ("sbu", 390, "A8 B8", "SBU1, SBU2"), ("ss", 430, "A2 A3 A10 A11, B2 B3 B10 B11", "the fast pairs")]
Y = {key: y for key, y, _, _ in ROWS}
BANK = {"red": 80, "cc": 125, "black": 170}                                  # the cut cable into the bank's socket: its wires' rows
HEAD = {GND: 285, SENSE: 325, DP: 365, DM: 405, OWN5V: 445}                  # the header's pins' rows

# Every wire: (the socket's row or "bank", colour or None for a resistor or nothing, what goes on, where it ends, why, its paths in the picture)
WIRES = [
    ("vbus", "red", "red, the heavier the better: all the charging current is in it", "the cut cable's red, to the bank", "The bank charges from this and from nothing else.",
     [f"M300,{Y['vbus']} H540 V{BANK['red']} H700"]),
    ("vbus", "red", "red, thin", where(SENSE), "It only tells the PocketBeagle's port that a cable is in: a few tenths of a milliamp.",
     [f"M540,{Y['vbus']} V{HEAD[SENSE]} H700"]),
    ("cc1", None, f"a {RD} resistor", "the socket's GND", "A USB-C charger, or the Mac's USB-C port, keeps its 5 V off until it sees this.", [f"M300,{Y['cc1']} H340", f"M400,{Y['cc1']} H430 V{Y['gnd']}"]),
    ("cc2", None, f"a {RD} resistor of its own", "the socket's GND", "The same, for the plug the other way up. Not joined to CC1.", [f"M300,{Y['cc2']} H340", f"M400,{Y['cc2']} H410 V{Y['gnd']}"]),
    ("gnd", "black", "black", f"the cut cable's black, to the bank; and {where(GND)}", "One ground for all of it. The cables' braid goes here too.",
     [f"M300,{Y['gnd']} H600 V{BANK['black']} H700", f"M600,{Y['gnd']} V{HEAD[GND]} H700"]),
    ("dp", "green", "green; A6 and B6 bridged", where(DP), "The data, for a computer to find the PocketBeagle. Bridged so the plug works either way up.", [f"M300,{Y['dp']} H500 V{HEAD[DP]} H700"]),
    ("dm", "white", "white; A7 and B7 bridged", where(DM), "The same.", [f"M300,{Y['dm']} H470 V{HEAD[DM]} H700"]),
    ("sbu", None, "nothing", "", "Not used by charging or by USB 2 data.", []),
    ("ss", None, "nothing", "", "USB 3's pairs: the PocketBeagle's port is USB 2.", []),
    ("bank", None, f"a {RP} resistor, at the cut end", "from the bank cable's CC wire to its red", "Tells the bank that a supply is there. Only if the plug has none inside: test 1.", [f"M700,{BANK['cc']} H650 V118"]),
]


def lead(colour, d):  # a wire in its colour, cased as wiring.py's are so black and white show on any ground
    return [f'<path class="halo" d="{d}"/>', f'<path class="casing" d="{d}"/>', f'<path class="wire" style="stroke:{INK[colour]}" d="{d}"/>']


def text(x, y, s, cls="lbl", anchor="start"): return f'<text class="{cls}" x="{x}" y="{y}" text-anchor="{anchor}">{s}</text>'
def joint(x, y, colour): return f'<circle class="joint" cx="{x}" cy="{y}" r="4.6" style="fill:{INK[colour]}"/>'


def picture():
    out = ['<svg id="whole" viewBox="0 0 1000 480" role="img" aria-label="The case\'s USB-C socket: each pad, and where its wire goes: the power bank, the PocketBeagle header, or a resistor to ground">']
    out += ['<rect class="box" x="20" y="60" width="280" height="395" rx="5"/>', text(30, 50, "The USB-C socket on the case", "hd"), text(30, 472, "pads as its breakout prints them", "sub")]
    for key, y, printed, name in ROWS:
        out += [text(30, y - 3, printed, "pin"), text(30, y + 11, name, "sub")]
    out += ['<rect class="box" x="700" y="40" width="280" height="160" rx="5"/>', text(710, 30, "Power bank (SW6201): its USB-C socket", "hd"),
            text(714, BANK["red"] + 4, "the cut cable's red (VBUS)"), text(714, BANK["cc"] + 4, "its CC wire (the blue? test 1)"), text(714, BANK["black"] + 4, "its black (GND)"),
            text(714, 192, "its green and white: cut short, on nothing", "sub")]
    out += ['<rect class="box" x="700" y="255" width="280" height="205" rx="5"/>', text(710, 245, "PocketBeagle, header P1", "hd")]
    for pin, label in ((GND, "GND"), (SENSE, "a cable is in"), (DP, "D+"), (DM, "D−")):
        out.append(text(714, HEAD[pin] + 4, f"{where(pin)} · {label}"))
    out += [text(714, HEAD[OWN5V] + 4, f"{where(OWN5V)} · NOTHING", "stamp"), text(714, 215, "The bank's 5 V OUT: no wire to the board", "sub"), text(714, 228, f"since 12-26 (it was on {where(VIN)}).", "sub")]  # (two lines: as one it ran 136 units past the drawing's edge)
    for _, colour, *_, paths in WIRES:
        for d in paths:
            out += lead(colour or "grey", d)
    out += [joint(540, Y["vbus"], "red"), joint(600, Y["gnd"], "black"), joint(430, Y["gnd"], "black"), joint(410, Y["gnd"], "black"), joint(650, BANK["red"], "red")]
    for y, label in ((Y["cc1"], RD), (Y["cc2"], RD)):
        out += [f'<rect class="rbody" x="340" y="{y - 8}" width="60" height="16" rx="3"/>', text(370, y + 4, label, "lbl", "middle")]
    out += [f'<rect class="rbody" x="642" y="{BANK["red"] + 8}" width="16" height="30" rx="3"/>', text(636, BANK["red"] + 28, RP, "lbl", "end"),
            f'<path class="wire" style="stroke:{INK["grey"]}" d="M650,{BANK["red"]} V{BANK["red"] + 8}"/>']
    out += [text(310, Y["sbu"] + 4, "nothing", "sub"), text(310, Y["ss"] + 4, "nothing", "sub")]
    return "\n".join(out + ["</svg>"])


def table():
    names = {key: (printed, name) for key, _, printed, name in ROWS}
    rows = []
    for key, colour, what, to, why, _ in WIRES:
        printed, name = names.get(key, ("the bank cable", "its CC wire"))
        swatch = f'<span class="swatch" style="background:{INK[colour]}"></span>' if colour else ""
        rows.append(f'<tr><td class="m">{printed}</td><td>{name}</td><td>{swatch}{what}</td><td>{to}</td><td>{why}</td></tr>')
    return "\n".join(rows)


def photo():
    href = "data:image/jpeg;base64," + base64.b64encode((HERE / "usb-guide" / "port.jpg").read_bytes()).decode()
    calls = [((300, 125), (640, 60), "A5, printed here, is CC1: its 5.1 k to GND."), ((320, 262), (640, 330), "A2 and A3, bare: a fast pair. Nothing on them."),
             ((545, 180), (640, 150), "A1: this end of the row is GND."), ((215, 235), (640, 240), "One piece of solder over several pads: test 2.")]
    out = ['<svg id="port" viewBox="0 0 1640 1200" role="img" aria-label="Kevin\'s photo of the socket\'s breakout, with what is printed on it called out">', f'<image href="{href}" x="0" y="0" width="947" height="1200"/>']
    for (x, y), (lx, ly), words in calls:
        line = f"M{x},{y} L{lx + 310},{ly + 60} H{lx + 330}"
        out += [f'<path class="callc" d="{line}"/>', f'<path class="call" d="{line}"/>', f'<circle cx="{x}" cy="{y}" r="9" class="call"/>', text(lx + 338, ly + 65, words, "hd")]
    return "\n".join(out + ["</svg>"])


PAGE = """<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>Guyght Phone: the USB-C socket on the case</title>
<!-- Drawn by usb_guide.py. Change it there and run `python3 usb_guide.py > usb-guide.html`; do not edit this file. -->
<style>__STYLE__
:root {__DARK__}
main { max-width: 1240px; }
p, li { max-width: 78ch; }
#whole { min-width: 900px; } #port { max-width: 1100px; } #port .hd { font-size: 25px; }
.joint { stroke: var(--muted); stroke-width: 0.8; }
.rbody { fill: var(--surface); stroke: var(--ink); stroke-width: 1.6; }
svg .stamp { font: 700 12.5px var(--sans); fill: var(--warn); letter-spacing: 0.05em; }
svg .pin { font: 600 12.5px var(--mono); }
.call { stroke: #fff; stroke-width: 2; fill: none; } .callc { stroke: #000; stroke-width: 5; fill: none; opacity: 0.7; }
td { white-space: normal; } td.m { white-space: nowrap; }
</style>
<main>
<header>
  <p class="eyebrow">Guyght Phone · USB</p>
  <h1>The USB-C socket on the case</h1>
  <p>One socket, two jobs: it charges the power bank, and a computer plugged into it finds the PocketBeagle. This page
  is where each of its pads goes, and why the bank is not charging yet.</p>
  <p class="open"><b>Nothing here has been measured by me.</b> It is from the two photos of 2026-12-25, the bank's
  datasheet as noted on the 20th, and how USB-C decides who supplies. <b>Yours, that afternoon: the bank end is the
  cable's plug in the bank's own socket, and with __RP__ from its CC wire to its red the bank charges.</b></p>
</header>

<section>
  <h2>1. Why it does not charge: CC, in two places</h2>
  <p><b>SBU plays no part</b> (printed A8 and B8: leave them bare). What switches charging on is <b>CC</b>, printed
  A5 and B5, and it matters at two places that are <b>not joined to each other</b>:</p>
  <ul>
    <li><b>At the case's socket, facing the charger.</b> A USB-C charger, or the Mac's USB-C port, puts no 5 V on a
    C-to-C cable until it sees __RD__ from CC to ground. The socket needs one from A5 to GND and another from B5 to
    GND: two, so that the plug works either way up. An A-to-C cable gives its 5 V without them.</li>
    <li><b>At the bank's own socket, facing your cut cable.</b> The bank has to see a supply on <i>its</i> CC: a
    resistor from CC up to the 5 V. An A-to-C cable has that inside its plug (56 k). A C-to-C cable has none: it
    brings CC out as a loose wire, which is probably your blue one, and with that wire on nothing the bank may see 5 V
    and still not take it.</li>
  </ul>
  <p class="open"><b>Do not solder the blue wire to the socket's A5 or B5.</b> That hands the bank's CC to whatever is
  plugged in. This bank prefers to be the supply: into a laptop it would feed the laptop, and a computer that is being
  fed takes the other part in the talk too, so it would no longer find the PocketBeagle. And with the 5.1 k on that pad
  the bank sees something asking to be fed, and drives its 5 V back out of the case.</p>
</section>

<section>
  <h2>2. Where each pad goes</h2>
  <div class="tablewrap">__WHOLE__</div>
  <div class="tablewrap"><table>
    <tr><th>Printed</th><th>Is</th><th>On it</th><th>Goes to</th><th>Why</th></tr>
__TABLE__
  </table></div>
  <ul>
    <li><b>Three 5 V that never meet.</b> The socket's VBUS (to the bank's charging cable, and to __SENSE__ which only
    looks at it). The bank's 5 V out: <b>since 2026-12-26 it has no wire to the board</b>, which runs from the cells themselves on the battery pin (<a href="wiring-guide.html">wiring-guide.html</a>). (On 2026-12-25 it was on __VIN__ by a wire of its own, read at 16:49.) <b>The socket's red on __SENSE__ went in on 2026-12-26</b>, and a computer finds the board on this socket at 192.168.6.2. The PocketBeagle's own USB-C 5 V, which is __OWN__:
    <b>nothing goes on it</b>. Any two of them joined is two supplies fighting; this morning's hub that kept dropping
    off the Mac looked like that.</li>
    <li><b>The data pair goes to the header only.</b> The bank cable's own green and white are cut short and taped:
    if they also reach the socket's D+ and D−, the bank's socket hangs on the PocketBeagle's data.</li>
    <li><b>The plug in the bank's socket stays there.</b> Nothing else is ever plugged into the bank's USB-C.</li>
    <li><b>The resistors:</b> for the 56 k there are twenty 56.2 k 0805 from Mouser (CRCW0805) on the parts list.
    A __RD__ should be in one of the resistor kits, which I have not seen inside; 4.7 k or 5.6 k does as well (a
    charger takes anything within a fifth of 5.1 k).</li>
  </ul>
</section>

<section>
  <h2>3. The socket as it is in your photo</h2>
  <div class="tablewrap">__PORT__</div>
  <p>The names are the breakout's own print: the A row on this face, A1 at the end by the shell's leg; the B row I
  cannot see. Go by what is printed at each pad, not by counting: the B row runs the other way.</p>
</section>

<section>
  <h2>4. Three tests, in this order</h2>
  <ol>
    <li><b>Which cable is it, and which wire is CC?</b> Take the plug out of the bank and put it in the spare
    breakout on the bench. Meter the blue wire's cut end to the spare's pads: a beep at <span class="m">A5</span> is
    CC; at <span class="m">A8</span> or <span class="m">B8</span> it is SBU (then CC is another wire: try each); at
    A2, A3, A10 or A11 it is a fast pair. Then, on the spare, ohms from <span class="m">A5</span> to
    <span class="m">A4</span>: <b>about 56 k means the plug has its resistor inside</b> and the bank's side needs
    nothing; no reading means it is a C-to-C cable and wants the __RP__ from that CC wire to the red, at the cut end.</li>
    <li><b>Nothing touching under the solder.</b> With nothing plugged in and the bank's plug out: no beep between
    neighbours on the socket's breakout, A4 to A5, A5 to A6, A6 to A7, A7 to A8, A8 to A9, and none from red to
    green, red to white, or red to black. (A4 with A9, and A1 with A12, may beep: they are the same thing.) <b>Red
    onto green or white would put 5 V into a 3.3 V pin of the PocketBeagle.</b> After the resistors are on: A5 to
    GND reads 5.1 k, B5 to GND reads 5.1 k, A5 to B5 reads 10.2 k.</li>
    <li><b>Which half is failing.</b> Charger in the case's socket, volts from the socket's VBUS to its GND:
      <div class="tablewrap"><table>
        <tr><th>It reads</th><th>Then</th></tr>
        <tr><td class="m">0 V with a C-to-C cable</td><td>the charger is not being asked: the two __RD__ at the socket</td></tr>
        <tr><td class="m">0 V with an A-to-C cable</td><td>the red or the black is not where it should be: test 2 again</td></tr>
        <tr><td class="m">5 V here, 0 V at the bank end</td><td>the cut cable's red or black is open</td></tr>
        <tr><td class="m">5 V at both, no charging</td><td>the bank sees no supply on its CC: the __RP__ of test 1</td></tr>
        <tr><td class="m">5 V with nothing plugged in</td><td>the bank is feeding backwards: its CC is reaching a 5.1 k. Unplug it and look for the blue wire</td></tr>
      </table></div>
    </li>
  </ol>
</section>

<section>
  <h2>5. What the resistor at the bank decides, and what is not known</h2>
  <ul>
    <li><b>The resistor at the bank says how much it may take:</b> 56 k a plain USB port's half amp, 22 k 1.5 A,
    10 k 3 A. <b>You put __RP__ in, and the bank takes that for 3 A</b>: against its own 5.1 k it reads __VOLTS__ V
    on its CC, and the 3 A band runs from 1.31 to 2.04 V (10 k would read 1.69 V: nothing gained).
    <b>The socket's two 5.1 k hide the real charger from the bank</b>, so that is a promise made once, for every
    charger: the bank now asks 3 A of whatever is in the socket, and a hub or a small charger gives what it has
    or sags. <b>Your readings that afternoon: 0.75 A from one hub, 1.3 A from another, 1.8 A from the Mac's own
    USB-C port.</b> 1.8 A is 9 W, about five hours for the 10 Ah cell from empty.</li>
    <li><b>What holds it at 1.8 A is not known.</b> The meter says which: volts from red to black at the bank end
    while it charges. 4.8 V or more there, and 1.8 A is the bank's own choice (how full the cell is, or what its
    board is set to). 4.6 V or less, and the wires are costing it.</li>
    <li><b>At 3 A the wire counts.</b> A tenth of an ohm in the red and black together is 0.3 V gone: the red and
    the black on more than one pad each, short, and the heavier of the wires you have.</li>
    <li><b>Not known:</b> whether this bank would also charge from 5 V with nothing on its CC (it was not charging
    before the resistor, which may have been the socket's side); how much it really takes from a supply that has
    3 A to give; whether your breakout already joins A6 with B6 and
    A7 with B7 (meter them: if not, the two bridges are wire).</li>
    <li><b>Not on this page:</b> fast charging at more than 5 V. The red wire also goes to __SENSE__, which is made
    for 5 V.</li>
  </ul>
</section>
</main>
"""

if __name__ == "__main__":
    print(PAGE.replace("__STYLE__", STYLE).replace("__DARK__", DARK).replace("__WHOLE__", picture()).replace("__TABLE__", table()).replace("__PORT__", photo())
          .replace("__RD__", RD).replace("__RP__", RP).replace("__VOLTS__", f"{RP_VOLTS:.2f}").replace("__SENSE__", where(SENSE)).replace("__VIN__", where(VIN)).replace("__OWN__", where(OWN5V)))
