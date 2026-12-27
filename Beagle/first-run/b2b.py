#!/usr/bin/env python3
# Claude's: two all-but-black pixels cycling through sixteen shades as fast as X takes them, for N seconds, in a
# 2x1 window of its own at the bottom left of :0 (gone at the end). It makes every look of Hubba's see a change,
# so the pictures come back to back (HANDOFF: "test under back-to-back pictures").   b2b.py SECONDS
import sys, time
from Xlib import X, display
d = display.Display(':0'); s = d.screen()
w = s.root.create_window(0, s.height_in_pixels - 1, 2, 1, 0, s.root_depth, X.InputOutput, X.CopyFromParent,
                         override_redirect=1, background_pixel=0)
w.map(); gc = w.create_gc()
end = time.time() + float(sys.argv[1]); i = 0
try:
    while time.time() < end:
        i += 1
        gc.change(foreground=i % 16); w.point(gc, 0, 0)
        gc.change(foreground=((i + 8) % 16) << 8); w.point(gc, 1, 0)
        d.sync()
finally:
    w.destroy(); d.sync()
print(i, 'changes')
