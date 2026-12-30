#!/usr/bin/env python3
"""wiring-guide.html: every wire on the PocketBeagle's two breakouts in ONE drawing, as they lie on the bench. Each pin
says what it carries; each part says the pin of every one of its legs. Drawn from the tables the other pages are drawn
from (through wiring.py and controls_wiring.py), so a pin moved there is moved here.
   python3 wiring_guide.py > wiring-guide.html
The geometry is controls_wiring.py's (its section 2, as put right on 2026-12-19 from Kevin's photos) and wiring.py's
(from either face P2's even pins and P1's odd ones are the outer rows): both breakouts as two rows of holes, each hole
where its pin is seen from above, and above P2's its one row of forty wide pads, where the panel's ribbon is.
"""
import html, re, textwrap
import wiring as w, controls_wiring as c

# What a check of every pin said, at CHECKED by Kevin's clock (the board's own runs days behind). The check: every signal
# line read for six seconds as it is (python gpiod, nothing driven), the start's test of the five DATA pins, Hubba's
# table of the controls, the sensors' file, and five minutes of the controls' lines recorded. Every pin in use gets one
# of four words (the assert under them): to FIX, to TRY, SEEN working, or BLIND. After a new check, enter what it said.
CHECKED = "2026-12-25, with what 2026-12-26 changed"
A_PIN, B_PIN, BALL_PUSH, BALL_RIGHT, DRUM_PUSH = (c.by_name[name][0] for name in ("A", "B", "ball push", "ball right", "drum push"))
FIX = [  # red: it reads wrong. (the pins to ring, the part's card to flag, the note)
    ((BALL_RIGHT,), None,
     f"Ball right (pad {c.pad(BALL_RIGHT)}) flickers where the ball comes to rest in some places: 238,847 changes in 20 s at 19:06, readings a millisecond "
     f"apart unlike each other. Hubba leaves a flickering line's steps out since 19:39 (toy.h), so the pointer no longer creeps; the line is as it was. A scope "
     f"on that pad while it flickers: a level near half way, 1 to 2 V, is something loading that wire."),
]
TRY = [  # amber: no pin can see it; what Kevin does at the bench tells
    ((*(w.PIN[n] for _, _, n in w.SIGNALS.values()), w.POWER), None,
     "The panel's fourteen lines and its power switch (hole 33; since 2026-12-26 a P-MOSFET with a slow gate in the panel's + lead, mosfet-switch.html: the relay's "
     "contact pulled the cells to 2.4 V as it closed and restarted the board; the MOSFET takes 30 ms, 4.02 V to 3.92 V on the scope). Every one of these pins drives: the thirteen that move seen moving, CTRL low "
     "and the switch high as they should be, and the start's test found none of the five DATA pins held or shorted (the other nine have no "
     "such test). A pin cannot see whether its wire arrives at the panel: the picture does. The whole picture, no bars, no dark band: all fifteen are good."),
    ((c.OWN[14], c.OWN[15], w.DRUM_C), "drum",
     f"The drum (holes {c.pad(c.OWN[14])} and {c.pad(c.OWN[15])}, its middle leg on hole {c.pad(w.DRUM_C)}). Until this evening's build Hubba held hole 11 low for the "
     f"middle leg while the leg was on hole {c.pad(w.DRUM_C)}, then Next's, an input: the drum had no ground, and three clicks each way at 20:07 moved no line. "
     f"Hole {c.pad(w.DRUM_C)} is held low now. Turn it: Diagnostics, Ctrl counts a click a detent."),
    ((BALL_PUSH,), None,
     f"The ball's press (P1's hole {c.pad(BALL_PUSH)}, by your word of 20:49). Until this evening Hubba held that pin low as the drum's middle leg, which is why "
     f"a press, a switch to ground, showed on no line at 20:07. Hubba reads it there now. Press it: Diagnostics, Ctrl counts the presses."),
    ((w.CLICK, w.CLICK_SOFT), None,
     f"The two clickers (pads {c.pad(w.CLICK)} and {c.pad(w.CLICK_SOFT)}). The first has clicked on its transistor board since 12-16. The second, softer one is new on 2026-12-26, on "
     f"what was Back's pad: build its board as the first's, power-guide.html section 4 (the pad, IN, through 680 ohms to a BC337's base, 10 k from IN to ground, the coil from cells + to the "
     f"collector with a 1N4148 across it, and more ohms in the coil's lead for the softness: 4.7 still pulls in on cells down to 3.0 V, 10 is softer and stops under about 3.45 V). Never a coil on a pad itself: 25 ohms want 120 mA, and on 12-16 "
     f"the first one's coil on pad {c.pad(w.CLICK)} held that pin low. Hubba drives pad {c.pad(w.CLICK_SOFT)} from the build of 2026-12-26: before that build a base on it reads as Back "
     f"held. Which clicks each relay plays: Settings, Clicks. Your ear says whether they do. Each relay is also wired to an LED nood, blue on the soft one and pink on the "
     f"first, that flashes when it clicks (Kevin, 2026-12-29); whether across the coil or on the contacts is not on any drawing yet."),
    ((), "bank",
     "Power, as it is on 2026-12-26 (the card at the bottom left). The board runs from the cells themselves: cells + on pad 14, the board's battery pin "
     "(it comes on at 3.2 V and lets go at 2.9 V). A small slide switch is in that lead (Kevin, 2026-12-27: \"a battery cutoff switch to the beagle\"; his photo has "
     "it beside the two blue relays): off, the cells are off the board, which is the one way to take the power from a board that answers nothing, a cable out of the "
     "socket first. Drawn here by his word and the photo: the wire was not traced, and whether it is in the + or the - is not known. The bank's 5 V out has NO wire to the board: on P1.07 or the USB-C socket it would feed the board's own charger "
     "from the cell it is made from, and on P1.01 it would only run the board through the bank's step-up. The panel's + is the cells' through the MOSFET switch, "
     "the two clickers' coils are on the cells, the panel's - goes straight back to them. One button, to pad 12 and ground: with the board running a press sleeps and "
     "wakes the panel and a hold of two seconds powers it off; off, a hold of a bit over half a second starts it; eight seconds is the power chip's own cut, for a "
     "board that is stuck. A power-off is a real one only with first-run/pmic-off on the card (without it the board halts with its P light lit and the button does "
     "nothing). A plug does not start the board: the cells hold its supply up. The one socket on the case: data on P1.09 and P1.11, and its 5 V (the red) on P1.05, "
     "which is how the port knows a computer is there; in on 12-26, and the board answers there at 192.168.6.2. The red also goes to the bank's charge cable and "
     "stays OFF P1.07. The cell tap is in: two equal resistors from cells + to ground, their middle on P1.21. Not said since 12-25: whether the button still goes "
     "to the bank's key as well, and the charge lead's resistors (usb-guide.html). Still to try: a full charge and run-down in the case, and the wand on Calibrate's "
     "crosses with the bank charging beside the sensors."),
]
FOUND = [(*note, kind) for kind, notes in (("fix", FIX), ("try", TRY)) for note in notes]   # numbered from 1 on the page, in this order
SEEN = {w.SENSOR_CLOCK, w.PIN[26], w.PIN[27]} | {pin for pin, _ in w.SENSORS} | {pin for name, (pin, _) in c.by_name.items() if name not in ("ball push", "ball right")}   # the sensors, the ball's other three, A, B, the drum's press, the tilt's two
SEEN_NOTE = ("Seen working: all sixteen Hall sensors and their clock, every reading answered. The ball's up, down and left lines, each stepping in its own "
             "roll (the map is udlr: each line is the way it is named). The motion sensor's SCL and SDA: the chip answers, 0.97 g lying still. "
             f"A on pad {c.pad(A_PIN)}, B on pad {c.pad(B_PIN)} and the drum's own press on pad {c.pad(DRUM_PUSH)}: each press at 20:07 moved its own line and no other "
             "(Hubba's table had them as B, the ball's press and A until the remap of that evening). "
             f"On 2026-12-26, the knob and the cell tap (P1's holes {c.pad(w.PIN[26])} and {c.pad(w.PIN[27])}): the knob's reading sets the brightness, and the tap reads the cells "
             "within 20 mV of Kevin's meter, on battery and on charge (battery_times=2.05).")
