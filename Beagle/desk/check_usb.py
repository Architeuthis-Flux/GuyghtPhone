#!/usr/bin/env python3
"""Is a USB mouse and keyboard on the board's host port passed on to the desktop? With none
plugged in: this makes one of software (the kernel's uinput), moves it, clicks, types an
"a", and looks for the pointer to move and the key to arrive in a window of its own.
As root on the board, with the desktop running:   sudo DISPLAY=:0 python3 desk/check_usb.py"""
import fcntl, os, struct, sys, time
from Xlib import X, display

UI_SET_EVBIT, UI_SET_KEYBIT, UI_SET_RELBIT, UI_DEV_CREATE, UI_DEV_DESTROY = 0x40045564, 0x40045565, 0x40045566, 0x5501, 0x5502
fd = os.open("/dev/uinput", os.O_WRONLY | os.O_NONBLOCK)
for kind in (1, 2):  # keys and buttons; movement
    fcntl.ioctl(fd, UI_SET_EVBIT, kind)
for code in (0x110, 0x111, 30):  # left, right, the A key
    fcntl.ioctl(fd, UI_SET_KEYBIT, code)
for axis in (0, 1):
    fcntl.ioctl(fd, UI_SET_RELBIT, axis)
os.write(fd, struct.pack("80sHHHHI", b"Hubba check: a made-up mouse and keyboard", 3, 1, 1, 1, 0) + bytes(4 * 64 * 4))
fcntl.ioctl(fd, UI_DEV_CREATE)


def emit(*events):
    for kind, code, value in events + ((0, 0, 0),):
        os.write(fd, struct.pack("llHHi", 0, 0, kind, code, value))
    time.sleep(0.3)


d = display.Display()
root = d.screen().root
win = root.create_window(10, 30, 40, 30, 0, d.screen().root_depth, X.InputOutput, X.CopyFromParent, override_redirect=True, event_mask=X.KeyPressMask | X.ButtonPressMask)
win.map()
d.sync()
win.set_input_focus(X.RevertToParent, X.CurrentTime)
d.sync()
time.sleep(3)  # the desktop looks for new devices every two seconds
mouse = float(os.environ.get("DESK_MOUSE", "4"))
failed = 0


def check(ok, what):
    global failed
    print("  ok   " if ok else "  FAIL ", what)
    failed += not ok


emit((2, 0, -4000), (2, 1, -4000))  # into the top left corner, wherever it was
emit((2, 0, int(30 * mouse)), (2, 1, int(45 * mouse)))
p = root.query_pointer()
check((p.root_x, p.root_y) == (30, 45), f"moved {int(30 * mouse)} and {int(45 * mouse)} counts from the corner, the pointer is at ({p.root_x}, {p.root_y}): (30, 45) expected")
emit((1, 0x110, 1))
emit((1, 0x110, 0))
emit((1, 30, 1))
emit((1, 30, 0))
d.sync()
seen = []
while d.pending_events():
    e = d.next_event()
    seen.append((e.type, e.detail))
check((X.ButtonPress, 1) in seen, "its left button is a click of button 1 in the window under the pointer")
check((X.KeyPress, 38) in seen, "its A key arrives as key 38 (a)")
fcntl.ioctl(fd, UI_DEV_DESTROY)
win.destroy()
d.sync()
print("FAILED" if failed else "A USB mouse and keyboard reach the desktop.")
sys.exit(failed != 0)
