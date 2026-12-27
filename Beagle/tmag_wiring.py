#!/usr/bin/env python3
"""Draw tmag-wiring.html, the wiring of the sixteen TMAG5273 sensors to the PocketBeagle 2's P1
header, from the table in tmag_pins.h, through an FPC-40 breakout board plugged onto P1: drawn from
the side Kevin solders on, with the numbers as they are printed on that side.

  python3 tmag_wiring.py > tmag-wiring.html        (or: make tmag-wiring.html)

tmag-map.jpg, the picture of the panel's back with the sensors numbered, is put into the page
if it is beside this file.
"""
import base64
import re
from pathlib import Path

HERE = Path(__file__).parent
src = (HERE / "tmag_pins.h").read_text()
SCL = re.search(r'SCL = \{"(P1\.\d\d)"', src).group(1)
SDA = re.findall(r'^\s+\{"(P1\.\d\d)",.*// S(\d+)', src, re.M)
assert len(SDA) == 16 and [int(n) for _, n in SDA] == list(range(1, 17)), "tmag_pins.h's SDA table is not the shape this expects"
SUPPLY, GROUND = re.search(r'SUPPLY\[\] = "(P1\.\d\d)", GROUND\[\] = "(P1\.\d\d)"', src).groups()
PLACE = [(float(x), float(y)) for x, y in re.findall(r"\{(-?[\d.]+)f, (-?[\d.]+)f\}", src)]
assert len(PLACE) == 16

# header pin number -> (label, kind)
use = {int(SCL[3:]): ("SCL", "scl"), int(SUPPLY[3:]): ("3V3", "pwr"), int(GROUND[3:]): ("GND", "gnd")}
for pin, n in SDA: use[int(pin[3:])] = (f"S{n}", "sda")
# what the other pins of P1 are: nothing of the sensors' goes on them
OTHER = {1: "5 V in", 3: "USB", 5: "USB", 7: "5 V", 8: "Next button", 9: "USB D−", 11: "USB D+", 15: "GND (spare)", 17: "ADC ref", 18: "ADC ref",
         19: "the knob", 21: "the cell tap", 22: "GND (the cell tap's)", 24: "supply out (5 V, or the cells)", 29: "free", 34: "drum A", 35: "drum B"}
P1_GROUNDS = (15, 16, 22)
DANGER = {1, 7, 24}  # 5 V: never to a sensor
assert not set(use) & set(OTHER) and set(use) | set(OTHER) == set(range(1, 37))


# ---- the FPC-40 breakout, from the side that is soldered (Kevin, 2026-12-12) ----
# Read off the desk camera: the board lies by P1 with the side marked "FPC-40P 1.0MM" up, its two rows of
# holes towards the PocketBeagle and the rest of it hanging outward. On that side the row nearest the board's
# edge is printed 1 3 5 ... 39 and the inner row 2 4 6 ... 40, with 1 and 2 at the end that goes on P1.01 and
# P1.02. P1 has its odd pins in the outer row (the PocketBeagle's own print: 35 outside, 36 inside, at the
# UART connector's end), so the board's edge row sits on P1's even pins: the hole printed 1 is on P1.02, the
# hole printed 2 on P1.01. That is Kevin's "flipped pin numbers". Holes printed 37 to 40 hang past P1.36.
PRINTED = lambda pin: pin + 1 if pin % 2 else pin - 1   # the number printed, on that side, by the hole a P1 pin is in (and back again)
assert all(PRINTED(PRINTED(pin)) == pin for pin in range(1, 37))
assert sorted(PRINTED(pin) for pin in P1_GROUNDS) == [15, 16, 21] and PRINTED(21) == 22 and PRINTED(int(SUPPLY[3:])) == 13 and PRINTED(int(GROUND[3:])) == 15, \
    "the page's meter check names other holes"
assert PRINTED(2) in DANGER and use[PRINTED(1)][0] == "SCL" and PRINTED(23) in DANGER and use[PRINTED(25)][0] == "S9" and use[PRINTED(24)][0] == "S7", \
    "the page's warning about the 5 V holes names other neighbours"