BLIND = {pin for pin, (_, its, _) in w.used.items() if its in ("pwr", "gnd")} | {c.OWN[16], c.OWN[18]}
BLIND_NOTE = ("No mark: nothing on the board can read it. The 3V3, ground and cell pins carry no signal: what hangs on them working is their "
              "proof. OK, Back and Next are not fitted on this unit (Kevin, 2026-12-20, and again 2026-12-25: \"there's no ok, back, next\"): A, B, the "
              f"drum and the ball reach everything. OK and Next have pads {c.pad(c.OWN[16])} and {c.pad(c.OWN[18])}: nothing is on them. Back has no pin since 2026-12-26: "
              f"pad {c.pad(w.CLICK_SOFT)}, which it had, is the soft clicker's.")
RINGED = {pin for pins, _, _, _ in FOUND for pin in pins}
assert SEEN.isdisjoint(RINGED) and BLIND.isdisjoint(SEEN | RINGED) and SEEN | RINGED | BLIND == set(w.used), "a pin in use has no word from the check, or two"

# ---- whose each pin is (the colour), and what it is called ----
part = {w.PIN[n]: "panel" for _, _, n in w.SIGNALS.values()}
part |= {pin: "ball" if name.startswith("ball") else "tilt" if name.startswith("tilt") else "btn" for name, (pin, _) in c.by_name.items()}
part |= {c.OWN[16]: "btn", c.OWN[18]: "btn", c.OWN[14]: "drum", c.OWN[15]: "drum", w.DRUM_C: "drum", w.SENSOR_CLOCK: "sens"}
part |= {pin: "sens" for pin, _ in w.SENSORS}
part |= {pin: "pwr" for pin in (w.POWER, w.CLICK, w.CLICK_SOFT, w.PIN[26], w.PIN[27])}   # the switch, the two clickers and the analog pair: the power card's
GUARDED = {pin for pin, text in c.by_name.values() if "1 k" in text}   # a 1 k resistor in the wire
TAIL = {w.PIN[n]: tail for tail, (_, _, n) in w.SIGNALS.items()} | {pin: tail for tail, pin in w.PANEL_GROUNDS.items()}
leg = lambda text: text.split("'s ")[1].replace(" through 1 k", " · 1 k")   # "the trackball's RHT through 1 k" -> "RHT · 1 k"
BALL = {pin: "ball " + leg(text).split()[0] for name, (pin, text) in c.by_name.items() if name.startswith("ball")}

