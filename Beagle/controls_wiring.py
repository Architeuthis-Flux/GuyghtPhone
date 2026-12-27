#!/usr/bin/env python3
"""controls-wiring.html: where the drum, the four buttons, the trackball and the tilt sensor are soldered, and
how to see each joint work. Drawn from toy_pins.h (the trackball, A, B, the tilt sensor) and board/link.h (the
drum and main.cpp's three buttons), so a pin moved there is moved here.   python3 controls_wiring.py > controls-wiring.html
"""
import html, pathlib, re
import wiring

HERE = pathlib.Path(__file__).resolve().parent
toy = (HERE / "toy_pins.h").read_text()
link = (HERE / "board/link.h").read_text()

LINES = re.findall(r'\{"([^"]+)", "(P\d\.\d\d)", \d+, \d+, 0x[0-9A-F]+, (?:0x[0-9A-F]+|0), "([^"]+)"\}', toy)  # name, header pin, the part's pin
OWN = {int(n): pin for pin, n in re.findall(r'\{"(P[12]\.\d\d)",.*//\s*(\d+) ', link)}  # main.cpp's pin number -> header pin
SUPPLY, GROUND = re.search(r'SUPPLY\[\] = "(P\d\.\d\d)", GROUND\[\] = "(P\d\.\d\d)"', toy).groups()
SENSOR_SUPPLY, SENSOR_GROUND = wiring.SENSOR_SUPPLY, wiring.SENSOR_GROUND   # P1's 3V3 and ground, the sensors' (tmag_pins.h)
KEYS = dict(re.findall(r'KEY_(\w+)\[\] = "(\w+)"', toy))
assert len(LINES) == 10 and all(n in OWN for n in (14, 15, 16, 18)) and 17 not in OWN and len(KEYS) == 6, "toy_pins.h or link.h is not as this script reads them"


def pad(pin):
    """The number printed where a header pin is found, on the side of its breakout that shows with the PocketBeagle out
    (Kevin's photo of 2026-12-25, 13:55). P2's breakout, its 1.0MM side up: n is pin n. P1's shows its 0.5MM side, where
    the print runs the other way: 39 and 40 are P1.01 and P1.02, 5 and 6 are P1.35 and P1.36, 1 to 4 hang past the header.
    Its underside, marked 1.0MM, prints 41 minus this: tmag_wiring.py's numbers, and every page's "printed" before that
    day. The pages call this one "hole", never "printed": the two are other pins, and one of them is 5 V."""
    n = int(pin[3:])
    return n if pin.startswith("P2") else (40 - n if n % 2 else 42 - n)


def row(what, part_pin, pin, note=""):
    return (f"<tr><td class='s'>{html.escape(what)}</td><td>{html.escape(part_pin)}</td><td class='s'>{pin}</td>"
            f"<td>{f'P1 breakout, hole <b>{pad(pin)}</b>' if pin.startswith('P1') else f'P2 breakout, pad <b>{pad(pin)}</b>'}</td><td class='note'>{html.escape(note)}</td></tr>")


by_name = {name: (pin, part) for name, pin, part in LINES}
ball = "".join(row("trackball", part.split("'s ")[1], pin) for name, (pin, part) in by_name.items() if name.startswith("ball"))
ball += row("trackball", "VCC", SUPPLY, "3.3 V. Never 5 V: its outputs would be 5 V too") + row("trackball", "GND", GROUND)
buttons = (row("OK button", "one leg (the other to ground)", OWN[16], f"the desktop's {KEYS['OK']}; held: the on-screen keyboard. Hubba's menu: the knob pressed") +
           row("Next button", "one leg", OWN[18], f"the desktop's {KEYS['NEXT']} (Paint: the colours). Hubba's patterns: the next one") +
           row("A button", "one leg, through 1 k", by_name["A"][0], f"the desktop's {KEYS['A']}, down while it is held (Paint: undo. Bricks: the paddle left). Its rest level is taken as Hubba finds it at its start (toy_pins.h, REST_AS_FOUND): a switch on its normally-closed contact works too. Not to be held while Hubba starts") +
           row("B button", "one leg, through 1 k", by_name["B"][0], f"the desktop's {KEYS['B']}, down while it is held (Paint: redo. Bricks: the paddle right)") +
           row("every button", "its other leg", GROUND, "any ground will do"))
