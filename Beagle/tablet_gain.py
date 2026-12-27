#!/usr/bin/env python3
"""The touch chip's SAVED SETTINGS on the tablet (a Goodix GT9271 in a Vulcan VT1018XC32): its receive gain raised so
that tablet_touch.py sees a finger farther over the glass, and the way back. Root. Kevin, 2026-12-21 22:46: "range is
still short, go ahead and change the chip gain".

  sudo python3 tablet_gain.py show       what the chip holds now, against the original
  sudo python3 tablet_gain.py gain       the original with GAIN's five bytes (what tablet_touch.py wants: it reads beside the
                                         chip's scan, which is only sound with the chip's frequency hopping off)
  sudo python3 tablet_gain.py restore    THE ORIGINAL BACK (its bytes are in this file), read back and compared
  sudo python3 tablet_gain.py set 806C=dc ...             the original with these bytes (only those in ALLOWED)
  sudo python3 tablet_gain.py sweep [806C=dd,806D=04 ...]  settings in turn, nobody near: level, noise, frame time
  sudo python3 tablet_gain.py record SECONDS FILE         raw frames with what the chip holds, nobody near
  python3 tablet_gain.py --check         its sums, no chip

THE CHIP KEEPS WHAT IT TAKES ACROSS POWER-OFF, for the kernel's own driver too. guyghtOS must not be running (its
reader has the chip); the kernel's driver is taken off the chip meanwhile and put back.
A write is the whole block 0x8047..0x8100 with the checksum at 0x80FF (minus the sum of the 184 bytes before it) and
1 in 0x8100, or the chip takes none of it (Goodix's GT911 programming guide, 4.4; the kernel's goodix driver does the
same). The version byte stays 0x41: the chip takes an equal version with other contents, so the original always goes
back. Nothing is sent to a chip whose other settings are not the ORIGINAL's: another tablet, or another version.

WHAT WAS MEASURED (2026-12-21, nobody near, 50 frames a setting; raw/noise is what counts, the original's 1,840):
  0x806C, receive gain, its low three bits (the original da: 2)   1: 1,420   3: 2,275   4: 2,690   5: 2,930   6: 3,210
                                                                  7: 3,530, but 6 and 7 no longer raise every node alike
  0x806D, raw shift (03)       02: half the level, 1,590          04: twice the level, 1,920
  0x806E, repeats (11)         10, 12, 13: no change at all
  0x806B, drive (00)           08: 1,545   10: 1,245 (worse: 00 is the strongest)
So GAIN: receive gain 5 (every reading 2.92 times, noise 1.85 times: 1.6 times better), and the chip's own touch and
leave levels, which are in the same counts, raised with it (90 and 60 -> 240 and 160) so that a touch stays a touch
for the chip and for the kernel's driver. NOT 255 FOR THE TOUCH LEVEL, which 90 x 2.92 would ask for: with 255 the
chip never says touch at all (tried 22:55 to 23:02: a finger on the glass for seconds, the status byte never 0x81;
with 240, at once).
AND, the night after (Kevin, 01:00: "go ahead and turn off the frequency hopping"):
  0x807D, hopping (c5: on)     45, off: what the chip writes into its raw rows while it scans is then final (9 of 9 the
                               same as at the scan's end, in every row; with it on, 0 of 9 in the outer rows), so the
                               rows can be read at any time, in its normal mode, the kernel's driver on it. Its scan
                               is 1.7 ms shorter, the noise the same, the edge rows' level the same three sessions running.
  0x8055, seconds without a touch before the slow scan (03)    0f: THE CHIP NEVER GOES TO ITS SLOW SCAN (77 scans a
                               second for good: 13 ms between them five minutes after power-on, after 30 s without a
                               read or a touch, and all through the recordings taken 25 to 100 s after a write; seen
                               the morning of 2026-12-22, I had taken 0f for "15 s"). 03, as it came: 24.5 scans a
                               second from 3 s after a touch (00: at once). Nothing else keeps it fast (command 0, an
                               acknowledge, 0xAA to 0x8040: all tried). MINE, for the frame rate; the chip draws
                               what an awake one draws, all the time.
  0x8056, report rate (05)     00: no change of the fast scan (12.9 ms); 0f: 21 ms. Left.
"""
import ctypes, fcntl, os, signal, struct, sys, time
ORIGINAL = bytes.fromhex("4100052003053501010f1e0f5a3c030500000000000000181a1e149030aa4648120c000000da03110000000000000000000000325594c502080000048e3400883a008341007f48007b50007b58000000f06045ffff17000000000000000000000000000000000000100000000000000000010405060708090c0d0e0f1011141516171819000000000000000000000002040607080a0c0d0e0f1011121314191b1c1e1f202122232425262728292a00000000000000000000e500")
ALLOWED = {0x8053: "touch level", 0x8054: "leave level", 0x806B: "drive gain", 0x806C: "receive gain", 0x806D: "raw shift", 0x806E: "frame control (low 2 bits: repeats)",
           0x807D: "frequency hopping (bit 7: on)", 0x8055: "seconds without a touch before the slow scan (0f: never)", 0x8056: "report rate"}
