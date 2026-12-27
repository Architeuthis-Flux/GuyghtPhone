# Runs costs.asm on PRU0 and prints what each instruction cost. Build costs.asm the way ../Makefile builds
# the firmwares, copy the result to /lib/firmware/hubba-probe.out, then run this as root on the board.
import mmap, os, struct, time, sys
f = os.open("/dev/mem", os.O_RDWR | os.O_SYNC)
d0 = mmap.mmap(f, 0x2000, offset=0x30040000)
c0 = mmap.mmap(f, 0x1000, offset=0x30062000)
import glob  # PRU0 by name: the kernel's number for it is only the order the drivers came in (2, or 0 when Hubba's service loaded its driver first)
rp = next(d for d in glob.glob("/sys/class/remoteproc/remoteproc*") if open(d + "/name").read().strip() == "30074000.pru") + "/"
def w(n, v): open(rp + n, "w").write(v)
if open(rp + "state").read().strip() == "running": w("state", "stop")
struct.pack_into("<16I", d0, 0, *([0] * 16))
w("firmware", "hubba-probe.out"); w("state", "start")
time.sleep(0.3)
r = struct.unpack_from("<16I", d0, 0)
names = ["empty", "sub+qbne", "hw loop of 1", "+lbbo 1 shared", "+lbbo 4 shared", "+lbbo 1 own", "+sbbo 4 shared", "+xor r30.b0", "hw loop with jmp", "+lbbo 1 shared, moving", "hw loop: lbbo, add, out", "computed jmp"]
print("marker %x, r30 read back %x" % (r[15], r[12]))
for i, n in enumerate(names): print("%-26s %6d cycles for 1000 = %.3f each over the empty one" % (n, r[i], (r[i] - r[0]) / 1000))
a = struct.unpack_from("<I", c0, 0xC)[0]; t = time.monotonic(); time.sleep(1.0)
b = struct.unpack_from("<I", c0, 0xC)[0]; t = time.monotonic() - t
print("cycle counter: %.3f MHz" % (((b - a) & 0xffffffff) / t / 1e6))
w("state", "stop")
