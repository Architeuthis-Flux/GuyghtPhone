#!/usr/bin/env python3
"""Can these P1 pins be open-drain I2C lines on their pads' own pull-ups? (root, nothing wired to them)
For each: with its pad pulled up and every other ball on the same header pin at rest without a
pull, does it read high; pulled down, low; driven low and high, likewise. The pads are put back
as they were found.   sudo python3 probe/pins_p1.py"""
import mmap, os, struct, time
fd = os.open("/dev/mem", os.O_RDWR | os.O_SYNC)
pads = mmap.mmap(fd, 0x1000, offset=0xF4000)
gpio = [mmap.mmap(fd, 0x1000, offset=0x600000), mmap.mmap(fd, 0x1000, offset=0x601000)]
def rd(m, off): return struct.unpack_from("<I", m, off)[0]
def wr(m, off, v): struct.pack_into("<I", m, off, v)
def pad_of(bank, line):  # the kernel's gpio-ranges for this board (pinctrl debugfs, 2026-12-11)
    pin = (line if line < 32 else line + 1 if line < 70 else line + 2) if bank == 0 else (line + 94 if line < 41 else line + 95 if line < 47 else line + 96 if line < 50 else line + 99)
    return pin * 4
REST, UP, DOWN, DRIVE = 0x00250007, 0x00260007, 0x00240007, 0x00050007  # GPIO mode: no pull and no driver; pull-up; pull-down; driver on
# header pin: [(bank, line) of each ball on it], the first the one to use
PINS = {"P1.02": [(0, 87), (1, 10)], "P1.04": [(0, 89), (1, 12)], "P1.06": [(0, 78), (1, 13)], "P1.10": [(1, 7), (1, 30)], "P1.12": [(0, 77), (1, 8)],
        "P1.13": [(0, 36)], "P1.20": [(0, 50)], "P1.23": [(1, 5)], "P1.25": [(1, 4)], "P1.27": [(1, 3)], "P1.26": [(0, 44)], "P1.28": [(0, 43)],
        "P1.30": [(1, 21)], "P1.31": [(0, 59)], "P1.32": [(1, 20)], "P1.33": [(0, 56), (1, 29)], "P1.36": [(0, 55), (1, 28)]}
def level(bank, line): return rd(gpio[bank], 0x20 + 0x28 * (line // 32)) >> (line % 32) & 1
def direction(bank, line, out):
    off = 0x10 + 0x28 * (line // 32); v = rd(gpio[bank], off)
    wr(gpio[bank], off, v & ~(1 << line % 32) if out else v | 1 << line % 32)
def put(bank, line, high): wr(gpio[bank], (0x18 if high else 0x1C) + 0x28 * (line // 32), 1 << line % 32)
for name, balls in PINS.items():
    was = [rd(pads, pad_of(*b)) for b in balls]
    (bank, line), p = balls[0], pad_of(*balls[0])
    for b in balls[1:]: wr(pads, pad_of(*b), REST)
    direction(bank, line, False)
    wr(pads, p, UP); time.sleep(0.02); up = level(bank, line)
    wr(pads, p, DOWN); time.sleep(0.02); down = level(bank, line)
    wr(pads, p, UP); time.sleep(0.02)
    t0 = time.perf_counter_ns(); n = 0
    while not level(bank, line) and n < 200000: n += 1
    rise_us = (time.perf_counter_ns() - t0) / 1000
    wr(pads, p, DRIVE); direction(bank, line, True)
    put(bank, line, False); time.sleep(0.002); low = level(bank, line)
    put(bank, line, True); time.sleep(0.002); high = level(bank, line)
    direction(bank, line, False)
    for b, v in zip(balls, was): wr(pads, pad_of(*b), v)
    ok = up == 1 and down == 0 and low == 0 and high == 1
    print(f"{name}  pad 0x{p:03X}  was {was[0]:08X}  pull-up reads {up}, pull-down {down} (rise {rise_us:.0f} us); driven low {low}, high {high}   {'ok' if ok else 'NOT AS HOPED'}")