def adapter():
    """The breakout as it lies by P1, the soldered side up: each hole with the number printed by it there, and its wire."""
    W, H, xr, pitch, ya, yb = 1000, 400, 925, 45, 150, 205
    out = [f'<svg viewBox="0 0 {W} {H}" role="img" aria-label="The FPC breakout from the side that is soldered: the number printed by each hole and the wire that goes in it">']
    out.append(f'<rect class="board" x="30" y="70" width="{W - 60}" height="{H - 90}" rx="10"/>')
    out.append(f'<text class="cap" x="{W / 2}" y="24" text-anchor="middle">↑ this edge towards the PocketBeagle: the two rows of holes go on P1 ↑</text>')
    out.append(f'<text class="cap" x="{W - 34}" y="56" text-anchor="end">the P1.01, P1.02 end (the USB socket\'s) →</text>')
    out.append(f'<text class="cap" x="34" y="56">← past P1.36 (the UART connector\'s end)</text>')
    for k in range(1, 41):
        x, upper = xr - ((k - 1) // 2) * pitch, k % 2 == 1
        y, ty = (ya, ya - 26) if upper else (yb, yb + 36)
        pin = PRINTED(k) if k <= 36 else None
        label, kind = use.get(pin, ("5 V" if pin in DANGER else None, "danger" if pin in DANGER else "off"))
        out.append(f'<circle class="hole {kind}" cx="{x}" cy="{y}" r="16"/><text class="pin {kind}" x="{x}" y="{y + 5}" text-anchor="middle">{k}</text>')
        if label: out.append(f'<text class="lab {"bad" if kind == "danger" else kind}" x="{x}" y="{ty}" text-anchor="middle">{label}</text>')
        elif pin is None and k == 39: out.append(f'<text class="cap" x="{x + pitch / 2}" y="{ya - 26}" text-anchor="middle">off the end</text>')
    # what makes this side this side: its print, and the wide pads along the far edge
    out.append(f'<text class="silk" x="{W / 2}" y="{H - 78}" text-anchor="middle">FPC-40P  1.0MM</text>')
    out.append("".join(f'<rect class="fpcpad" x="{190 + i * 15.5:.1f}" y="{H - 58}" width="9" height="30"/>' for i in range(40)))
    out.append("</svg>")
    return "\n".join(out)


def sensor():
    """One TMAG5273 from above, pin 1 at the top left, and where each pin goes."""
    W, H = 1000, 230
    out = [f'<svg viewBox="0 0 {W} {H}" role="img" aria-label="The sensor\'s six pins">']
    bx, by, bw, bh = 410, 50, 180, 150
    out.append(f'<rect class="chip" x="{bx}" y="{by}" width="{bw}" height="{bh}" rx="6"/><circle class="dot" cx="{bx + 14}" cy="{by + 12}" r="5"/>')
    out.append(f'<text class="cap" x="{bx + bw / 2}" y="{by - 14}" text-anchor="middle">TMAG5273 from above: the dot is pin 1</text>')
    left = [(1, "SCL", "scl", "the one shared clock: on to the next sensor"), (2, "GND", "gnd", "ground"), (3, "TEST", "gnd", "ground (TI's test pin)")]
    right = [(6, "SDA", "sda", "its own wire to the adapter"), (5, "INT", "gnd", "ground (not used)"), (4, "VCC", "pwr", "3V3")]
    for i, (n, name, kind, to) in enumerate(left):
        y = by + 28 + i * 47
        out.append(f'<rect class="leg" x="{bx - 26}" y="{y - 7}" width="26" height="14"/><text class="pin" x="{bx + 10}" y="{y + 5}">{n} {name}</text>')
        out.append(f'<path class="w {kind}" d="M{bx - 26},{y} H{bx - 70}"/><text class="lab {kind}" x="{bx - 76}" y="{y + 5}" text-anchor="end">{to}</text>')
    for i, (n, name, kind, to) in enumerate(right):
        y = by + 28 + i * 47
        out.append(f'<rect class="leg" x="{bx + bw}" y="{y - 7}" width="26" height="14"/><text class="pin" x="{bx + bw - 10}" y="{y + 5}" text-anchor="end">{name} {n}</text>')
        out.append(f'<path class="w {kind}" d="M{bx + bw + 26},{y} H{bx + bw + 70}"/><text class="lab {kind}" x="{bx + bw + 76}" y="{y + 5}">{to}</text>')
    out.append("</svg>")
    return "\n".join(out)


def bus():
    """All sixteen as they sit on the panel's back: the clock strung through them, a data wire each."""
    W, H = 1000, 380
    out = [f'<svg viewBox="0 0 {W} {H}" role="img" aria-label="The clock through all sixteen, a data wire from each">']
    xs = lambda x: 90 + (x + 75) * (820 / 150)      # the panel's millimetres to this drawing's
    row_y = {0: 105, 1: 275}
    pts = [(xs(x), row_y[0 if y > 0 else 1]) for x, y in PLACE]
    order = list(range(8)) + list(range(15, 7, -1))   # along the upper row, then back along the lower
    d = "M" + " L".join(f"{pts[i][0]:.0f},{pts[i][1] - 26:.0f}" if i < 8 else f"{pts[i][0]:.0f},{pts[i][1] + 26:.0f}" for i in order)
    d = f"M30,{row_y[0] - 26} L" + d[1:].replace(f" L{pts[15][0]:.0f},{pts[15][1] + 26:.0f}", f" L{W - 40},{row_y[0] - 26} L{W - 40},{row_y[1] + 26} L{pts[15][0]:.0f},{pts[15][1] + 26:.0f}")
    out.append(f'<path class="w scl thick" d="{d}"/>')
    out.append(f'<text class="lab scl" x="30" y="{row_y[0] - 34}">SCL from {SCL}: one wire, sensor to sensor, in any order</text>')
    for i, (x, y) in enumerate(pts):
        up = i < 8
        out.append(f'<rect class="chip" x="{x - 17}" y="{y - 14}" width="34" height="28" rx="4"/><text class="pin" x="{x}" y="{y + 5}" text-anchor="middle">{i + 1}</text>')
        out.append(f'<circle class="node scl" cx="{x}" cy="{y - 26 if up else y + 26}" r="4"/><path class="w scl" d="M{x},{y - 26 if up else y + 26} V{y - 14 if up else y + 14}"/>')
        yy = y + 14 if up else y - 14
        to = y + 52 if up else y - 52
        out.append(f'<path class="w sda" d="M{x + 8},{yy} V{to}"/><text class="lab sda" x="{x + 8}" y="{to + (16 if up else -6)}" text-anchor="middle">{SDA[i][0]}</text>')
    out.append(f'<text class="cap" x="{W / 2}" y="{H - 8}" text-anchor="middle">every sensor also: VCC to 3V3 ({SUPPLY}); GND, TEST and INT to ground ({GROUND})</text>')
    out.append(f'<text class="cap" x="{W / 2}" y="{(row_y[0] + row_y[1]) / 2 + 5}" text-anchor="middle">each blue wire is that sensor\'s own SDA, to the P1 pin named</text>')
    out.append("</svg>")
    return "\n".join(out)


def table():
    rows = "".join(f'<tr><td class="s">S{n}</td><td>{("upper" if i < 8 else "lower")} row, {["1st", "2nd", "3rd", "4th", "5th", "6th", "7th", "8th"][i % 8]} from the left</td>'
                   f'<td class="s">{PRINTED(int(pin[3:]))}</td><td>{pin}</td><td>{PLACE[i][0]:+.0f}, {PLACE[i][1]:+.0f}</td></tr>'
                   for i, (pin, n) in enumerate(SDA))
    fixed = "".join(f'<tr><td class="s">{name}</td><td>{what}</td><td class="s">{PRINTED(int(pin[3:]))}</td><td>{pin}</td><td></td></tr>'
                    for name, what, pin in (("SCL", "pin 1 of every sensor", SCL), ("3V3", "pin 4 of every sensor", SUPPLY), ("GND", "pins 2, 3 and 5 of every sensor", GROUND)))
    return f'<table><thead><tr><th></th><th>where on the panel</th><th>hole, as printed on the side you solder</th><th>which is P1 pin</th><th>mm from the middle</th></tr></thead><tbody>{fixed}{rows}</tbody></table>'


photo = HERE / "tmag-map.jpg"
picture = (f'<img alt="The back of the panel, the sixteen sensors ringed and numbered" src="data:image/jpeg;base64,{base64.b64encode(photo.read_bytes()).decode()}">'
           if photo.exists() else '<p class="note">(tmag-map.jpg is not beside tmag_wiring.py: no picture.)</p>')

print(f"""<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Sixteen TMAG5273 sensors to the PocketBeagle</title>
<style>
:root {{ --bg:#fbfaf7; --ink:#1c1e21; --muted:#6b7178; --line:#d7d3ca; --scl:#c98a00; --sda:#2563c9; --pwr:#d1382c; --gnd:#30343a; --bad:#b3261e; --card:#fff; }}
@media (prefers-color-scheme: dark) {{ :root {{ --bg:#15171a; --ink:#e8e6e1; --muted:#9aa0a6; --line:#3a3e44; --scl:#f0b429; --sda:#6ea8ff; --pwr:#ff6b5e; --gnd:#c9cdd3; --bad:#ff8a80; --card:#1d2024; }} }}
body {{ background:var(--bg); color:var(--ink); font:15px/1.5 system-ui, sans-serif; margin:0 auto; max-width:1040px; padding:20px; }}
h1 {{ font-size:22px; margin:0 0 4px; }} h2 {{ font-size:17px; margin:30px 0 8px; }}
p {{ margin:6px 0; }} .note {{ color:var(--muted); }}
.sum {{ display:flex; gap:10px; flex-wrap:wrap; margin:12px 0; }}
.sum div {{ background:var(--card); border:1px solid var(--line); border-radius:8px; padding:8px 12px; }}
.sum b {{ font-size:18px; }}
b.scl {{ color:var(--scl); }} b.sda {{ color:var(--sda); }} b.pwr {{ color:var(--pwr); }} b.gnd {{ color:var(--gnd); }}
img, svg {{ width:100%; height:auto; background:var(--card); border:1px solid var(--line); border-radius:10px; }}
svg text {{ font:13px system-ui, sans-serif; fill:var(--ink); }}
.board {{ fill:none; stroke:var(--line); stroke-width:2; }}
.hole {{ fill:var(--card); stroke:var(--line); stroke-width:2; }}
.hole.scl {{ fill:var(--scl); stroke:var(--scl); }} .hole.sda {{ fill:var(--sda); stroke:var(--sda); }} .hole.pwr {{ fill:var(--pwr); stroke:var(--pwr); }} .hole.gnd {{ fill:var(--gnd); stroke:var(--gnd); }}
.hole.danger {{ stroke:var(--bad); stroke-dasharray:4 3; }}
svg text.pin {{ font-weight:600; }} svg text.pin.scl, svg text.pin.sda, svg text.pin.pwr, svg text.pin.gnd {{ fill:var(--bg); }}
svg text.pin.off, svg text.pin.danger {{ fill:var(--muted); font-weight:400; }}
svg text.lab {{ font-weight:700; }} svg text.lab.scl {{ fill:var(--scl); }} svg text.lab.sda {{ fill:var(--sda); }} svg text.lab.pwr {{ fill:var(--pwr); }} svg text.lab.gnd {{ fill:var(--gnd); }} svg text.lab.bad {{ fill:var(--bad); }}
svg text.tiny {{ font-size:10.5px; }} svg text.dim, svg text.cap {{ fill:var(--muted); }} svg text.bad {{ fill:var(--bad); font-weight:600; }}
svg text.holeno {{ font-size:11px; fill:var(--muted); }}
.chip {{ fill:var(--card); stroke:var(--ink); stroke-width:2; }} .dot {{ fill:var(--ink); }} .leg {{ fill:var(--muted); }}
.w {{ fill:none; stroke-width:2.5; }} .w.thick {{ stroke-width:3.5; }} .w.scl {{ stroke:var(--scl); }} .w.sda {{ stroke:var(--sda); }} .w.pwr {{ stroke:var(--pwr); }} .w.gnd {{ stroke:var(--gnd); }}
.node.scl {{ fill:var(--scl); }}
table {{ border-collapse:collapse; width:100%; background:var(--card); border:1px solid var(--line); border-radius:8px; }}
th, td {{ text-align:left; padding:4px 10px; border-bottom:1px solid var(--line); }} th {{ color:var(--muted); font-weight:500; }}
td.s {{ font-weight:700; }}
svg text.silk {{ font:600 26px ui-monospace, monospace; fill:var(--muted); letter-spacing:2px; }} .fpcpad {{ fill:var(--line); }}
.warn {{ background:var(--card); border:1px solid var(--bad); border-left-width:5px; border-radius:8px; padding:8px 12px; }}
ol, ul {{ margin:6px 0; padding-left:22px; }} li {{ margin:3px 0; }}
code {{ background:var(--card); border:1px solid var(--line); border-radius:4px; padding:0 4px; }}
</style>
<h1>Sixteen TMAG5273 sensors to the PocketBeagle</h1>
<p class="note">One clock shared by all sixteen, a data line for each, to header P1 through an FPC-40 breakout board, drawn from the side you solder with the numbers printed there. Drawn from <code>tmag_pins.h</code> by <code>tmag_wiring.py</code>.</p>
<div class="sum">
<div><b class="scl">1</b> SCL: one wire strung through all sixteen</div>
<div><b class="sda">16</b> SDA: one wire from each sensor</div>
<div><b class="pwr">1</b> 3V3 to every sensor</div>
<div><b class="gnd">1</b> GND to every sensor (three pins each)</div>
</div>

<h2>1. Which sensor is which</h2>
<p>The back of the panel as the desk camera saw it, turned the way you sit: the panel's own green breakout at the left. 1 to 8 along the upper two boards, 9 to 16 along the lower two.</p>
<p class="note"><b>As soldered, the lines are not on the parts this picture rings</b> (found 2026-12-12 from a picture of the back and a recording of the probe, not by tracing a wire). Either the two rows are the other way round (the sensors Hubba calls 1 to 8 are the parts ringed 9 to 16, and 9 to 16 those ringed 1 to 8), or each row is numbered from its other end (1 to 8 are the parts ringed 8 down to 1, and 9 to 16 those ringed 16 down to 9). Which of the two is not yet known; <code>tmag_pins.h</code> says how to tell. The rest of this page is the guide as it was drawn.</p>
{picture}

<h2>2. Each sensor's six pins</h2>
{sensor()}
<ul>
<li><b>SCL (pin 1)</b> of every sensor joins the one clock wire. <b>SDA (pin 6)</b> gets a wire of its own.</li>
<li><b>GND (2), TEST (3) and INT (5)</b> all go to ground. TI asks for TEST grounded; INT is not used and the code masks it.</li>
<li><b>VCC (4)</b> to 3V3. Never 5 V: the part's limit is 3.6 V. A 100 nF capacitor from VCC to GND at each sensor, or at least one a board, if there are pads for it.</li>
<li>No pull-up resistors to begin with: the PocketBeagle's own (weak) pull-ups are switched on for the sixteen data lines, and the clock is driven both ways. If one sensor turns out flaky, 4.7 to 10 kΩ from its SDA to 3V3 is the fix.</li>
</ul>

<h2>3. The breakout on P1, from the side you solder</h2>
<p>The FPC-40 board seen from the side marked <b>FPC-40P 1.0MM</b>, its two rows of holes towards the PocketBeagle, the rest of the board hanging outward. The wires are soldered to the 1.0 mm strip of pads on this side: pad 1 is the hole printed 1, pad 2 the hole printed 2, and so on. On this side the printed numbers are P1's with each pair swapped over: 1 is P1.02, 2 is P1.01, 3 is P1.04, 4 is P1.03, and so on. <b>Every number in this drawing is the one printed on the side you are looking at.</b></p>
<p class="warn"><b>These are the underside's numbers.</b> With the PocketBeagle out, the side that shows is the other one (0.5MM, the white socket), and it prints 41 minus these beside the same holes: the hole printed 13 here is 28 there. Every other page names P1's holes by the side that shows, as "hole n" (since 2026-12-25).</p>
<p class="warn"><b>Which way it plugs on:</b> the wired 1.0MM side faces <b>away</b> from the PocketBeagle (towards the panel), and the side with the white connector, marked 0.5MM, lies against the PocketBeagle. Plugged on with the 1.0MM side against the PocketBeagle, every pad is on another pin and the sensors' supply wire is on P1.24, which is 5 V: that happened on 2026-12-12, for a few minutes, and the sensors that answer since came through it.</p>
{adapter()}
<ul>
<li><b>The row nearest the board's edge</b> (the odd numbers): {", ".join(f"{name} in {PRINTED(pin)}" for pin, (name, _) in sorted(use.items()) if pin % 2 == 0)}.</li>
<li><b>The inner row</b> (the even numbers): {", ".join(f"{name} in {PRINTED(pin)}" for pin, (name, _) in sorted(use.items()) if pin % 2 == 1)}.</li>
<li><b>Dashed red is 5 V</b>: the holes printed {", ".join(str(PRINTED(pin)) for pin in sorted(DANGER))}. Never a sensor's wire. The one printed 2 is right under SCL (1), and the one printed 23 has S9 (25) beside it and S7 (24) under it: no solder bridge there.</li>
<li>The empty holes are other things' pins, and nothing of the sensors' goes in them: {", ".join(f"{PRINTED(pin)} {what}" for pin, what in sorted(OTHER.items(), key=lambda o: PRINTED(o[0])) if pin not in DANGER)}. The holes printed 37 to 40 hang past the end of P1.</li>
</ul>
<p class="warn"><b>Check it with a meter before the first wire</b>, the header soldered on, the board plugged onto P1 and the PocketBeagle off: the holes printed <b>15, 16 and 21</b> all buzz to the PocketBeagle's ground (the shell of its USB socket), and <b>22 does not</b>. Then with power: the hole printed <b>13</b> reads 3.3 V against 15. If it comes out any other way the board is on P1 another way round than drawn here, and none of these numbers fit: tell me which of 15, 16, 21 and 22 is not ground and this page is redrawn.</p>

<h2>4. The whole of it</h2>
{bus()}

<h2>5. The list</h2>
{table()}

<h2>6. Before power, and as you go</h2>
<ol>
<li>With a meter, before the adapter goes on: 3V3 to GND is not a short; no SDA wire is joined to its neighbour.</li>
<li>Plug the adapter on. Hubba looks for the sensors by itself, ten times a second, and keeps a table of them. On the board: <code>watch -n 0.2 cat /run/hubba/tmag</code> shows all sixteen, each with the pad its wire is on, and its address and field or the reason it does not answer, so a joint can be checked the moment it is made. Under the table is a list of what changed and how long ago. (From the Mac: <code>ssh</code> to the board first.)</li>
<li>A sensor that does not answer, by what the table says of it. <b>"silent"</b>: its line is free but nothing acknowledges: its SDA wire, then its SCL joint, then VCC and the three grounds. <b>"goes low with the clock"</b>: its SDA wire is joined to SCL. <b>"held low"</b>: its SDA wire is on ground, or on a pin that pulls it down. <b>"stays high when held low"</b>: it is on 3V3 or 5 V. <b>"joined to S…"</b>: a bridge to that sensor's wire, most likely between two pads of the strip. <b>"acknowledges, but…"</b>: the sensor is there and clocked, and the data wire or its supply is marginal. One that answers but reads nonsense: TEST or INT left open. One whose "found" count climbs: a joint that comes and goes.</li>
<li>Wave a magnet over one: its three numbers should move, and its neighbours' less. <code>cat /tmp/hubba-status</code> has the fit's line: how many answer, and where it puts the magnet.</li>
</ol>
</html>""")
