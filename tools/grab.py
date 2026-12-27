#!/usr/bin/env python3
"""Save what the Hubba panel is showing as a PNG, read back from the panel over USB serial.

  python3 tools/grab.py out.png [port] [--scale 4] [--frames 6 --every 2]

Close the serial monitor first, and stop tools/send_video.py or tools/monitor.sh: only one
program can hold the port.

The firmware answers byte 0x04 with "HFB" and its 160x135 framebuffer, 3 bytes a pixel. That
is the picture before brightness and gamma, so it shows what is drawn, not how bright the LEDs
are. The chip test pattern is not drawn in the framebuffer and does not show up here.

With --frames the pictures are put side by side, --every seconds apart, oldest on the left.
Needs pyserial.
"""
import argparse
import struct
import sys
import time
import zlib

import serial
import serial.tools.list_ports

W, H = 160, 135

parser = argparse.ArgumentParser(description="Save the Hubba panel's picture as a PNG.")
parser.add_argument("out", help="the PNG to write")
parser.add_argument("port", nargs="?", help="serial port (default: the only usbmodem port)")
parser.add_argument("--scale", type=int, default=4, help="screen pixels per panel pixel (default 4)")
parser.add_argument("--frames", type=int, default=1, help="how many pictures to take (default 1)")
parser.add_argument("--every", type=float, default=2, help="seconds between pictures (default 2)")
args = parser.parse_args()

port = args.port
if not port:
    ports = [p.device for p in serial.tools.list_ports.comports() if "usbmodem" in p.device]
    if len(ports) != 1:
        sys.exit(f"give the port as an argument; found {ports or 'no usbmodem ports'}")
    port = ports[0]

link = serial.Serial(port, 115200, timeout=3)
time.sleep(0.5)  # the firmware draws its menu page when the port opens: let it finish


def grab():
    link.reset_input_buffer()
    link.write(b"\x04")
    if not link.read_until(b"HFB").endswith(b"HFB"):
        sys.exit("no answer from the panel: is this firmware on it, and the monitor closed?")
    picture = link.read(W * H * 3)
    if len(picture) != W * H * 3:
        sys.exit(f"the picture was cut short: {len(picture)} of {W * H * 3} bytes")
    return picture


frames = []
for n in range(args.frames):
    if n:
        time.sleep(args.every)
    frames.append(grab())

# side by side with a dark gap between, each panel pixel a scale x scale square
s, gap = args.scale, b"\x20\x20\x20" * args.scale * 2
rows = []
for y in range(H):
    row = gap.join(
        b"".join(f[(y * W + x) * 3:(y * W + x) * 3 + 3] * s for x in range(W)) for f in frames
    )
    rows += [b"\x00" + row] * s  # each PNG row starts with its filter type: none


def chunk(tag, data):
    return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", zlib.crc32(tag + data))


width = (len(rows[0]) - 1) // 3
with open(args.out, "wb") as out:
    out.write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, H * s, 8, 2, 0, 0, 0))
              + chunk(b"IDAT", zlib.compress(b"".join(rows))) + chunk(b"IEND", b""))
print(f"{args.out}: {len(frames)} picture{'s' if len(frames) > 1 else ''}, {width} x {H * s}")
