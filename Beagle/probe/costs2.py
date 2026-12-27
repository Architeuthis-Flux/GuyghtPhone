# The same for costs2.asm (as /lib/firmware/hubba-probe2.out). Its second half wants a third firmware,
# hubba-probe1b.out, which was not kept: it only showed which pad mode feeds PRU1's inputs.
import mmap, os, struct, time
f = os.open("/dev/mem", os.O_RDWR | os.O_SYNC)
d0 = mmap.mmap(f, 0x2000, offset=0x30040000)
sh = mmap.mmap(f, 0x10000, offset=0x30050000)
pad = mmap.mmap(f, 0x1000, offset=0xF4000)
# 2 and 3 below mean PRU0 and PRU1, found by name: the kernel's own numbers are only the order the
# drivers came in (the PRUs are remoteproc0 and 1 when Hubba's service has loaded their driver first)
import glob
def at(rp): return next(d for d in glob.glob("/sys/class/remoteproc/remoteproc*") if open(d + "/name").read().strip() == ("30074000.pru", "30078000.pru")[rp - 2])
def w(rp, n, v): open("%s/%s" % (at(rp), n), "w").write(v)
def state(rp): return open(at(rp) + "/state").read().strip()
for rp in (2, 3):
    if state(rp) == "running": w(rp, "state", "stop")
struct.pack_into("<32I", d0, 0, *([0] * 32))
w(2, "firmware", "hubba-probe2.out"); w(2, "state", "start"); time.sleep(0.5)
r = struct.unpack_from("<32I", d0, 0)
print("marker %x" % r[15])
for i, n in enumerate(["empty", "loop count 0 (+sub,qbne)", "loop count 1", "loop count 3", "ONE loop of 70000", "lbbo 8", "lbbo 16", "lbbo 32", "jal+ret", "sbbo 1 byte"]):
    print("%-26s %7d cycles" % (n, r[i]) + ("" if i in (0, 4) else " = %.3f each over empty, less 2 for sub+qbne: %.3f" % ((r[i] - r[0]) / 1000, (r[i] - r[0]) / 1000 - 2)))
print("body ran %d times with count 0 (1000 loops); the 70000 loop's body ran %d times" % (r[20], r[21]))
print("r30 after byte writes: %08x (want 00084200)" % r[22])
w(2, "state", "stop")
# PRU1's input pins against the pad's mux mode. P2.04: pad 0xBC, GPIO0_46, PRU1 GPI1 (mode 3), PRU0 GPO9 (mode 5)
w(3, "firmware", "hubba-probe1b.out"); w(3, "state", "start"); time.sleep(0.2)
old = struct.unpack_from("<I", pad, 0xBC)[0]
for mode, name in ((3, "PRU1 GPI1"), (2, "PRU1 GPO1"), (5, "PRU0 GPO9"), (6, "PRU0 GPI9"), (7, "GPIO")):
    got = []
    for pull in (0x00060000, 0x00040000):
        struct.pack_into("<I", pad, 0xBC, 0x00200000 | pull | mode); time.sleep(0.02)
        got.append(struct.unpack_from("<I", sh, 0x40)[0] >> 1 & 1)
    print("pad in mode %d (%s): PRU1 input bit 1 reads %d pulled up, %d pulled down" % (mode, name, got[0], got[1]))
struct.pack_into("<I", pad, 0xBC, old)
print("PRU1 loop count", struct.unpack_from("<I", sh, 0x44)[0])
w(3, "state", "stop")
