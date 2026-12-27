#!/usr/bin/env python3
"""Hand Hubba a knob.py line from the board's side, while a serial monitor on the computer
holds the USB port: the bytes are put into /dev/ttyGS0's input as if the computer had sent
them (TIOCSTI, root only). The answer goes to the computer's monitor, not here."""
import fcntl, os, sys, termios
fd = os.open("/dev/ttyGS0", os.O_RDWR | os.O_NOCTTY | os.O_NONBLOCK)
for line in sys.argv[1:]:
    for b in b"\x03" + line.encode() + b"\n":
        fcntl.ioctl(fd, termios.TIOCSTI, bytes([b]))