# The header's own USB pins (the schematic's sheets 14 and 16): the board's SECOND port. Since 2026-12-19 17:46 the boot
# file's overlay hubba-usb-header.dtbo makes it a device port (full speed); the USB-C socket's is one too (2026-12-20:
# two gadgets). On 2026-12-26 a computer found the board on this one at 192.168.6.2, and on the USB-C socket at 192.168.9.2.
# No signal of Hubba's is on them, so wiring.py has them as "never": named here for where a cable's wires go.
USB = {"P1.03": "USB DRV", "P1.05": "USB VBUS", "P1.07": "5V USB-C", "P1.09": "USB D-", "P1.11": "USB D+"}

# The power bank Kevin means to run it from (his photos of 2026-12-19, 20:26): the board MX-B5-SW6201-V1.2 on a 3.7 V
# 10 Ah cell, two USB-A sockets, a USB-C, a key, a 188 display. Nothing is soldered. As Kevin decided on 2026-12-20: the
# board on its 5 V, the panel and the two 3 V relays still on the cell, one socket on the case (the header cable's, which
# charges the bank too), one button for the bank's key and the board's own power button. The figures are its
# chip's (SW6201, iSmartWare DS054 v1.1): 5.1 V out, 3 A at the most, 0.1 V more over 2 A; off 32 s after the load is
# under 60 mA; a short press of the key wakes it, a double press ends it; the USB-C charges at 3 A and prefers to be
# the supply (Try.SRC). The board's side is the schematic's sheet 5: P1.01 has an ideal diode of its own, which lets
# go over 5.5 V, and the board's own charger is fed from the USB's 5 V alone, so it is idle on this input.
# AS IT IS SINCE 2026-12-26: the board on the cells themselves (P2.14), no wire from the bank's 5 V to the board, the
# panel's relay gone for a P-MOSFET (mosfet-switch.html), a second clicker on P2.19, the button on P2.12.
BANK = {"P1.01": "5V IN", "P2.12": "PWR BTN"}

def kind(pin):
    """The CSS class of a pin: its part's, else the header's own word for it (pwr, gnd, never, leave)."""
    return part.get(pin) or ("bank" if pin in BANK else "usb" if pin in USB else w.used[pin][1] if pin in w.used else "gnd" if pin in w.GROUND else "never" if pin in w.NEVER else "leave")

