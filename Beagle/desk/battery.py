#!/usr/bin/env python3
"""How full the cell on the PocketBeagle's battery pin is, for the line on top: or nothing, with no cell.

The board has no gauge (its charger's one output is the red LED, which no pin reads: the schematic,
pocketbeagle2_sch.pdf, sheets 5 and 15), so the cell is read through two resistors: P2.14, the cell, 100k,
P1.21 (analog input 1), 100k, ground. power-wiring.html has the drawing. With the tap not wired, or pulled off
the cell, the pin reads next to nothing and there is no battery to show.

What it cannot tell: whether the cell is charging, and a board on USB with no cell on it from a full one
(the charger holds the pin at a full cell's volts then). Under load a cell reads low, so the marks are coarse.

    python3 battery.py --check
"""
import os, sys

RAW = os.environ.get("HUBBA_BATTERY") or "/sys/bus/iio/devices/iio:device0/in_voltage1_raw"  # 0 to 4095 for 0 to 3.3 V
TIMES = 2.0  # the cell's volts for one at the pin: the two resistors, equal. Real ones are a little off, and the pin
#              leaks a little: `battery_times=` in ~/.guyghtos is the knob (a meter's reading of the cell / the pin's volts)
#              Kevin's board, 2026-12-26, by his meter across the cell: 2.05 (on battery 3.928 V at the cell for 1.912 V
#              at the pin, 2.054; on charge 4.097 V for 2.007 V, 2.041: the cell's leads read a little low under load
#              and a little high on charge, so 2.05 is within 20 mV both ways)
THERE = (2.9, 4.5)  # a cell reads between these: at 2.9 V the board has cut it off already, and 4.6 V is the most it lets in
STEPS = (3.5, 3.7, 3.85, 4.0)  # the volts from which one, two, three and four marks show
SLACK = 0.04  # the marks shown stay until the volts are this far past a step: a cell at a step does not flicker
EVERY, MEAN_OF = 5.0, 6  # a look every five seconds, and the mean of the last six: the panel's load comes and goes


LOW = 0.0  # 0: never. With `cells_low=3.2` in ~/.guyghtos (the cells' volts: the mean of MEAN_OF looks, with whatever the
#            panel draws) deskd.py puts the panel out under that, which is what empties them. Off as it comes: the tap
#            first read the cells on 2026-12-26 (3.52 V, one mark, the morning they had been run flat), how far a bright
#            picture pulls them down has not been measured, and a panel that goes out under his hands is worse than none


def low(seen, least=LOW):
    """Whether the cells are low: MEAN_OF readings that were all a cell's (Battery.seen), their mean under `least`."""
    return bool(least) and len(seen) >= MEAN_OF and sum(seen) / len(seen) < least


def volts(raw, times=TIMES):
    return raw * 3.3 / 4095 * times


def marks(v, was=None):
    """-> 0 to 4 marks for these volts, None if no cell reads so. `was`: the marks now shown."""
    if not THERE[0] <= v <= THERE[1]:
        return None
    n = sum(v >= step for step in STEPS)
    if was is not None and abs(n - was) == 1 and abs(v - STEPS[min(n, was)]) < SLACK:
        return was
    return n


class Battery:
    def __init__(self, times=None, file=RAW):
        try:
            self.times = float(times or TIMES)
        except ValueError:
            self.times = TIMES  # (`battery_times=` with no number in it: the desktop still starts)
        self.file, self.seen, self.at, self.marks = file, [], -1e9, None

    def look(self, now):
        """-> the marks to show (0 to 4), or None with no cell. The pin is read every EVERY seconds at the most."""
        if now - self.at < EVERY:
            return self.marks
        self.at = now
        try:
            v = volts(int(open(self.file).read()), self.times)
        except (OSError, ValueError):
            v = 0.0  # (no such input: not the board, or its driver is not in yet)
        if marks(v) is None:
            self.seen, self.marks = [], None  # gone at the first reading that is no cell's
        else:
            self.seen = (self.seen + [v])[-MEAN_OF:]
            self.marks = marks(sum(self.seen) / len(self.seen), self.marks)
        return self.marks


def check():
    import tempfile

    assert abs(volts(4095) - 6.6) < 1e-9 and abs(volts(2606) - 4.2) < 0.01, "the pin's full scale is 3.3 V, and the cell twice the pin"
    assert marks(0.0) is None and marks(1.5) is None and marks(5.0) is None, "an open pin (0.75 V there), a tap pulled off and 5 V are no cell"
    assert [marks(v) for v in (3.0, 3.6, 3.8, 3.9, 4.15)] == [0, 1, 2, 3, 4], "the marks, from a cell nearly empty to a full one"
    assert marks(3.72, 1) == 1 and marks(3.75, 1) == 2 and marks(3.68, 2) == 2 and marks(3.65, 2) == 1, "at a step the marks stay until the volts are well past it"
    assert low([3.1] * 6, 3.2) and not low([3.1] * 5, 3.2) and not low([3.3] * 6, 3.2) and not low([], 3.2) and not low([3.1] * 6, 0) and not low([3.1] * 6) and low([3.3] * 6, 3.4), "low: a whole half minute under the mark; never with the mark at 0, which is how it comes"
    with tempfile.TemporaryDirectory() as folder:
        pin = os.path.join(folder, "raw")
        cell = Battery(file=pin)
        assert cell.look(0) is None, "no file to read: nothing"
        raw = lambda v: open(pin, "w").write(str(round(v / 2 / 3.3 * 4095)))
        raw(3.9)
        assert cell.look(1) is None and cell.look(5) == 3, "it is read again after five seconds, not before"
        raw(3.3)  # a dip: the panel went bright for a moment
        assert cell.look(10) == 1, "one low reading moves the mean (3.6 V of 3.9 and 3.3), not the marks to empty"
        raw(0.0)
        assert cell.look(15) is None, "the tap pulled off: gone at the next look"
        raw(3.9)
        assert cell.look(20) == 3, "...and back, without the old readings"
        assert Battery("2.1", pin).look(0) == 4, "`battery_times` is the knob: 3.9 V read as 4.1"
        assert Battery("two", pin).look(0) == 3, "...and one that is no number is passed over"
    print("battery.py: all of it passed")


if __name__ == "__main__":
    if "--check" in sys.argv:
        check()
    else:
        cell = Battery()
        print(cell.look(0), "marks" if cell.marks is not None else "(no cell)")
