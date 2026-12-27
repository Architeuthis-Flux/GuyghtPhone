# Finds which r30 bit of which PRU drives which header pin (the PINS table in ../board/link.h came from
# this). Wants echo.asm built twice, with OFF set to 0x80 for PRU0 (hubba-echo0.out) and 0x84 for PRU1
# (hubba-echo1.out), both in /lib/firmware. Run as root on the board, with nothing wired to the pins.
import mmap, os, struct, time
f = os.open("/dev/mem", os.O_RDWR | os.O_SYNC)
sh = mmap.mmap(f, 0x8000, offset=0x30050000)
pad = mmap.mmap(f, 0x1000, offset=0xF4000)
g = [mmap.mmap(f, 0x1000, offset=0x600000), mmap.mmap(f, 0x1000, offset=0x601000)]
# 2 and 3 below mean PRU0 and PRU1, found by name: the kernel's own numbers are only the order the
# drivers came in (the PRUs are remoteproc0 and 1 when Hubba's service has loaded their driver first)
import glob
def at(rp): return next(d for d in glob.glob("/sys/class/remoteproc/remoteproc*") if open(d + "/name").read().strip() == ("30074000.pru", "30078000.pru")[rp - 2])
def w(rp, n, v): open("%s/%s" % (at(rp), n), "w").write(v)
def state(rp): return open(at(rp) + "/state").read().strip()
def level(chip, line): return struct.unpack_from("<I", g[chip], 0x20 + 0x28 * (line // 32))[0] >> (line % 32) & 1
# header pin, pad offset, gpio chip, gpio line
pins = [("P2.02",0xB8,0,45),("P2.04",0xBC,0,46),("P2.06",0xC0,0,47),("P2.08",0xC4,0,48),("P2.20",0xC8,0,49),("P1.20",0xCC,0,50),("P2.24",0xD0,0,51),
        ("P2.18",0xD8,0,53),("P2.32",0xE8,0,57),("P1.31",0xF0,0,59),("P2.34",0xF4,0,60),("P2.28",0xF8,0,61),("P2.22",0x100,0,63),("P2.17",0x104,0,64)]
for rp in (2, 3):
    if state(rp) == "running": w(rp, "state", "stop")
struct.pack_into("<2I", sh, 0x80, 0, 0)
w(2, "firmware", "hubba-echo0.out"); w(2, "state", "start")
w(3, "firmware", "hubba-echo1.out"); w(3, "state", "start")
time.sleep(0.3)
old = {p[1]: struct.unpack_from("<I", pad, p[1])[0] for p in pins}
try:
    for pru, mode, off in ((0, 5, 0x80), (1, 2, 0x84)):
        for name, po, chip, line in pins:
            struct.pack_into("<I", pad, po, 0x00050000 | mode)   # no pull, receiver on, driver on, that mode
            found = []
            for bit in range(20):
                struct.pack_into("<I", sh, off, 1 << bit); time.sleep(0.002)
                hi = level(chip, line)
                struct.pack_into("<I", sh, off, 0); time.sleep(0.002)
                lo = level(chip, line)
                if hi and not lo: found.append(bit)
            struct.pack_into("<I", pad, po, old[po])
            print("PRU%d mode %d  %-6s pad 0x%03X GPIO%d_%d: follows r30 bit %s" % (pru, mode, name, po, chip, line, found or "none"))
finally:
    for po, v in old.items(): struct.pack_into("<I", pad, po, v)
    struct.pack_into("<2I", sh, 0x80, 0, 0)
    w(2, "state", "stop"); w(3, "state", "stop")
print("pads restored:", all(struct.unpack_from("<I", pad, po)[0] == v for po, v in old.items()))