GAIN = {0x806C: 0xDD, 0x8053: 0xF0, 0x8054: 0xA0, 0x807D: 0x45, 0x8055: 0x0F}
I2C_RDWR, I2C_M_RD, ADDR = 0x0707, 1, 0x14
CHIP, DRIVER = "i2c-GDIX1001:00", "/sys/bus/i2c/drivers/Goodix-TS"
ROWS, COLS = 31, 20
N = ROWS * COLS
class Msg(ctypes.Structure):
    _fields_ = [("addr", ctypes.c_uint16), ("flags", ctypes.c_uint16), ("len", ctypes.c_uint16), ("buf", ctypes.POINTER(ctypes.c_uint8))]
class Rdwr(ctypes.Structure):
    _fields_ = [("msgs", ctypes.POINTER(Msg)), ("nmsgs", ctypes.c_uint32)]
def read(fd, reg, n):
    w, r = (ctypes.c_uint8 * 2)(reg >> 8, reg & 255), (ctypes.c_uint8 * n)()
    fcntl.ioctl(fd, I2C_RDWR, Rdwr((Msg * 2)(Msg(ADDR, 0, 2, w), Msg(ADDR, I2C_M_RD, n, r)), 2))
    return bytes(r)
def write(fd, reg, data):
    buf = (ctypes.c_uint8 * (2 + len(data)))(reg >> 8, reg & 255, *data)
    fcntl.ioctl(fd, I2C_RDWR, Rdwr((Msg * 1)(Msg(ADDR, 0, len(buf), buf)), 1))
def block(changes):
    """The original with these registers changed, checksum and the take-it flag set: the 186 bytes to send."""
    assert len(ORIGINAL) == 186 and (-sum(ORIGINAL[:184])) & 255 == ORIGINAL[184] and ORIGINAL[0] == 0x41
    assert all(r in ALLOWED and 0 <= v <= 255 for r, v in changes.items()), changes
    cfg = bytearray(ORIGINAL)
    for r, v in changes.items(): cfg[r - 0x8047] = v
    cfg[184], cfg[185] = (-sum(cfg[:184])) & 255, 1
    assert {i for i in range(184) if cfg[i] != ORIGINAL[i]} <= {r - 0x8047 for r in changes}      # nothing but what was asked
    return bytes(cfg)
def send(fd, changes):
    """-> True if the chip then holds exactly that."""
    cfg = block(changes)
    write(fd, 0x8040, [0]); write(fd, 0x814E, [0])                                               # normal mode for it
    write(fd, 0x8047, cfg)
    time.sleep(0.6)                                                                              # it starts over, baseline and all
    return read(fd, 0x8047, 185) == cfg[:185]
