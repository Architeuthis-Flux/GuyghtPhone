# How much of the PRUs' shared RAM and data RAM holds what is written (the first 32 KB of the shared RAM).
import mmap, os, struct
f = os.open("/dev/mem", os.O_RDWR | os.O_SYNC)
for base, size, name in ((0x30050000, 0x10000, "shared"), (0x30040000, 0x2000, "data0"), (0x30042000, 0x2000, "data1")):
    m = mmap.mmap(f, size, offset=base)
    n = size // 4
    for i in range(n): struct.pack_into("<I", m, i * 4, 0xA5000000 | i * 4)
    bad = [i * 4 for i in range(n) if struct.unpack_from("<I", m, i * 4)[0] != (0xA5000000 | i * 4)]
    print(name, "size 0x%x:" % size, "all words hold their own value" if not bad else "first wrong at 0x%x, %d wrong; value there %08x" % (bad[0], len(bad), struct.unpack_from("<I", m, bad[0])[0]))
    if bad:
        # runs of good/bad
        good = sorted(set(range(0, size, 4)) - set(bad)); 
        print("  good range 0x%x..0x%x (%d words)" % (good[0], good[-1], len(good)))
        for a in (bad[0], bad[len(bad)//2], bad[-1]): print("  at 0x%x reads %08x" % (a, struct.unpack_from("<I", m, a)[0]))
    for i in range(n): struct.pack_into("<I", m, i * 4, 0)
