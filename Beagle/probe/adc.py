# The ADC's read time, and that a pad's own pulls swing an open analog pin from rail to rail.
import mmap, os, struct, time
f = os.open("/dev/mem", os.O_RDWR | os.O_SYNC)
pad = mmap.mmap(f, 0x1000, offset=0xF4000)
def rd(o): return struct.unpack_from("<I", pad, o)[0]
def wr(o, v): struct.pack_into("<I", pad, o, v)
def adc(n): return int(open("/sys/bus/iio/devices/iio:device0/in_voltage%d_raw" % n).read())
for name, o in (("P1.19", 0x17C), ("P1.21", 0x190), ("P2.04", 0xBC), ("P2.32", 0xE8), ("P2.22", 0x100), ("P2.35", 0xDC), ("P2.02", 0xB8)):
    print(name, hex(o), hex(rd(o)))
t = time.time()
for i in range(50): adc(0)
print("one ADC read: %.2f ms" % ((time.time() - t) * 20))
# pad bits: 16 PULLUDEN (0 = pull enabled), 17 PULLTYPESEL (1 = up), 18 RXACTIVE
for ain, o in ((0, 0x17C), (1, 0x190)):
    old = rd(o)
    print("AIN%d as found: %d" % (ain, adc(ain)))
    for what, v in (("pull up", 0x00060007), ("pull down", 0x00040007), ("no pull", 0x00050007)):
        wr(o, v)
        a = adc(ain); time.sleep(0.05); b = adc(ain)
        print("  %-9s at once %4d, 50 ms later %4d  (%.0f mV)" % (what, a, b, b * 0.805664))
    wr(o, old)