drum = (row("drum", "A (one outer leg)", OWN[14]) + row("drum", "B (the other outer leg)", OWN[15], "swap A and B if it turns the wrong way") +
        row("drum", "C (the middle leg)", wiring.DRUM_C, "Hubba holds this pin low: it is the drum's ground while Hubba runs (since 2026-12-24; before, the leg was on P1.16, a ground pin, and the new Hubba reads it there too)") +
        row("drum", "its own push: one leg, through 1 k (the other to ground)", by_name["drum push"][0], f"the desktop's {KEYS['DRUM']}, down while it is held: the A button to most apps, the marked item's tap to an app with a toolbar (desk/probe.py: drum_push)"))
tilt = (row("tilt sensor", "SCL", by_name["tilt clock"][0]) + row("tilt sensor", "SDA", by_name["tilt data"][0]) +
        row("tilt sensor", "VCC", SUPPLY, "3.3 V") + row("tilt sensor", "GND", GROUND, "AD0, INT and the rest: left open"))

# The two breakouts as they are under the PocketBeagle (Kevin's photos of 2026-12-18 and -19): the PocketBeagle sits
# processor side up on both, its USB-C end at the left. P2's breakout is the upper one: its 1.0MM side is up, the panel's
# wires are on its row of wide pads, pad n is P2's pin n, pad 1 at the USB-C end. P1's breakout is the lower one, the other
# way up: what shows is its 0.5MM side with the white socket, and the sensors' wires are soldered on the side underneath,
# the one marked 1.0MM (tmag_wiring.py draws that side, with that side's numbers). So P1 is drawn by where each pin is,
# counted from the USB-C end, with its hole's number beside it: the one printed on the side that shows (pad(), above).
# Four holes hang past the header's end on both: P2's 37 to 40, P1's 1 to 4.
def on_pin(pin):
    """What wiring.py has on a header pin, in its short words."""
    return wiring.used[pin][0] if pin in wiring.used else "× " + wiring.NEVER[pin] if pin in wiring.NEVER else wiring.LEAVE.get(pin, "GND")
mine = {pin for pin, _ in by_name.values()} | {OWN[n] for n in (14, 15, 16, 18)} | {SUPPLY, GROUND, "P2.15", wiring.DRUM_C}   # this page's pins
ours, ours1 = {pin for pin in mine if pin.startswith("P2")}, {pin for pin in mine if pin.startswith("P1")}   # on P2; on P1: the drum's A, B and C, and (since 2026-12-25) the ball's press
def wide(n):   # one of P2's breakout's wide pads
    if n > 36: return f"<div class='wp off'><b>{n}</b><span>past</span></div>"
    pin = f"P2.{n:02d}"
    return f"<div class='wp {'ours' if pin in ours else ''}'><b>{n}</b><span>{html.escape(on_pin(pin))}</span></div>"
def hole1(n):  # the hole of P1's breakout that is on P1's pin n (37 to 40: the holes past the header)
    if n > 36: return "<div class='pad off'><span>past P1</span></div>"
    pin = f"P1.{n:02d}"
    return f"<div class='pad {'ours' if pin in ours1 else ''}'><b>{pin}</b><span>{html.escape(on_pin(pin))}</span><i>hole {pad(pin)}</i></div>"
strip = "".join(wide(n) for n in range(1, 41))
strip1 = "".join(hole1(n) for n in range(2, 41, 2)) + "".join(hole1(n) for n in range(1, 41, 2))  # the row by the PocketBeagle (P1's even pins), then the outer row
assert all(pin.startswith("P2") for pin in ours) and len(ours) == 14 and all(pin.startswith("P1") for pin in ours1) and len(ours1) == 4, \
    "a line has changed header, or two share a pin: the two strips ring the wrong pads"
