#!/usr/bin/env python3
"""Stream raw video frames from stdin to the Hubba panel over USB serial.

Close the serial monitor first: only one program can hold the port.

  ffmpeg -nostdin -re -i clip.mp4 -vf "fps=30,scale=160:135:force_original_aspect_ratio=increase,crop=160:135:exact=1" \
         -f rawvideo -pix_fmt yuvj420p - | python3 tools/send_video.py [port] [--budget BYTES]

While it runs, + and - change the panel's brightness; the new level is saved in the panel
when you stop.

Frames are 160x135 planar YUV 4:2:0, full range (ffmpeg's yuvj420p). USB is the slow link,
so only rows that changed are sent, and no frame may cost more than --budget bytes: when
more than that has changed, the rows that have waited longest go first and the rest follow
in the next frame. With the default budget a picture that is moving everywhere is refreshed
in two interleaved halves, like interlaced TV, at twice the frame rate; once it stops moving
the panel catches up and holds exactly the picture sent. --budget 0 sends every changed row
every time.

On the wire: 0x01 "HUR", a 16-bit row count, then for each row its 16-bit number and its
bytes; the firmware answers 0x06 when it is ready for the next frame. 0x03 "name=value\\n"
sets a menu item and 0x02 asks for a report.
Needs pyserial.
"""
import argparse
import atexit
import struct
import sys
import threading
import time
import zlib

import serial
import serial.tools.list_ports

W, H = 160, 135
# (offset, length) of every row: 135 Y rows, then 68 U rows and 68 V rows at half width
ROWS = [(r * W, W) for r in range(H)] + [(W * H + r * (W // 2), W // 2) for r in range(2 * ((H + 1) // 2))]
FRAME = W * H + 2 * (W // 2) * ((H + 1) // 2)

parser = argparse.ArgumentParser(description="Stream yuvj420p 160x135 frames from stdin to the Hubba panel.")
parser.add_argument("port", nargs="?", help="serial port (default: the only usbmodem port)")
parser.add_argument("--budget", type=int, default=17000, help="most bytes to send per frame; 0 for no limit (default 17000)")
parser.add_argument("--boot-image", action="store_true", help="send one frame, store it in the panel and make it the saved pattern")
args = parser.parse_args()

port = args.port
if not port:
    ports = [p.device for p in serial.tools.list_ports.comports() if "usbmodem" in p.device]
    if len(ports) != 1:
        sys.exit(f"give the port as an argument; found {ports or 'no usbmodem ports'}")
    port = ports[0]

link = serial.Serial(port, 115200, timeout=3)
time.sleep(0.5)
link.reset_input_buffer()  # drop the menu page the firmware draws when the port opens


def report():  # where the last frame's time went, the brightness, and a checksum of the frame the panel holds
    link.reset_input_buffer()
    link.write(b"\x02")
    while raw := link.readline():  # skip anything else in the pipe, such as the menu page
        line = raw.decode(errors="replace").strip()
        if "receive " in line:
            return line[line.index("receive "):]
    return ""


def answered():  # the panel's reply to a command: 0x06 yes, 0x15 no; other bytes are the menu page
    while byte := link.read(1):
        if byte in b"\x06\x15":
            return byte == b"\x06"
    return False


first = report()
level = started_at = int(first.split("level ")[1].split(",")[0]) if "level " in first else 4096

newest, read, ended = None, 0, False
wanted = []  # brightness steps asked for at the keyboard
changed = threading.Condition()


def reader():  # keeps only the newest whole frame from stdin
    global newest, read, ended
    while len(frame := sys.stdin.buffer.read(FRAME)) == FRAME:
        with changed:
            newest, read = frame, read + 1
            changed.notify()
    with changed:
        ended = True
        changed.notify()


def keys():  # + and - from the terminal, which is not stdin: that is the video
    try:
        import termios
        import tty
        terminal = open("/dev/tty", "rb", buffering=0)
        before = termios.tcgetattr(terminal)
    except Exception:
        return  # no terminal, so no live keys
    tty.setcbreak(terminal)
    atexit.register(termios.tcsetattr, terminal, termios.TCSADRAIN, before)
    print("+ and - change brightness", file=sys.stderr)
    while key := terminal.read(1):
        if key in b"+=-_":
            with changed:
                wanted.append(1 if key in b"+=" else -1)
                changed.notify()


threading.Thread(target=reader, daemon=True).start()
threading.Thread(target=keys, daemon=True).start()

shown = None               # what the panel holds, row for row
waited = [0] * len(ROWS)   # frames each row has been different from the panel's copy
field = 0                  # which interleaved half goes first when rows have waited equally long
sent = still = rows_sent = 0
start = time.time()
try:
    while True:
        with changed:
            changed.wait_for(lambda: newest is not None or ended or wanted)
            steps = sum(wanted)
            wanted.clear()
            frame, newest = newest, None
        if steps:
            level = max(16, min(65535, round(level * 1.25 ** steps)))
            link.write(b"\x03level=%d\n" % level)
            if not answered():
                sys.exit("\nthe panel did not accept the brightness change")
        if frame is None:
            if ended and not steps:
                break
            continue

        if shown is None:  # the first frame goes whole, so both ends start from the same picture
            shown, rows = bytearray(FRAME), list(range(len(ROWS)))
        else:
            differ = [i for i, (at, n) in enumerate(ROWS) if frame[at:at + n] != shown[at:at + n]]
            if not differ:
                still += 1
                continue
            differ.sort(key=lambda i: (-waited[i], (i ^ field) & 1, i))
            rows, size = [], 0
            for i in differ:
                size += 2 + ROWS[i][1]
                if rows and args.budget and size > args.budget:
                    break
                rows.append(i)
            for i in differ:
                waited[i] += 1
            field ^= 1

        link.write(b"\x01HUR" + struct.pack("<H", len(rows))
                   + b"".join(struct.pack("<H", i) + frame[ROWS[i][0]:ROWS[i][0] + ROWS[i][1]] for i in rows))
        if not link.read_until(b"\x06").endswith(b"\x06"):
            sys.exit("\nno answer from the panel: is the firmware running, and the monitor closed?")
        for i in rows:
            at, n = ROWS[i]
            shown[at:at + n], waited[i] = frame[at:at + n], 0
        sent, rows_sent = sent + 1, rows_sent + len(rows)
        if args.boot_image:
            link.write(b"\x03boot image\n")
            print("stored: it is one stop in the boot cycle, or every start with boot cycle off" if answered()
                  else "the panel could not store the picture", file=sys.stderr)
            break
        print(f"\r{sent} sent ({rows_sent / sent:.0f} of {len(ROWS)} rows each), {still} unchanged, "
              f"{read - sent - still} dropped, {sent / (time.time() - start):.1f} per second, brightness {level} ",
              end="", file=sys.stderr)
except KeyboardInterrupt:
    time.sleep(0.4)  # let the firmware give up on a frame cut off mid-way
finally:
    if sent == 0 and still == 0:
        print(f"\nno whole frame arrived: each must be exactly {FRAME} bytes of 160x135 yuvj420p. "
              "If ffmpeg crops, give crop exact=1, or it rounds 135 down to 134.", file=sys.stderr)
    last = report()
    print("\n" + last, file=sys.stderr)
    if shown is not None and last:
        same = last.endswith(f"{zlib.adler32(bytes(shown)):08x}")
        print("the panel holds exactly what was sent" if same else "MISMATCH: the panel's picture differs from what was sent", file=sys.stderr)
    if level != started_at:
        link.write(b"\x03save\n")
        print("brightness saved in the panel" if answered() else "the panel did not save the brightness", file=sys.stderr)
