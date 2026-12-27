#!/usr/bin/python3
# Claude's: the numbers of a firstrun-LABEL.txt, one line a figure.   firstrun_sum.py FILE...
import re, sys, statistics as st
def nums(pat, text): return [float(x) for x in re.findall(pat, text)]
def row(name, v, unit=''):
    if not v: print(f'  {name:34s} (no such line)'); return
    print(f'  {name:34s} {min(v):g} to {max(v):g}, median {st.median(v):g} {unit} ({len(v)} reports)')
for f in sys.argv[1:]:
    t = open(f).read(); print(f); print(' ', t.splitlines()[0][:150])
    row('park, the last', nums(r'park   the last ([\d.]+) us', t), 'us')
    row('park, the longest', nums(r'the longest since the last report ([\d.]+) us', t), 'us')
    dry = nums(r'ran dry (\d+) times', t); print(f'  ran dry                            {dry[0]:g} at the start, {dry[-1]:g} at the end' if dry else '  ran dry (no line)')
    row('sender kept from the ring', nums(r'kept from it for ([\d.]+) ms', t), 'ms')
    row('encode', nums(r'encode ([\d.]+) ms', t), 'ms')
    row('load and swap', nums(r'load and swap ([\d.]+) ms', t), 'ms')
    row('frame to frame', nums(r'frame to frame ([\d.]+) ms', t), 'ms')
    row('timer late', nums(r'was ([\d.]+) ms late', t), 'ms')
    row('passes a second', nums(r'(\d+) passes a second', t))
    row('pictures in the last second', nums(r'(\d+) pictures in the last second', t))
    row('rate allowed', nums(r'(\d+) a second at the most', t))
    for l in sorted(set(re.findall(r'^sleep .*$', t, re.M)))[:3]: print('  ', l[:190])
    row('sleep: share asleep', nums(r'sleep  the pass thread (\d+) %', t), '%')
    i = t.find('=== b2b'); print(t[i:] if i >= 0 else '  (no end part)')
