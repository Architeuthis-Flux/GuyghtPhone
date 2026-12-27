#!/usr/bin/env python3
"""The panel's desktop from this computer (the PocketBeagle build: Beagle/desk/README.md).

  python3 tools/desk.py [port]

opens a page in the browser that shows what the panel shows, and sends the mouse and the
keys over it to the desktop on the panel, through the board's USB serial port. Close the
serial monitor first: only one program can hold the port. Ctrl-C stops it.

  --top left|right    which edge of the panel is the top of the screen (the desktop's setting; left)
  --http 8135         the page's port on this computer
  --no-open           do not open the browser
  --send "m 60 80;b 1 1;b 1 0"   send these events and stop (no page)
  --grab out.png      save what the panel shows, the way up the desktop is, and stop
  --line "desk off"   send Hubba a line (as tools/knob.py does) and stop: "desk on", "desk off"

Events (Beagle/desk/deskd.py): m X Y the pointer; b N 1|0 a button down or up; k NAME 1|0 a
key, by its X name or 0x and its number. On the wire each line is 0x03, "hid ", the events,
a newline, answered with 0x06; the picture is the answer to byte 0x04, as tools/grab.py.

While Hubba's patterns have the panel (the Hubba icon), the keys work Hubba: the page lists
them, and Testolomew's.
Needs pyserial.
"""
import argparse
import struct
import sys
import threading
import time
import webbrowser
import zlib
from http.server import BaseHTTPRequestHandler, ThreadingHTTPServer

import serial
import serial.tools.list_ports

W, H = 160, 135  # the panel, as the patterns see it
SW, SH = H, W  # the screen: the panel on its side

parser = argparse.ArgumentParser(description="The Hubba panel's desktop, from this computer.")
parser.add_argument("port", nargs="?", help="serial port (default: the only usbmodem port)")
parser.add_argument("--top", choices=["left", "right"], default="left")
parser.add_argument("--http", type=int, default=8135)
parser.add_argument("--no-open", action="store_true")
parser.add_argument("--send")
parser.add_argument("--grab")
parser.add_argument("--line")
args = parser.parse_args()

port = args.port
if not port:
    ports = [p.device for p in serial.tools.list_ports.comports() if "usbmodem" in p.device]
    if len(ports) != 1:
        sys.exit(f"give the port as an argument; found {ports or 'no usbmodem ports'}")
    port = ports[0]
link = serial.Serial(port, 115200, timeout=1)
time.sleep(0.5)  # Hubba draws its menu page when the port opens: let it finish
lock = threading.Lock()


def line(text):  # a line for Hubba; True if it was taken
    with lock:
        link.write(b"\x03" + text.encode() + b"\n")
        for _ in range(4096):  # (past whatever else was on its way)
            answer = link.read(1)
            if answer in (b"\x06", b"\x15", b""):
                return answer == b"\x06"
    return False


def send(events):  # "m 1 2;b 1 1;..." in lines Hubba's 80-byte line buffer holds
    ok, batch = True, ""
    for event in [e.strip() for e in events.split(";") if e.strip()]:
        if batch and len(batch) + 1 + len(event) > 70:
            ok, batch = line("hid " + batch) and ok, ""
        batch = batch + ";" + event if batch else event
    return (line("hid " + batch) if batch else True) and ok


def grab():  # -> the screen's rows, top first, RGB: the panel's picture turned the way the desktop is
    with lock:
        link.reset_input_buffer()
        link.write(b"\x04")
        if not link.read_until(b"HFB").endswith(b"HFB"):
            return None
        fb = link.read(W * H * 3)
    if len(fb) != W * H * 3:
        return None
    # The desktop is dimmed to its brightness budget on its way to the panel (Beagle/desk.h):
    # shown here at full again, by the brightest value in it (three times at the most)
    gain = min(3.0, 255 / max(max(fb), 1))
    if gain > 1.02:
        fb = bytes(min(255, int(v * gain + 0.5)) for v in fb)
    rows = []
    for sy in range(SH):
        row = bytearray()
        for sx in range(SW):
            at = ((SW - 1 - sx) * W + sy if args.top == "left" else sx * W + (SH - 1 - sy)) * 3
            row += fb[at : at + 3]
        rows.append(bytes(row))
    return rows