def short(pin):
    """A pin's few letters: wiring.py's, but the ball's lines by the names printed on the trackball (which way each
    really is, is what Ball set-up finds out), and the panel's row address A and B told from the A and B buttons."""
    name = c.on_pin(pin)
    return BANK.get(pin) or USB.get(pin) or BALL.get(pin) or ("addr " + name if len(name) == 1 else name)

def where(pin):
    """Where a card's line ends: a header pin as it is found on its breakout, or (the power bank's) a few words."""
    return pin if pin[:2] not in ("P1", "P2") else f"pad {c.pad(pin)}" if pin.startswith("P2") else f"{pin} · hole {c.pad(pin)}"

CARDS = {  # each part: its title, then (its leg, the header pin)
    "panel": ("The panel's ribbon (FPC-26 tails)", [(f"tail {t:>2} {w.wire_name(t):<10} {(w.SIGNALS[t][0] if t in w.SIGNALS else 'GND'):<5}", pin) for pin, t in sorted(TAIL.items(), key=lambda x: x[1])]),
    "ball": ("The trackball", [(leg(text), pin) for name, (pin, text) in c.by_name.items() if name.startswith("ball")] + [("VCC, 3.3 V only", c.SUPPLY), ("GND", c.GROUND)]),
    "btn": ("The buttons (OK, Next: not fitted)", [("OK", c.OWN[16]), ("A · 1 k", c.by_name["A"][0]), ("B · 1 k", c.by_name["B"][0]), ("Next", c.OWN[18])]),
    "tilt": ("The motion sensor", [(leg(text), pin) for name, (pin, text) in c.by_name.items() if name.startswith("tilt")] + [("VCC, 3.3 V", c.SUPPLY), ("GND", c.GROUND)]),
    "pwr": ("Power, the switch, the clickers, the analog pair", [("cells +", "P2.14"), ("cells −", "P2.15"), ("panel's switch: MOSFET driver IN", w.POWER), ("clicker: relay driver IN", w.CLICK),
                                                       ("soft clicker: relay driver IN", w.CLICK_SOFT),
                                                       ("knob's wiper", w.PIN[26]), ("cell tap", w.PIN[27]), ("tap's resistor to GND", "P1.22")]),
    "sens": ("The sixteen Hall sensors", [("SCL", w.SENSOR_CLOCK)] + [(f"S{n}", pin) for pin, n in sorted(w.SENSORS, key=lambda s: int(s[1]))]
             + [("3V3", w.SENSOR_SUPPLY), ("GND", w.SENSOR_GROUND)]),
    "drum": ("The drum", [("A, an outer leg", c.OWN[14]), ("B, other outer leg", c.OWN[15]), ("C, the middle leg", w.DRUM_C), ("its own push · 1 k", c.by_name["drum push"][0])]),
}
CARDS["usb"] = ("The USB cable on the header: the one socket on the case", [("D- (white)", "P1.09"), ("D+ (green)", "P1.11"), ("GND (black)", "P1.15"),
                ("5 V (red): tells the port a cable is in", "P1.05"), ("nothing: the red comes OFF here (to the bank only)", "P1.07")])
CARDS["bank"] = ("The power, as on 2026-12-26 (the bank: SW6201, 10 Ah)", [
    ("cells + (B+, behind the 5 A fuse)", "P2.14"), ("cells −", "P2.15"),
    ("a cutoff switch (12-27, by his word)", "in the cells' lead to pad 14"),
    ("the bank's 5 V out (a USB-A's VBUS)", "NO wire to the board"),
    ("panel +", "cells +, through the MOSFET switch"),
    ("panel -", "cells −, straight: not through a header pin"),
    ("both clickers' coils", "cells +, each by its own transistor"),
    ("the cell tap: two equal resistors", "cells + to GND, their middle to P1.21"),
    ("the power button on the case: one leg", "GND"),
    ("its other leg", "P2.12"),
    ("...and to the bank's key as well?", "not said since 12-25"),
    ("charge in, by a cut A-to-C cable", "its red to the case cable's red, black GND"),
    ("the case's USB-C socket: CC1 and CC2", "5.1 k each to GND, for a C-to-C cable"),
    ("that cable's CC wire (usb-guide.html)", "12 k to its red: in, 12-25")])