# The photo of 2026-12-25: the USB cable's black wire (P1.15) is in the hole printed 25, its white (P1.09) in 31, its green
# (P1.11) in 29, its red (P1.05) in 35; the drum's middle leg (P1.29 then; P1.08, hole 34, since 2026-12-25) in 11; the holes printed 1 and 2 are bare, past the header.
assert [pad(f"P1.{n:02d}") for n in (1, 2, 5, 9, 11, 14, 15, 16, 29, 35, 36)] == [39, 40, 35, 31, 29, 28, 25, 26, 11, 5, 6] and pad("P2.14") == 14, \
    "the breakouts' numbers are not the ones printed on the side that shows"

if __name__ == "__main__":
    print(f"""<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>The toy's controls: where each wire goes</title>
<style>
:root {{ --bg:#fafaf7; --ink:#1c1c1a; --muted:#6b6b66; --card:#fff; --line:#d8d8d0; --ours:#1e7bd8; --bad:#c7372f; }}
@media (prefers-color-scheme: dark) {{ :root {{ --bg:#161614; --ink:#ecece6; --muted:#9a9a92; --card:#201f1d; --line:#3a3936; --ours:#5aa6f0; --bad:#ff6b61; }} }}
body {{ font:15px/1.45 system-ui, sans-serif; background:var(--bg); color:var(--ink); max-width:900px; margin:24px auto; padding:0 16px; }}
a {{ color:var(--ours); }} h1 {{ font-size:24px; margin:0 0 4px; }} h2 {{ font-size:18px; margin:26px 0 6px; }} p {{ margin:6px 0; }} .note {{ color:var(--muted); }}
table {{ border-collapse:collapse; width:100%; background:var(--card); border:1px solid var(--line); }}
th, td {{ text-align:left; padding:4px 10px; border-bottom:1px solid var(--line); vertical-align:top; }} th {{ color:var(--muted); font-weight:500; }} td.s {{ font-weight:700; white-space:nowrap; }}
.warn {{ background:var(--card); border:1px solid var(--bad); border-left-width:5px; border-radius:8px; padding:8px 12px; margin:10px 0; }}
.strip {{ display:grid; grid-template-columns:repeat(20, 1fr); gap:3px; margin:8px 0; }}
.wide {{ display:grid; grid-template-columns:repeat(40, 1fr); gap:2px; margin:8px 0; }}
.wp {{ background:var(--card); border:1px solid var(--line); border-radius:4px; padding:3px 0; text-align:center; min-height:86px; }} .wp b {{ display:block; font-size:11px; }}
.wp span {{ writing-mode:vertical-rl; font-size:10.5px; color:var(--muted); margin-top:3px; }} .wp.ours {{ border-color:var(--ours); border-width:2px; }} .wp.ours span {{ color:var(--ours); font-weight:600; }} .wp.off {{ opacity:0.45; }}
.pad b {{ font-size:11.5px; }}
.pb {{ text-align:center; font-size:12px; color:var(--muted); border:1px dashed var(--line); border-radius:5px; padding:5px; }}
.pad i {{ display:block; font-style:normal; font-size:9.5px; color:var(--muted); }} .pad.off {{ opacity:0.45; }}
.pad {{ background:var(--card); border:1px solid var(--line); border-radius:5px; padding:3px 2px; text-align:center; min-height:40px; }}
.pad b {{ display:block; }} .pad span {{ font-size:10.5px; color:var(--muted); }} .pad.ours {{ border-color:var(--ours); border-width:2px; }} .pad.ours span {{ color:var(--ours); font-weight:600; }}
code {{ background:var(--card); border:1px solid var(--line); border-radius:4px; padding:0 4px; }} ol, ul {{ margin:6px 0; padding-left:22px; }} li {{ margin:3px 0; }}
</style>
<h1>The toy's controls: where each wire goes</h1>
<p class="note">A drum, four buttons, a trackball and a tilt sensor, on the two FPC breakouts already plugged onto the PocketBeagle. Drawn from <code>toy_pins.h</code> and <code>board/link.h</code> by <code>controls_wiring.py</code>.</p>
<div class="warn"><b>None of this has met a real part.</b> The pins were read on the board with nothing on them (each reads high, as it should), and the code was tried against controls made of software. Solder one thing, look at it on the panel (below), then the next.</div>
<div class="warn"><b>3.3 V only.</b> Every part's supply is 3V3 ({SUPPLY}), never 5 V: a part on 5 V drives 5 V into the board's pins.</div>
<div class="warn"><b>1 k&#937; in series on five wires:</b> the ball's RHT ({by_name["ball right"][0]}) and BTN ({by_name["ball push"][0]}), A ({by_name["A"][0]}), B ({by_name["B"][0]}) and the drum's own push ({by_name["drum push"][0]}). Until Hubba starts, and whenever it is stopped, the board itself drives those pins (they are its SPI bus and a PWM); the resistor makes that harmless. Nothing goes on P2.31 (pad 31): the board drives it high then. <b>As rewired on 2026-12-25:</b> A on pad {pad(by_name["A"][0])}, B on pad {pad(by_name["B"][0])} and the drum's own push on pad {pad(by_name["drum push"][0])}, each seen to move its line; the ball's press on P1's hole {pad(by_name["ball push"][0])} and the drum's middle leg on P1's hole {pad(wiring.DRUM_C)}, by Kevin's word. No button is fitted on OK, Back or Next: Next has pad {pad(OWN[18])}, with nothing on it, and Back has no pin since 2026-12-26 (pad {pad(wiring.CLICK_SOFT)}, which it had, is the soft clicker's: an output to a transistor's base, never a button).</div>

<h2>1. Seeing a joint work</h2>
<p>On the panel: <b>Diagnostics</b>, the <b>Ctrl</b> page. Every control is there with what it reads now and how often it has moved since Hubba started: turn, press or roll the thing you just soldered and watch its number go up. Nothing else on the panel has to work for that.</p>
<p>From the Mac: <code>ssh</code> to the board, then <code>watch -n 0.3 cat /run/hubba/controls</code>.</p>
<p class="note">A control that is not wired reads as one nobody touches, so the rest keeps working while you go.</p>

<h2>2. The two breakouts' pads</h2>
<p>The PocketBeagle sits processor side up on the two breakouts (the photos of 2026-12-18 and -19). With its USB-C end at your left, <b>P2's breakout is the upper one and P1's the lower one</b>. Pins 1 and 2 of both are at the USB-C end; what is past 36 hangs past the headers at the other end. Ringed blue are this page's; the rest are named for what is on them already.</p>
<p><b>P2's breakout</b> shows its 1.0MM side, and the panel's wires are on its row of wide pads. <b>Pad n is P2's pin n</b>, pad 1 at the USB-C end (the board prints 20 and 30 by those pads). <b>Check it with a meter first:</b> pad {int(SUPPLY[3:])} must read 3.3 V against pad {int(GROUND[3:])}. On it already: the panel's signals, the cells (14), the clicker (30), the panel's switch (33). 31 is free, and nothing of this page goes on it.</p>
<div class="wide">{strip}</div>
<div class="pb">&larr; USB-C end &nbsp;·&nbsp; the PocketBeagle, processor side up, is here, over both breakouts' holes &nbsp;·&nbsp; JTAG pads end &rarr;</div>
<div class="strip">{strip1}</div>
<p><b>P1's breakout</b> lies the other way up: what shows is its 0.5MM side and the white socket. <b>"Hole n" above is the number printed beside the hole on that side, the one you see</b> (since 2026-12-25): 39 and 40 are at the USB-C end, and 1 to 4 hang past the header. Its underside, marked 1.0MM, where the sensors' wires are soldered, prints other numbers (41 minus these): those are <a href="tmag-wiring.html">tmag-wiring.html</a>'s, and what every page called "printed" before that day. Each hole is drawn where its pin is, seen from above: the upper row is the one by the PocketBeagle (P1's even pins), the lower the outer one (its odd pins). <b>Check it with a meter first:</b> hole {pad(SENSOR_SUPPLY)} ({SENSOR_SUPPLY}) must read 3.3 V against hole {pad(SENSOR_GROUND)} ({SENSOR_GROUND}).</p>
<p class="note">× is never a signal's place. On P1, P1.01, P1.07 and P1.24 (holes {pad('P1.01')}, {pad('P1.07')} and {pad('P1.24')}) are 5 V or the board's supply out: nothing of a 3.3 V part goes there, and the holes beside them want a look for solder bridges.</p>

<h2>3. The trackball</h2>
<table><thead><tr><th></th><th>its pin</th><th>header pin</th><th>solder to</th><th></th></tr></thead><tbody>{ball}</tbody></table>
<p>WHT, GRN, RED and BLU are its four lights. They get no pin of the board: each is bridged to one of the ball's own four outputs, at the trackball (<a href="power-guide.html#lights">power-guide.html, section 7</a>), and blinks as the ball rolls that way. One bridge first, then see its line still count on the Ctrl page.</p>
<p>It moves the pointer and its press is a click, so it drags. If it goes the wrong way round, do not resolder: <code>desk/set ball_turn 1</code> (or 2, 3) turns it a quarter turn at a time, and <code>desk/set ball_speed 2</code> makes it faster (0.5: slower).</p>
<p class="note">It reads its rollers with Hall switches: the probe's magnet held near it rolls it, and its own little magnets should stay a few centimetres from the panel's sensor rows.</p>

<h2>4. The four buttons</h2>
<table><thead><tr><th></th><th>its pin</th><th>header pin</th><th>solder to</th><th>what it does</th></tr></thead><tbody>{buttons}</tbody></table>
<p class="note">Each is a switch to ground; the pins have their own pull-ups, so no resistors. While Hubba's own patterns have the panel, OK and Next work its on-panel menu as they always did, and A or B brings the desktop back. <b>Back has no pin since 2026-12-26:</b> no such button was ever fitted (nor are OK and Next on this unit), and its pin, P2.19, is the second, softer clicker's (<a href='power-guide.html'>power-guide.html</a>). Out of an app: the Light skin's arrow, or A and B held.</p>

<h2>5. The drum</h2>
<table><thead><tr><th></th><th>its pin</th><th>header pin</th><th>solder to</th><th></th></tr></thead><tbody>{drum}</tbody></table>
<p>On the desktop it is the wheel: lists page, Paint's brush grows and shrinks, Diagnostics changes page. In Hubba's own menu it is the knob. It is a part whose three legs have no common one (a Panasonic EVQVYA001): two of them are joined at every detent, B to C, A to C, A to B, and Hubba counts a click a detent (<code>toy.h</code>; C is held low by its own pin, so B to C and A to C pull a line low; A to B pulls neither, so Hubba pulls A's line low for a moment to see whether B's follows). Hubba's setting "encoder steps" is not the drum's any more. Diagnostics, Ctrl shows the pair that is joined.</p>
<p class="note">These three are on the <b>P1</b> breakout: its hole numbers are the ones printed on the side that shows (section 2).</p>

<h2>6. The tilt sensor</h2>
<table><thead><tr><th></th><th>its pin</th><th>header pin</th><th>solder to</th><th></th></tr></thead><tbody>{tilt}</tbody></table>
<p>An MPU-6050 module (or an MPU-9250, or an LSM6DSV on a board): Hubba asks which it is. The Ctrl page then says its name and which way is down; with none it says "no chip answers" and looks again every second.</p>
<p>Stick it flat on the panel's back. Then hold the panel upright: "down" on the Ctrl page should read about <code>+0.0 +1.0 +0.0</code>. If it does not, <code>desk/set tilt_turn N</code> with N from 4 to 7 (the chip turned by quarter turns on the back; 0 to 3 if its top faces the front) until it does. Shaking is counted whichever way it lies.</p>
</html>""")
