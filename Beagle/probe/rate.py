#!/usr/bin/env python3
"""How fast the running Hubba makes frames, and how steadily (root): reads its generation
count and frame timings out of its memory ten times a second without stopping it, and its
status file every two seconds.  rate.py [seconds]"""
import re, struct, subprocess, sys, time
secs = float(sys.argv[1]) if len(sys.argv) > 1 else 20
pid = subprocess.check_output(["pidof", "hubba"]).split()[0].decode()
exe = subprocess.check_output(["readlink", f"/proc/{pid}/exe"]).decode().strip()
base = int(next(l for l in open(f"/proc/{pid}/maps") if l.rstrip().endswith(exe)).split("-")[0], 16)
syms = {p[2]: int(p[0], 16) for p in (l.split() for l in subprocess.check_output(["nm", "-C", exe]).decode().splitlines()) if len(p) == 3 and len(p[0]) == 16}
m = open(f"/proc/{pid}/mem", "rb", buffering=0)
def rd(name):
    m.seek(base + syms[name])
    return struct.unpack("<I", m.read(4))[0]
def status():
    s = open("/tmp/hubba-status").read()
    f = lambda pat: float(re.search(pat, s).group(1))
    return s.splitlines()[0], int(f(r"ran dry (\d+)")), f(r"kept from it for ([\d.]+) ms"), f(r"longest since the last report ([\d.]+) us"), f(r"was ([\d.]+) ms late")
time.sleep(4.5)  # (starting this program is itself a disturbance: let two status reports go by)
line, dry0, *_ = status()
print(line)
print("pattern", rd("menu::pattern"), "level", rd("menu::level"), "speed", rd("menu::speed"))
gens = span = 0.0
frame, load, enc, away, park, late = [], [], [], [], [], []
t0 = time.monotonic(); a0 = rd("ca::age"); end = t0 + secs; seen = ""
while time.monotonic() < end:
    time.sleep(0.1)
    t1 = time.monotonic(); a1 = rd("ca::age")
    if a1 >= a0: gens += a1 - a0; span += t1 - t0   # (a restart of the pattern sets the count back: leave that step out)
    t0, a0 = t1, a1
    frame.append(rd("frame_ms")); load.append(rd("load_us") / 1e3); enc.append(rd("encode_us") / 1e3)
    st = status()
    if st[1:] != seen: seen = st[1:]; dry1 = st[1]; away.append(st[2]); park.append(st[3]); late.append(st[4])
avg = lambda v: sum(v) / len(v)
print(f"  {1000 / avg(frame):.1f} frames a second: frame to frame {avg(frame):.2f} ms on average ({min(frame)} to {max(frame)}); {gens / span:.0f} generations a second")
print(f"  load and swap {avg(load):.2f} ms ({min(load):.2f} to {max(load):.2f}), encode {avg(enc):.2f} ms")
print(f"  in {secs:.0f} s: ring ran dry {dry1 - dry0} times; sender kept away {max(away):.2f} ms at most; scan parked {max(park):.0f} us at most (typical {sorted(park)[len(park) // 2]:.0f}); timer {max(late):.2f} ms late at most")