NOTES = {"usb": "A computer finds the board here: 192.168.6.2 (the USB-C socket's: 192.168.9.2)",
         "bank": "The board is not on the bank's 5 V. Its outputs close 32 s after a light load",
         "ball": "lights: bridged at the ball", "btn": "each one's other leg: any ground", "drum": "its push's other leg: any ground",
         "sens": "S1 to S16: each one's data line. SCL, 3V3 and GND go to all sixteen"}
assert set(w.used) == {pin for key, (_, rows) in CARDS.items() if key not in ("usb", "bank") for _, pin in rows}, "a pin in use is on no part's card, or a card names a pin nothing is on"

# ---- the drawing ----
W, CH = 1800, 7.4                      # the page's width (its height is what the cards at its foot need); a character's width in the 12 px monospace
PX0, PP, WY, LABEL = 100, 40, 432, 76  # P2's wide pads: the strip's left edge, their pitch, their top, the room for a name above
HP = 80                                # a pair of pins, 1 and 2 at the left: both headers have the same pitch and the same end
ROWS = {"P2": (WY + 52, WY + 118), "P1": (WY + 246, WY + 312)}   # each header's two rows of holes: (its even pins, its odd pins)
esc = html.escape
badges = {}                            # pin -> its notes: (the note's number, "fix" or "try")
for k, (pins, _, _, its) in enumerate(FOUND, 1):   # (not `kind`: at the module's own level that would take the function's name)
    for pin in pins: badges.setdefault(pin, []).append((k, its))
ring = lambda pin: " " + badges[pin][0][1] if pin in badges else ""   # the class of a pin's ring: its first note's
drawn = {}                             # pin -> (the pair it is drawn in, counted from the USB-C end; whether in the upper row)

def dot(x, y, word, kind):
    """One of the check's dots: a note's number on red (to fix) or amber (to try), or a tick on green (seen working)."""
    return [f'<circle class="flag {kind}" cx="{x}" cy="{y}" r="9"/>', f'<text class="flagn {kind}" x="{x}" y="{y + 4}" text-anchor="middle">{word}</text>']

def badge(pin, x, y):
    """The check's word on a pin: a dot for each note on it (two at the most), or the tick, right and left of the pin's own number, clear of its name."""
    return dot(x + 28, y, "✓", "seen") if pin in SEEN else [mark for i, (k, kind) in enumerate(badges.get(pin, [])) for mark in dot(x + (28, -28)[i], y, k, kind)]