def png(rows, scale=1):
    def chunk(kind, data):
        return struct.pack(">I", len(data)) + kind + data + struct.pack(">I", zlib.crc32(kind + data))

    wide = [b"".join(row[i : i + 3] * scale for i in range(0, len(row), 3)) for row in rows]
    raw = b"".join(b"\x00" + row for row in wide for _ in range(scale))
    return b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", SW * scale, SH * scale, 8, 2, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 1)) + chunk(b"IEND", b"")


PAGE = """<!doctype html><meta charset=utf-8><title>Hubba desktop</title>
<style>body{background:#222;color:#bbb;font:13px system-ui;margin:12px}
#all{display:flex;gap:24px;justify-content:center;align-items:flex-start;flex-wrap:wrap}
canvas{width:540px;height:640px;image-rendering:pixelated;cursor:none;outline:none;border:1px solid #555}
canvas:focus{border-color:#6af}
#keys{max-width:330px;text-align:left}
h3{margin:14px 0 4px;color:#eee;font-size:13px} h3:first-child{margin-top:0}
table{border-collapse:collapse} td{padding:2px 10px 2px 0;vertical-align:top}
td:first-child{white-space:nowrap}
kbd{background:#3a3a3a;border:1px solid #666;border-radius:3px;padding:0 4px;font:12px ui-monospace,monospace;color:#eee}
p{margin:6px 0}</style>
<div id=all>
<div><canvas id=c width=135 height=160 tabindex=0></canvas>
<p>Click the picture, then the mouse and keys go to the panel. <span id=s></span></p></div>
<div id=keys>
<h3>The desktop</h3>
<table>
<tr><td>Click a menu's name, then an item</td><td>the menus (not press and drag)</td></tr>
<tr><td>Double click an icon</td><td>starts it</td></tr>
<tr><td>Drag a title bar</td><td>moves a window; the box at its left closes it</td></tr>
<tr><td><b>Start</b> menu</td><td>what starts with the board</td></tr>
</table>
<h3>Hubba (its patterns have the panel)</h3>
<table>
<tr><td><kbd>Space</kbd> or a click</td><td>the next pattern</td></tr>
<tr><td><kbd>Enter</kbd> or <kbd>&rarr;</kbd></td><td>the knob pressed: opens the menu on the panel, takes hold of an item, lets it go</td></tr>
<tr><td><kbd>&uarr;</kbd> <kbd>&darr;</kbd></td><td>the knob turned: through the patterns, along the menu, or the held item's value</td></tr>
<tr><td><kbd>PgUp</kbd> <kbd>PgDn</kbd></td><td>ten clicks of the knob</td></tr>
<tr><td><kbd>Backspace</kbd> or <kbd>&larr;</kbd></td><td>back: lets go of the item, closes the menu</td></tr>
<tr><td><kbd>Esc</kbd> or a right click</td><td>the desktop again</td></tr>
</table>
<h3>Testolomew</h3>
<table>
<tr><td><kbd>&uarr;</kbd> <kbd>&darr;</kbd> <kbd>&larr;</kbd> <kbd>&rarr;</kbd></td><td>the nav stick</td></tr>
<tr><td><kbd>Enter</kbd></td><td>the stick pressed</td></tr>
<tr><td><kbd>A</kbd></td><td>button A. Held: the Settings menu</td></tr>
<tr><td><kbd>B</kbd></td><td>button B: back. Held: Home</td></tr>
<tr><td><kbd>R</kbd></td><td>the red button</td></tr>
<tr><td>Drag</td><td>the joystick (turns the 3D view)</td></tr>
<tr><td>Click</td><td>middle: the stick pressed; near an edge: the stick that way</td></tr>
<tr><td>Right button, wheel</td><td>button B; the slider</td></tr>
<tr><td><kbd>Esc</kbd></td><td>leaves it</td></tr>
</table>
<h3>Terminal</h3>
<table><tr><td>Type; <kbd>exit</kbd> or its close box</td><td>leaves it</td></tr></table>
</div></div>
<script>
const c = document.getElementById('c'), g = c.getContext('2d'), s = document.getElementById('s');
let queue = [], spot = null, frames = 0;
const NAMES = {Enter:'Return', Backspace:'BackSpace', Tab:'Tab', Escape:'Escape', ' ':'space', ArrowLeft:'Left', ArrowRight:'Right',
  ArrowUp:'Up', ArrowDown:'Down', Shift:'Shift_L', Control:'Control_L', Alt:'Alt_L', Meta:'Super_L', Delete:'Delete', Home:'Home',
  End:'End', PageUp:'Prior', PageDown:'Next', CapsLock:'Caps_Lock'};
function name(e) {
  if (NAMES[e.key]) return NAMES[e.key];
  if (/^F\\d+$/.test(e.key)) return e.key;
  if ([...e.key].length == 1) { const p = e.key.codePointAt(0); return '0x' + (p < 256 ? p : 0x1000000 + p).toString(16); }
  return null;
}
function key(e, down) {
  if (document.activeElement != c) return;
  e.preventDefault();
  const n = name(e);
  if (n && !e.repeat) queue.push('k ' + n + ' ' + down);
}
addEventListener('keydown', e => key(e, 1));
addEventListener('keyup', e => key(e, 0));
function at(e) { const r = c.getBoundingClientRect(); return [Math.max(0, Math.min(134, Math.floor((e.clientX - r.left) * 135 / r.width))), Math.max(0, Math.min(159, Math.floor((e.clientY - r.top) * 160 / r.height)))]; }
c.addEventListener('mousemove', e => { spot = at(e); });
c.addEventListener('mousedown', e => { c.focus(); e.preventDefault(); const p = at(e); queue.push('m ' + p[0] + ' ' + p[1], 'b ' + [1, 2, 3][e.button] + ' 1'); spot = null; });
addEventListener('mouseup', e => { if (document.activeElement == c) queue.push('b ' + [1, 2, 3][e.button] + ' 0'); });
c.addEventListener('contextmenu', e => e.preventDefault());
c.addEventListener('wheel', e => { e.preventDefault(); const n = e.deltaY < 0 ? 4 : 5; queue.push('b ' + n + ' 1', 'b ' + n + ' 0'); }, {passive: false});
async function pump() {  // the events, in order, thirty times a second at the most
  if (spot) { queue.push('m ' + spot[0] + ' ' + spot[1]); spot = null; }
  if (queue.length) { const body = queue.join(';'); queue = []; try { await fetch('/ev', {method: 'POST', body}); } catch (x) {} }
  setTimeout(pump, 33);
}
async function look() {  // the picture, some fifteen times a second (flat out it is 40, and 2.7 MB a second out of the board)
  try {
    const b = await (await fetch('/screen')).blob(), i = await createImageBitmap(b);
    g.drawImage(i, 0, 0); frames++;
  } catch (x) { s.textContent = 'no picture from the board'; }
  setTimeout(look, 50);
}
setInterval(() => { s.textContent = frames + ' pictures a second'; frames = 0; }, 1000);
pump(); look();
</script>"""


