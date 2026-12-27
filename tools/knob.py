#!/usr/bin/env python3
"""Read and set the Hubba panel's knobs from the computer, over USB serial.

  python3 tools/knob.py                         every item: its value, range, default, what it does
  python3 tools/knob.py heat                    only the lines that mention "heat"
  python3 tools/knob.py heat=40 speed=0.5       set them, by the names the menu shows
  python3 tools/knob.py "pot sets=white"        give the slide pot another knob ("pot=white" too)
  python3 tools/knob.py "white@patchwork=120"   a spirals knob of another pattern than the one showing
  python3 tools/knob.py "pattern=life" afresh   show a pattern; start it again
  python3 tools/knob.py --save heat=40          ...and keep everything for the next start (it says what it kept)
  python3 tools/knob.py defaults                every knob of the knob pages back to its default
  python3 tools/knob.py controls                what the encoder's and the buttons' pins read (for wiring them)

Presets: a picture (the pattern, the speed, and every knob that shapes a picture) kept under
a number on the board, or as a small text file here. The numbers go from 1 to one past the
last that holds anything: there is always a free one at the end.

  python3 tools/knob.py --presets               what each holds, and which number is the free one
  python3 tools/knob.py --preset-save 3         keep the picture showing in preset 3 (written over, if it held one)
  python3 tools/knob.py --preset-save new       ...or in the free one at the end, whatever its number
  python3 tools/knob.py --preset-load 3         bring it back
  python3 tools/knob.py --export calm.txt       the picture showing, into a file (edit it, keep it, pass it on)
  python3 tools/knob.py --import calm.txt       show a file's picture
  python3 tools/knob.py --import calm.txt --preset-save 4      ...and keep it on the board

A preset never holds brightness, gain, gamma or anything of the pots: loading one leaves
those as they are, and a file that names them has those lines refused.

Close the serial monitor first: only one program can hold the port.

A value is written the way the menu shows it: a number ("speed=0.5", "life born=36"), or a
word where the menu has one ("look=square mazes", "white=wanders", "restart after=never").
Setting a knob the pot is on takes it from the pot until the pot is moved.

On the wire: 0x03, the line, a newline; the firmware answers 0x06, or 0x15 if it made no
sense. "list", "dump", "preset list" and "controls" are answered with the text first, and
"save", "preset save" and "preset load" with a line saying what was kept or what went wrong.
Needs pyserial.
"""
import argparse
import sys
import time

import serial
import serial.tools.list_ports

parser = argparse.ArgumentParser(description="Read and set the Hubba panel's knobs.")
parser.add_argument("what", nargs="*", help='name=value to set, a command (afresh, save), or a word to look for in the list')
parser.add_argument("--port", help="serial port (default: the only usbmodem port)")
parser.add_argument("--save", action="store_true", help="keep all settings for the next start (the panel blinks)")
parser.add_argument("--presets", action="store_true", help="say what each of the board's presets holds, and which number is free")
parser.add_argument("--preset-save", metavar="N", help="keep the picture showing in preset N, or in the free one at the end: new (the panel blinks)")
parser.add_argument("--preset-load", type=int, metavar="N", help="show preset N")
parser.add_argument("--export", metavar="FILE", help="write the picture showing to a text file")
parser.add_argument("--import", dest="import_file", metavar="FILE", help="show the picture in a file written by --export")
args = parser.parse_args()

COMMANDS = ("afresh", "save", "list", "defaults", "dump", "controls")  # a bare word that is none of these is something to look for in the list
TEXT_FIRST = ("list", "dump", "preset list", "controls")  # commands whose answer is text
picture = None
if args.import_file:  # read it before the port is opened: a wrong file name should cost nothing
    with open(args.import_file) as f:
        picture = [line.strip() for line in f if line.strip() and not line.lstrip().startswith("#")]

port = args.port
if not port:
    ports = [p.device for p in serial.tools.list_ports.comports() if "usbmodem" in p.device]
    if len(ports) != 1:
        sys.exit(f"give the port with --port; found {ports or 'no usbmodem ports'}")
    port = ports[0]

link = serial.Serial(port, 115200, timeout=3)
time.sleep(0.5)  # the firmware draws its menu page when the port opens: let it finish
link.reset_input_buffer()


def send(line):
    """One command. Returns (accepted, the text that came before the answer)."""
    link.write(b"\x03" + line.encode() + b"\n")
    text = bytearray()
    while byte := link.read(1):
        if byte in b"\x06\x15":
            return byte == b"\x06", text.decode(errors="replace")
        text += byte
    sys.exit("no answer from the panel: is this firmware on it, and the monitor closed?")


sets = [w for w in args.what if "=" in w or w in COMMANDS or w.startswith("preset ")]
words = [w for w in args.what if w not in sets]
failed = False
done = bool(sets) or args.save
if args.preset_load is not None:  # first the picture (a preset, then a file), then what the command line changes in it
    done = True
    ok, text = send(f"preset load {args.preset_load}")
    print(text.strip() or f"preset {args.preset_load}: {'loaded' if ok else 'NOT LOADED (it is empty, or there is no such preset)'}")
    failed |= not ok
if picture is not None:
    done = True
    ok, _ = send("preset begin")
    if not ok:
        sys.exit("the panel does not know presets: is this firmware on it?")
    refused = [line for line in picture if not send("preset " + line)[0]]
    send("preset end")
    print(f"{args.import_file}: {len(picture) - len(refused)} lines taken")
    for line in refused:
        print(f"  NOT TAKEN: {line}  (not a knob of this build, a value it cannot have, or not part of a picture)")
    failed |= bool(refused)
for line in sets + (["save"] if args.save else []):
    ok, text = send(line)
    if text:  # the answers that come as text, and what a save says it kept
        print(text.replace("\r", ""), end="" if text.endswith("\n") else "\n")
    if line == "save" or line.startswith("preset save") or line.startswith("preset load"):
        print(f"{line}: {'ok' if ok else 'IT DID NOT WORK' + ('' if text else ' (is this firmware on it?)')}")
    else:
        print(f"{line}: {'ok' if ok else 'NOT TAKEN (no such item, a value it cannot have, or one that needs Enter at the menu)'}")
    failed |= not ok
if args.preset_save is not None:
    done = True
    ok, text = send(f"preset save {args.preset_save}")
    print(text.strip() or f"preset {args.preset_save}: {'saved' if ok else 'NOT SAVED'}")
    if not ok and not text:
        print("  (a firmware older than 2026-11-29 has nine presets, 1 to 9, and does not know \"new\")")
    failed |= not ok
if args.export:
    done = True
    ok, text = send("dump")
    if not ok:
        sys.exit("the panel would not give its picture: is this firmware on it?")
    with open(args.export, "w") as f:
        f.write("# A Hubba picture: the pattern, the speed, and the knobs that are not at their defaults.\n")
        f.write("# Show it with: python3 tools/knob.py --import " + args.export + "\n")
        f.write(text.replace("\r", ""))
    print(f"{args.export}: {len(text.splitlines())} lines")
if args.presets:
    done = True
    ok, text = send("preset list")
    print(text.replace("\r", "") if ok else "the panel does not know presets: is this firmware on it?", end="" if ok else "\n")
    failed |= not ok
if words or not done:
    ok, text = send("list")
    if not ok:
        sys.exit("the panel would not list its knobs: is this firmware on it?")
    for line in text.splitlines():
        if all(w.lower() in line.lower() for w in words):
            print(line)
sys.exit(1 if failed else 0)