def card(x, y, wd, key, cols=1):
    title, rows = CARDS[key]
    per = -(-len(rows) // cols)
    out = [f'<rect class="card {key}" x="{x}" y="{y}" width="{wd}" height="{38 + per * 18 + (18 if key in NOTES else 0)}" rx="6"/>',
           f'<text class="title {key}" x="{x + 12}" y="{y + 20}">{esc(title)}</text>']
    out += [mark for k, (_, flagged, _, its) in enumerate(FOUND, 1) if flagged == key for mark in dot(x + wd - 16, y + 16, k, its)]
    for i, (name, pin) in enumerate(rows):
        cx, cy = x + 12 + (i // per) * (wd - 16) / cols, y + 44 + (i % per) * 18
        if key == "panel":  # the wire's own colour
            out.append(f'<rect class="swatch" style="fill:{w.INK[w.RIBBON[TAIL[pin]]]}" x="{cx}" y="{cy - 9}" width="14" height="9" rx="2"/>')
            cx += 22
        assert cx + (len(name) + 3 + len(where(pin))) * CH <= x + (i // per + 1) * (wd - 16) / cols + 12, f"the card's line for {pin} is too long for its column"
        out.append(f'<text class="row" x="{cx}" y="{cy}">{esc(name)} <tspan class="to {key}">→ {esc(where(pin))}</tspan></text>')
    assert len(NOTES.get(key, "")) * CH <= wd - 20, f"the note under the {key} card is wider than the card"
    if key in NOTES: out.append(f'<text class="row dim" x="{x + 12}" y="{y + 44 + per * 18}">{esc(NOTES[key])}</text>')
    return out

def wide_pads():
    """P2's breakout's one row of forty wide pads: pad n is pin n. Each with its name, and its wire's colour if the ribbon is on it."""
    out = [f'<text class="l2" x="{PX0 - 10}" y="{WY + 22}" text-anchor="end">wide pads</text>']
    for n in range(1, 41):
        x, pin = PX0 + PP * (n - 0.5), f"P2.{n:02d}"
        k, on = ("nc", False) if n > 36 else (kind(pin), pin in w.used)
        d = f"M{x},{WY} V{WY - 16}"
        if on: out += w.ribbon_wire(w.RIBBON[TAIL[pin]], d) if pin in TAIL else w.wire(k, d)
        if pin in GUARDED: out.append(f'<rect class="res {k}" x="{x - 5}" y="{WY - 15}" width="10" height="13" rx="2"/>')
        out.append(f'<rect class="pad {k}{" on" if on else ""}{ring(pin)}" x="{x - 15}" y="{WY}" width="30" height="34" rx="4"/>')
        out.append(f'<text class="padn{" on" if on else ""}" x="{x}" y="{WY + 23}" text-anchor="middle">{n}</text>')
        if n <= 36:
            assert len(short(pin)) * CH * 1.05 <= LABEL, f"{pin}'s name is longer than the room above the wide pads"
            out.append(f'<text class="l1 {k}{"" if on else " dim"}" transform="translate({x + 4},{WY - 22}) rotate(-90)">{esc(short(pin))}</text>')
    return out

def holes(header):
    """A header's two rows of holes, each where its pin is seen from above: the pair 1 and 2 at the USB-C end, the even
    pins in the upper row. (P2's even pins are its outer row, P1's its inner one: wiring.py's assert on the two faces.)"""
    out = [f'<text class="l2" x="{PX0 - 10}" y="{y + 34}" text-anchor="end">{header} {word}</text>' for y, word in zip(ROWS[header], ("even", "odd"))]
    for n in range(1, 41):
        x, y, pin = PX0 + HP * ((n - 1) // 2) + HP / 2, ROWS[header][n % 2], f"{header}.{n:02d}"
        if n > 36:
            out += [f'<rect class="cell nc" x="{x - 37}" y="{y}" width="74" height="60" rx="5"/>', f'<text class="l2" x="{x}" y="{y + 34}" text-anchor="middle">past {header}</text>']
            continue
        k, on = kind(pin), pin in w.used
        out.append(f'<rect class="cell {k}{" on" if on else ""}{ring(pin)}" x="{x - 37}" y="{y}" width="74" height="60" rx="5"/>')
        out.append(f'<text class="l1 {k}{"" if on else " dim"}" x="{x}" y="{y + 19}" text-anchor="middle">{esc(short(pin))}</text>')
        out.append(f'<text class="l2" x="{x}" y="{y + 36}" text-anchor="middle">{pin}</text>')
        if header == "P1":   # the number printed by its hole on the side that shows
            out.append(f'<text class="l2{" strong" if on else ""}" x="{x}" y="{y + 52}" text-anchor="middle">hole {c.pad(pin)}</text>')
        elif pin in TAIL:    # the ribbon's wire: its colour and its tail
            out += [f'<rect class="swatch" style="fill:{w.INK[w.RIBBON[TAIL[pin]]]}" x="{x - 32}" y="{y + 44}" width="14" height="9" rx="2"/>',
                    f'<text class="l2 strong" x="{x - 13}" y="{y + 52}">tail {TAIL[pin]}</text>']
        elif pin in GUARDED:
            out.append(f'<text class="l2 strong" x="{x}" y="{y + 52}" text-anchor="middle">via 1 k</text>')
        out += badge(pin, x, y + 32)
        drawn[pin] = ((n - 1) // 2, y == min(ROWS[header]))
    return out

def check_card(x, y, wd):
    """What the check said, in its four words' order: to fix, to try, seen working, cannot be read."""
    out, cy = [f'<text class="title chkcard" x="{x + 12}" y="{y + 20}">What is left: a check of every pin at {CHECKED}</text>',
               f'<text class="row dim" x="{x + 12}" y="{y + 40}">Red ring: it reads wrong, to fix. Amber dashed ring: no pin can see it, for you to try. Tick: seen working.</text>'], y + 66
    for word, kind, note in [(k, kind, note) for k, (_, _, note, kind) in enumerate(FOUND, 1)] + [("✓", "seen", SEEN_NOTE), (None, None, BLIND_NOTE)]:
        if word: out += dot(x + 22, cy - 4, word, kind)
        for line in textwrap.wrap(note, int((wd - 50) / CH)):
            out.append(f'<text class="row" x="{x + 40}" y="{cy}">{esc(line)}</text>')
            cy += 17
        cy += 7   # a gap between two notes
    return [f'<rect class="card chkcard" x="{x}" y="{y}" width="{wd}" height="{cy - y - 12}" rx="6"/>'] + out, cy - y - 12

def drawing():
    out = [f'<text class="h1" x="40" y="36">Guyght Phone: every wire on the two breakouts</text>']
    out.append(f'<text class="cap" x="40" y="60"><tspan class="strong">As it lies on the bench:</tspan> panel face down, the PocketBeagle processor side up on its two breakouts, its USB-C end at your left. '
               f'Pins 1 and 2 of both headers are at the USB-C end. Supplies from these pins are 3V3 (P2\'s {c.pad(c.SUPPLY)}, P1\'s hole {c.pad(w.SENSOR_SUPPLY)}), never 5 V.</text>')
    out.append(f'<text class="cap" x="40" y="80"><tspan class="strong">Where each wire goes by the code\'s own pin tables, not a record of what is soldered.</tspan> The marks are the check of {CHECKED} (bottom right): '
               f'red ring to fix, amber dashed ring for you to try, a tick seen working.</text>')  # (the supplies' sentence stood here until 2026-12-30 and ran 145 units past the drawing's edge)
    x = 40
    for key, wd, cols in (("panel", 556, 2), ("ball", 256, 1), ("btn", 260, 1), ("tilt", 216, 1), ("pwr", 350, 1)):
        out += card(x, 96, wd, key, cols)
        x += wd + 20
    out.append(f'<text class="cap" x="40" y="{WY - LABEL - 54}"><tspan class="strong">P2\'s breakout, the upper one, its 1.0MM side up:</tspan> its one row of forty wide pads (the panel\'s ribbon is on them), then its two rows of holes, '
               f'each where its pin is seen from above: P2\'s even pins in the outer row, its odd pins in the row by the PocketBeagle\'s middle.</text>')
    out.append(f'<text class="cap" x="40" y="{WY - LABEL - 36}"><tspan class="strong">Pad n, hole n and P2\'s pin n are the same n</tspan>, 1 and 2 at the USB-C end. <tspan class="strong">Meter first:</tspan> '
               f'{c.pad(c.SUPPLY)} against {c.pad(c.GROUND)} reads 3.3 V. A small box on a wire, and "via 1 k", is a 1 k resistor in that wire. × is never a signal\'s place.</text>')
    out += wide_pads()
    top, bottom, mid = ROWS["P2"][0] - 8, ROWS["P1"][1] + 68, (ROWS["P2"][1] + 60 + ROWS["P1"][0]) / 2   # the PocketBeagle: over the four rows of pins 1 to 36
    out += [f'<rect class="part" x="{PX0 - 6}" y="{top}" width="{18 * HP + 12}" height="{bottom - top}" rx="26"/>', f'<rect class="part" x="{PX0 - 36}" y="{mid - 18}" width="30" height="36" rx="4"/>',
            f'<text class="l2" x="{PX0 - 42}" y="{mid + 4}" text-anchor="end">USB-C</text>',
            f'<text class="hd" x="{PX0 + 9 * HP}" y="{mid - 3}" text-anchor="middle">PocketBeagle 2, processor side up: its P2 header is over the two rows above, its P1 header over the two below</text>',
            f'<text class="sub" x="{PX0 + 9 * HP}" y="{mid + 14}" text-anchor="middle">← USB-C end, by the two buttons · JTAG pads end → · 37 to 40 of either breakout hang past the headers</text>']
    out += holes("P2") + holes("P1")
    y = ROWS["P1"][1] + 92
    out.append(f'<text class="cap" x="40" y="{y}"><tspan class="strong">P1\'s breakout, the lower one, drawn from above:</tspan> each hole where its pin is, even pins in the row by the PocketBeagle\'s middle, odd pins in the outer row. '
               f'What shows is its 0.5MM side and the white socket: <tspan class="strong">"hole n" is the number printed beside the hole on that side, the one you see.</tspan></text>')
    out.append(f'<text class="cap" x="40" y="{y + 18}">39 and 40 are at the USB-C end, 1 to 4 hang past the header. Its underside (1.0MM, the sensors\' joints) prints 41 minus these: what the pages called "printed" before 2026-12-25. '
               f'<tspan class="strong">Meter first:</tspan> hole {c.pad(w.SENSOR_SUPPLY)} against hole {c.pad(w.SENSOR_GROUND)} reads 3.3 V.</text>')
    y += 38
    out += card(40, y, 600, "sens", 3) + card(40, y + 198, 330, "drum") + card(40, y + 342, 600, "usb") + card(40, y + 506, 600, "bank")   # (the sensors' card is 182 tall, the drum's 128, the USB one 146; the bank's is the last, and the drawing's height follows it)
    checks, height = check_card(660, y, 1100)
    return "\n".join([f'<svg viewBox="0 0 {W} {y + max(height, 506 + 38 + 18 * len(CARDS["bank"][1]) + 18) + 14}" role="img" aria-label="Every wire on the two breakouts, as they lie on the bench">'] + out + checks + ["</svg>"])

SVG = drawing()
# Every pin is drawn once, and where it lies: a pair of pins in the same place along both headers, the even pin of a pair
# above the odd one on both (P2's outer row and P1's inner one are their even pins), and every ring has a pin to be on.
assert set(w.used) <= set(drawn) and len(drawn) == 72 and all(drawn[pin] == ((int(pin[3:]) - 1) // 2, int(pin[3:]) % 2 == 0) for pin in drawn), "a pin is not drawn, or not where it lies"
assert ROWS["P2"][0] < ROWS["P2"][1] < ROWS["P1"][0] < ROWS["P1"][1] and RINGED | SEEN <= set(drawn), "the four rows are out of order, or a ring has no pin"
assert c.pad("P2.06") == 6 and c.pad("P1.34") == 8 and c.pad("P1.02") == 40 and c.pad("P1.15") == 25 and c.pad(w.DRUM_C) == 34, "the breakouts' numbers are not as the other pages have them"

STYLE = re.search(r"<style>(.*?)</style>", w.PAGE, re.S).group(1) + """
body { padding: 12px; } svg { min-width: 1100px; }
:root { --tilt: #0b7f93; --try: #d99a00; --seen: #1a8a4a; } @media (prefers-color-scheme: dark) { :root { --tilt: #55cfe0; --try: #ffd24a; --seen: #2fa866; } }
.panel { --c: var(--data); } .ball { --c: var(--addr); } .btn, .drum { --c: var(--ctrl); } .sens { --c: var(--clk); } .tilt { --c: var(--tilt); } .usb { --c: var(--ink); } .bank { --c: var(--try); } .chkcard { --c: var(--power); }
svg .h1 { font: 600 24px var(--sans); } svg .cap { font: 400 13px var(--sans); } svg .strong { font-weight: 700; fill: var(--ink); }
svg .title { font: 600 13.5px var(--sans); fill: var(--c); } svg .row { font-size: 12px; white-space: pre; } svg .to { fill: var(--c); font-weight: 700; }
svg .l1 { font-size: 12.5px; font-weight: 700; fill: var(--c); } svg .l2 { font-size: 11px; fill: var(--muted); } svg .dim { fill: var(--muted); font-weight: 400; }
svg .padn { font: 700 15px var(--mono); fill: var(--muted); } svg .padn.on { fill: var(--surface); }
rect.card { fill: var(--surface); stroke: var(--c); stroke-width: 1.5; } rect.cell { fill: var(--surface); stroke: var(--c); stroke-width: 1.2; } rect.cell.on { stroke-width: 2.4; }
rect.swatch { stroke: var(--muted); stroke-width: 1; } rect.pad.fix, rect.cell.fix { stroke: var(--power); stroke-width: 4; } rect.pad.try, rect.cell.try { stroke: var(--try); stroke-width: 4; stroke-dasharray: 7 3; }
.flag.fix { fill: var(--power); } .flag.try { fill: var(--try); } .flag.seen { fill: var(--seen); }
svg .flagn { font: 700 11px var(--mono); fill: #fff; } svg .flagn.try { fill: #111; }
"""

if __name__ == "__main__":
    print(f"""<!doctype html>
<html lang="en"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Guyght Phone: every wire, one drawing</title>
<!-- Drawn by wiring_guide.py from the code's own pin tables. Move a pin there and run it again; do not edit this file. -->
<style>{STYLE}</style>
{SVG}
</html>""")
