#!/usr/bin/env python3
"""Claude's: look at every signal pin of the two headers while Hubba runs, on the board, as the plain user.
Nothing is driven or changed: each line is asked for AS_IS (as `gpioget -a` does), the analog pair is read
through the kernel's driver, and Hubba's own tables are only read.

  python3 pincheck.py [SECONDS=6]     on the board
  python3 pincheck.py --check         on the Mac, in Beagle/: the table below against board/link.h, toy_pins.h, tmag_pins.h

For each pin: the share of looks in which it read high, how often it changed, and a word on that against what the pin
should be doing with the desktop up. About 1,000 looks a second, with a sleep in the loop: a reader that does not sleep
costs the panel's sender ("ring ran dry", 2026-12-16). A pin that only pulses for microseconds (LAT, the drum's A) can
show no high or no low at all at that rate: said in its line, not a fault.
"""
import re, sys, time
from pathlib import Path

# (header pin, bank, line, name, what it should be doing): bank 0 is /dev/gpiochip2, bank 1 /dev/gpiochip3
MOVES, HIGH, LOW, STILL, PULSE, DATA = "moves", "high", "low", "still", "pulse", "data"
PINS = [("P2.02", 0, 45, "DATA1", DATA), ("P2.04", 0, 46, "DATA2", DATA), ("P2.06", 0, 47, "DATA3", DATA), ("P2.08", 0, 48, "DATA4", DATA),
        ("P2.20", 0, 49, "DATA5", DATA), ("P2.35", 0, 54, "LAT", PULSE), ("P2.24", 0, 51, "DCLK", MOVES), ("P2.34", 0, 60, "GCLK", MOVES),
        ("P2.17", 0, 64, "addr A", MOVES), ("P2.18", 0, 53, "addr B", MOVES), ("P2.22", 0, 63, "addr C", MOVES), ("P2.28", 0, 61, "addr D", MOVES),
        ("P2.32", 0, 57, "addr E", MOVES), ("P2.36", 1, 16, "CTRL", LOW), ("P2.33", 0, 52, "panel relay", HIGH), ("P2.30", 0, 58, "clicker", LOW),
        ("P1.34", 1, 2, "drum A", PULSE), ("P1.35", 0, 88, "drum B", STILL), ("P1.08", 1, 14, "drum C", LOW),
        ("P2.10", 0, 91, "OK", HIGH), ("P2.19", 1, 0, "Back", HIGH), ("P2.31", 0, 90, "Next", HIGH), ("P2.01", 0, 86, "A", HIGH), ("P2.27", 1, 18, "B", HIGH),
        ("P2.29", 1, 17, "drum push", HIGH),
        ("P2.03", 0, 85, "ball up", STILL), ("P2.05", 1, 24, "ball down", STILL), ("P2.07", 1, 25, "ball left", STILL), ("P2.25", 1, 19, "ball right", STILL),
        ("P1.29", 0, 62, "ball push", HIGH), ("P2.09", 1, 22, "tilt SCL", MOVES), ("P2.11", 1, 23, "tilt SDA", MOVES),
        ("P1.02", 0, 87, "sensors SCL", MOVES), ("P1.04", 0, 89, "S1", MOVES), ("P1.06", 0, 78, "S2", MOVES), ("P1.10", 1, 7, "S3", MOVES), ("P1.12", 0, 77, "S4", MOVES),
        ("P1.13", 0, 36, "S5", MOVES), ("P1.20", 0, 50, "S6", MOVES), ("P1.23", 1, 5, "S7", MOVES), ("P1.25", 1, 4, "S8", MOVES), ("P1.26", 0, 44, "S9", MOVES),
        ("P1.28", 0, 43, "S10", MOVES), ("P1.30", 1, 21, "S11", MOVES), ("P1.27", 1, 3, "S12", MOVES), ("P1.31", 0, 59, "S13", MOVES), ("P1.32", 1, 20, "S14", MOVES),
        ("P1.33", 0, 56, "S15", MOVES), ("P1.36", 0, 55, "S16", MOVES)]
ANALOG = [("P1.19", 0, "knob's wiper"), ("P1.21", 1, "cell tap")]   # (header pin, the driver's input, name): not GPIOs. Inputs 2 to 7 are NEVER read:
# they sit on sensor pins, LAT and CTRL, Hubba reads none of them, and a read of all eight came before the sensors' fault of 2026-12-25 (not cleared).


def hole(pin):
    """The pin as Kevin finds it with the board out: the number printed beside the hole on the side that shows (controls_wiring.pad)."""
    n = int(pin[3:])
    return f"right {n}" if pin.startswith("P2") else f"left {40 - n if n % 2 else 42 - n}"