class Page(BaseHTTPRequestHandler):
    def answer(self, kind, body, code=200):
        self.send_response(code)
        self.send_header("Content-Type", kind)
        self.send_header("Content-Length", str(len(body)))
        self.send_header("Cache-Control", "no-store")
        self.end_headers()
        self.wfile.write(body)

    def do_GET(self):
        if self.path.startswith("/screen"):
            rows = grab()
            self.answer("image/png", png(rows) if rows else b"", 200 if rows else 503)
        else:
            self.answer("text/html", PAGE.encode())

    def do_POST(self):
        send(self.rfile.read(int(self.headers.get("Content-Length", 0))).decode("ascii", "replace"))
        self.answer("text/plain", b"")

    def log_message(self, *_):
        pass


if args.line:
    sys.exit(0 if line(args.line) else "Hubba did not take that line")
if args.send:
    sys.exit(0 if send(args.send) else "Hubba did not take the events: is it the PocketBeagle build?")
if args.grab:
    rows = grab()
    if not rows:
        sys.exit("no picture from the board")
    open(args.grab, "wb").write(png(rows, 4))
    sys.exit(0)
server = ThreadingHTTPServer(("127.0.0.1", args.http), Page)
url = f"http://127.0.0.1:{args.http}/"
print(f"The panel's desktop is at {url} (Ctrl-C to stop)")
if not args.no_open:
    webbrowser.open(url)
try:
    server.serve_forever()
except KeyboardInterrupt:
    pass