def differs(now):
    return {0x8047 + i: (ORIGINAL[i], now[i]) for i in range(184) if now[i] != ORIGINAL[i]}
def frames(fd, count, skip=12):
    """Raw frames, nobody near: the chip's raw mode, each frame acknowledged (as tablet_touch.py)."""
    write(fd, 0x8040, [1]); write(fd, 0x814E, [0])
    out, times = [], []
    while len(out) < count + skip:
        until = time.monotonic() + 0.5
        while not read(fd, 0x814E, 1)[0] & 0x80:
            if time.monotonic() > until: return None, None
        out.append(struct.unpack(">%dH" % N, read(fd, 0x8B98, 2 * N))); times.append(time.monotonic())
        write(fd, 0x814E, [0])
    return out[skip:], times[skip:]
def stats(F, T):
    n = len(F)
    usual = [sorted(f[i] for f in F)[n // 2] for i in range(N)]
    sd = sorted((sum((f[i] - usual[i]) ** 2 for f in F) / n) ** 0.5 for i in range(N))
    sums = []
    for f in F:                                             # tablet_touch.py's sum: rows and columns levelled, the largest 3 x 3
        v = [usual[i] - f[i] for i in range(N)]
        for r in range(ROWS):
            m = sorted(v[r * COLS:r * COLS + COLS])[COLS // 2]
            for i in range(r * COLS, r * COLS + COLS): v[i] -= m
        for c in range(COLS):
            m = sorted(v[c::COLS])[ROWS // 2]
            for i in range(c, N, COLS): v[i] -= m
        j = max(range(N), key=v.__getitem__); r, c = divmod(j, COLS)
        sums.append(sum(max(0, v[a * COLS + b]) for a in range(max(0, r - 1), min(ROWS, r + 2)) for b in range(max(0, c - 1), min(COLS, c + 2))))
    sums.sort()
    mean = sum(usual) / N
    return dict(raw=mean, low=min(usual), high=max(usual), noise=sd[N // 2], sum50=sums[n // 2], sum_max=sums[-1],
                ms=1000 * (T[-1] - T[0]) / (n - 1), ratio=mean / max(sd[N // 2], 0.01))
def check():
    assert block({})[:185] == ORIGINAL[:185] and block({})[185] == 1
    one = block({0x806E: 0x12})
    assert one[0x806E - 0x8047] == 0x12 and sum(one[:185]) & 255 == 0 and sum(a != b for a, b in zip(one[:184], ORIGINAL)) == 1
    assert differs(block(GAIN)) == {0x8053: (0x5A, 0xF0), 0x8054: (0x3C, 0xA0), 0x806C: (0xDA, 0xDD), 0x807D: (0xC5, 0x45), 0x8055: (0x03, 0x0F)} and GAIN[0x8053] < 255 and not GAIN[0x807D] & 0x80 and not foreign(block(GAIN)) and foreign(bytes([0x42]) + ORIGINAL[1:])
    for bad in ({0x8048: 1}, {0x8047: 0x42}, {0x806C: 256}):
        try:
            block(bad)
        except AssertionError:
            continue
        raise SystemExit("a byte outside the list could be sent: %s" % bad)
    print("ok    the block for no change is the original, a change moves its byte and the checksum and nothing else, and no other byte can be sent")
def foreign(now):
    """The chip's settings differ from the original somewhere this file does not change: not a chip to write to."""
    return any(r not in ALLOWED for r in differs(now))
def main():
    what = sys.argv[1] if len(sys.argv) > 1 else "show"
    if what == "--check": return check()
    for s in (signal.SIGHUP, signal.SIGTERM, signal.SIGINT): signal.signal(s, lambda *a: sys.exit(1))
    fd = os.open("/dev/" + os.path.basename(os.path.dirname(os.path.realpath("/sys/bus/i2c/devices/" + CHIP))), os.O_RDWR)
    now = read(fd, 0x8047, 186)
    if what == "show":
        d = differs(now)
        print("the chip holds the original settings" if not d else "differs from the original at: " + ", ".join("%04X (%s) %02x -> %02x" % (r, ALLOWED.get(r, "?"), a, b) for r, (a, b) in d.items()))
        return
    if foreign(now): sys.exit("This chip's settings are not the ones this file knows (%s): nothing sent." % ", ".join("%04X" % r for r in differs(now) if r not in ALLOWED))
    if os.path.exists(DRIVER + "/" + CHIP):
        open(DRIVER + "/unbind", "w").write(CHIP)
    try:
        if what == "gain":
            print("the gain is raised, read back and compared" if send(fd, GAIN) else "NOT TAKEN; the chip holds: " + str(differs(read(fd, 0x8047, 186))))
        elif what == "restore":
            print("the original is back, read back and compared" if send(fd, {}) else "THE CHIP DOES NOT HOLD THE ORIGINAL: " + str(differs(read(fd, 0x8047, 186))))
        elif what == "set":
            changes = {int(a.split("=")[0], 16): int(a.split("=")[1], 16) for a in sys.argv[2:]}
            print("taken: " + ", ".join("%04X=%02x" % kv for kv in changes.items()) if send(fd, changes) else "NOT TAKEN; the chip holds: " + str(differs(read(fd, 0x8047, 186))))
        elif what == "sweep":
            held = {r: b for r, (a, b) in differs(now).items()}          # what the chip holds now goes back at the end
            ok1 = send(fd, {0x806E: 0x12}); ok2 = send(fd, {}); back = not differs(read(fd, 0x8047, 186))
            print("a first change taken: %s; the original written back: %s, and read back identical: %s" % (ok1, ok2, back))
            if not (ok1 and ok2 and back): sys.exit("stopping here")
            tries = [{}] + [{0x806E: v} for v in (0x10, 0x12, 0x13)] + [{0x806D: v} for v in (0x02, 0x04)] + [{0x806C: v} for v in (0xD9, 0xDB, 0xDC)] + [{0x806B: v} for v in (0x08, 0x10)] + [{}]
            asked = [a for a in sys.argv[2:] if "=" in a]          # or the ones named: 806C=dd,806D=04 is one setting of two bytes
            if asked: tries = [{}] + [{int(x.split("=")[0], 16): int(x.split("=")[1], 16) for x in a.split(",")} for a in asked]
            print("setting          taken  raw: middle  low..high   noise/node  raw/noise  quiet 3x3 sum: middle worst   ms a frame")
            for changes in tries:
                name = ", ".join("%04X=%02x" % kv for kv in changes.items()) or "original"
                took = send(fd, changes)
                F, T = frames(fd, 50) if took else (None, None)
                if F is None: print("%-16s %-5s  no frames" % (name, took)); continue
                s = stats(F, T)
                print("%-16s %-5s  %8.0f  %5d..%-5d  %8.2f  %9.0f  %12.0f %6.0f  %12.1f" % (name, took, s["raw"], s["low"], s["high"], s["noise"], s["ratio"], s["sum50"], s["sum_max"], s["ms"]))
                sys.stdout.flush()
            print("what the chip held before is back at the end (%s): %s" % (", ".join("%04X=%02x" % kv for kv in held.items()) or "the original", send(fd, held)))
        elif what == "record":                                       # record SECONDS FILE: raw frames with whatever the chip holds now, nobody near
            F, T = frames(fd, int(float(sys.argv[2]) * 19))
            with open(sys.argv[3], "wb") as out:
                for f, t in zip(F, T): out.write(struct.pack("d", t) + struct.pack(">%dH" % N, *f))
            print("%d frames kept in %s" % (len(F), sys.argv[3]))
    finally:
        try:
            write(fd, 0x8040, [0]); write(fd, 0x814E, [0]); time.sleep(0.05)
        finally:
            if not os.path.exists(DRIVER + "/" + CHIP):
                open(DRIVER + "/bind", "w").write(CHIP)
if __name__ == "__main__":
    main()