def check():
    """The table against the three headers: every (pin, bank, line) they name and no other."""
    here = Path(__file__).resolve().parent.parent
    plain = re.compile(r'\{"(P[12]\.\d\d)",\s*(?:0x[0-9A-Fa-f]+,\s*)?(\d+),\s*(\d+)')      # link.h (pad first), tmag_pins.h
    named = re.compile(r'\{"[^"]+",\s*"(P[12]\.\d\d)",\s*(\d+),\s*(\d+)')                   # toy_pins.h
    theirs = set()
    for name, pattern in (("board/link.h", plain), ("tmag_pins.h", plain), ("toy_pins.h", named)):
        found = {(pin, int(bank), int(line)) for pin, bank, line in pattern.findall((here / name).read_text())}
        assert found, f"{name}: no pin read out of it"
        theirs |= found
    theirs -= {(pin, 0, 0) for pin, _, _ in ANALOG}   # link.h has the analog pair with no bank and line
    mine = {(pin, bank, line) for pin, bank, line, _, _ in PINS}
    assert mine == theirs, f"only here: {sorted(mine - theirs)}; only in the headers: {sorted(theirs - mine)}"
    assert len({pin for pin, *_ in PINS}) == len(PINS) == 49 and len({(b, l) for _, b, l, _, _ in PINS}) == 49, "a pin or a line is in the table twice"
    assert [hole(p) for p in ("P1.01", "P1.02", "P1.35", "P1.36", "P2.14")] == ["left 39", "left 40", "left 5", "left 6", "right 14"]
    assert not word(STILL, 365, 8000, 1000 * 18).startswith("ok") and word(STILL, 1000, 0, 1000).startswith("ok") and word(STILL, 990, 4, 1000).startswith("ok"), "a still line that chatters must not pass"
    assert word(DATA, 0, 0, 1000).startswith("ok") and not word(DATA, 1000, 0, 1000).startswith("ok") and not word(MOVES, 1000, 0, 1000).startswith("ok")
    assert all(n in (0, 1) for _, n, _ in ANALOG), "only the knob's and the tap's inputs are read"
    print(f"pincheck: {len(PINS)} lines, the same as board/link.h, tmag_pins.h and toy_pins.h name")


def word(should, high, changes, looks):
    """What the reading says against what the pin should be doing."""
    share = high / looks
    if should == MOVES: return "ok: moving" if changes else f"STILL {'HIGH' if high else 'LOW'}: should be moving"
    if should == HIGH: return "ok: high" if high == looks else "LOW the whole time: held, pressed or shorted to ground" if not high else f"low in {looks - high} looks: pressed, or a loose joint"
    if should == LOW: return "ok: low" if not high else "HIGH the whole time" if high == looks else f"high in {high} looks"
    if should == PULSE: return f"ok: pulses too short to count on (high in {high} looks)" if share < 0.02 or share > 0.98 else f"high {100 * share:.0f} %: more than short pulses"
    if should == DATA: return "ok: moving" if changes else "ok: low in every look (a dark picture does that; so would its wire off)" if not high else "HIGH in every look"
    if changes > looks / 100: return f"SWITCHING by itself, {changes} changes: a loose wire, or its part on its edge"   # STILL: either level; a few changes when the part is handled
    return f"ok: {'high' if high == looks else 'low' if not high else 'moved a little'}"


def look(seconds):
    import gpiod
    from gpiod.line import Direction, Value
    as_is = gpiod.LineSettings(direction=Direction.AS_IS)
    banks = {b: [line for _, bank, line, _, _ in PINS if bank == b] for b in (0, 1)}
    asked = {b: gpiod.request_lines(f"/dev/gpiochip{2 + b}", consumer="pincheck", config={tuple(lines): as_is}) for b, lines in banks.items()}
    high, changes, last, looks = {}, {}, {}, 0
    end = time.monotonic() + seconds
    while time.monotonic() < end:
        for b, lines in banks.items():
            for line, v in zip(lines, asked[b].get_values(lines)):
                v = v == Value.ACTIVE
                high[b, line] = high.get((b, line), 0) + v
                changes[b, line] = changes.get((b, line), 0) + (last.get((b, line), v) != v)
                last[b, line] = v
        looks += 1
        time.sleep(0.0005)
    for req in asked.values(): req.release()
    print(f"{looks} looks in {seconds:.0f} s ({looks / seconds:.0f} a second), nothing driven\n")
    print(f"{'pin':<6} {'hole':<9} {'is':<12} {'high':>7} {'changes':>8}  word")
    odd = 0
    for pin, b, line, name, should in PINS:
        w = word(should, high[b, line], changes[b, line], looks)
        odd += not w.startswith("ok")
        print(f"{pin:<6} {hole(pin):<9} {name:<12} {100 * high[b, line] / looks:6.1f}% {changes[b, line]:>8}  {w}")
    print(f"\n{len(PINS) - odd} of {len(PINS)} as they should be, {odd} not")
    for pin, n, name in ANALOG:
        try:
            raw = [int(open(f"/sys/bus/iio/devices/iio:device0/in_voltage{n}_raw").read()) for _ in range(8)]
            scale = float(open("/sys/bus/iio/devices/iio:device0/in_voltage_scale").read())
            print(f"{pin:<6} {hole(pin):<9} {name:<12} {sum(raw) / len(raw) * scale / 1000:6.3f} V at the pin (8 readings, {min(raw) * scale / 1000:.3f} to {max(raw) * scale / 1000:.3f})")
        except (OSError, ValueError) as e:
            print(f"{pin:<6} {hole(pin):<9} {name:<12} not read: {e}")


if __name__ == "__main__":
    check() if "--check" in sys.argv else look(float(sys.argv[1]) if len(sys.argv) > 1 else 6)
