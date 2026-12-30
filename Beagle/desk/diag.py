#!/usr/bin/env python3
"""Diagnostics: everything the board knows about itself, in a window of the 135 x 160 desktop.

Five pages, their names a row of tabs at the top: Sys (cores, memory, temperatures, disk,
addresses), Panel (Hubba's status file), Magnets (the 16 TMAGs, the fit, the probe's pointer),
Ctrl (a row that holds either relay in, or both, for as long as this app shows: a tap on its
name; then the drum, the buttons, the trackball, the tilt sensor and the brightness knob: what
each reads now and how often it has moved, for wiring them up) and About (the board, the kernel, the PRUs, the
services). A click on a tab, Left and Right, the wheel, or 1 to 5 change the page; q or
Escape leaves. It needs python3-xlib only.

    python3 diag.py [-geometry WxH+X+Y]    DESK_SKIN=mac (grey, boxed bars) or light (white on black)
    python3 diag.py --check                the readers and the layout against the samples below, no display

DIAG_STATUS, DIAG_TMAG and DIAG_POINTER name other files than Hubba's, to try it with made-up
ones. A page is rows made without X (page_*); layout() puts them in the window as it is now;
main() draws the parts of that which came out different from what is shown.
"""
import glob, itertools, math, os, re, select, subprocess, sys, tempfile, textwrap, time

STATUS = os.environ.get("DIAG_STATUS", "/tmp/hubba-status")  # Hubba's report, rewritten in place every second or two
RUN = os.environ.get("HUBBA_RUN", "/run/hubba")  # (as deskd.py: another folder for a desktop being tried beside the real one)
TMAG = os.environ.get("DIAG_TMAG", "/run/hubba/tmag")  # the table of the 16 sensors, several times a second (Hubba's own: always there)
POINTER = os.environ.get("DIAG_POINTER", RUN + "/pointer")  # "x_mm y_mm z_mm ok px py down" from the input daemon
KNOB = os.environ.get("DIAG_KNOB", "/sys/bus/iio/devices/iio:device0/in_voltage0_raw")  # the brightness knob as the pin reads it: the slide pot on P1.19, analog input 0, 0 to 4095 (../desk.h, "The knob"; input 1 is the cells' tap, battery.py; no other input is ever read: they sit on the sensors' pins)
CONTROLS = os.environ.get("DIAG_CONTROLS", RUN + "/controls")  # Hubba's table of the controls (../toy.h): name, pins, what it reads, how often it moved, a tab between
RAINBOW = (0xED1C5B, 0xF26522, 0xC1D82F, 0x00A776, 0x0079C1, 0x662D91, 0xB41E8E)  # Jumperless's
SKINS = {"mac": dict(bg=0xDDDDDD, fg=0x000000, dim=0x888888, trough=0xFFFFFF, bar=0x0079C1),  # (0xRRGGBB is the pixel: the screen is 24 bits, as in deskd.py)
         "light": dict(bg=0x000000, fg=0xFFFFFF, dim=0xA0A0A0, trough=0x000000, bar=0xFFFFFF)}  # (a darker grey goes under on the LEDs)
PAGES = ("Sys", "Panel", "Magnets", "Ctrl", "About")
FW, TAB_H = 5, 11  # the 5x7 font's character width; the height of the tabs
kept = {"cpu": [], "pointer": None, "status": (None, {}), "status_at": -1e9, "ran": -1e9, "out": {},  # what was read last
        "hold": 0, "held_at": -1e9, "tapped_at": -1e9, "taps": []}  # the relays held in from the Ctrl page (1 the first, 2 the soft one) and when that was last said; what a tap switches, as it lies in the window: (top, bottom, left, right, which)
HOLD_MOST_S = 600  # a hold lasts ten minutes from the last tap on its row, then lets go by itself: a coil is 120 mA of the cells, and this app left open on a desk (Desk mode never sleeps) would hold one for as long as it lay there
HOLD_S, HOLD_SAY_S = 2.5, 0.4  # (Hubba lets a held coil go 3 s after it was last told to hold it, ../click.h: it is said again at every look at a page, but not more often than this)


def read(path):  # a small file's text, None if it cannot be read
    try:
        with open(path, "rb") as f:
            return f.read(8192).decode("latin-1").replace("\0", "")
    except OSError:
        return None


def num(pattern, text):  # the first number the pattern catches, None if it is not there
    m = re.search(pattern, text or "", re.M)
    try:
        return float(m.group(1)) if m else None
    except ValueError:
        return None


def fmt(v, spec="%.0f"):
    return "-" if v is None else spec % v


def span(s):  # seconds as 1d01h, 2h30m or 0m59s
    if s is None:
        return "-"
    s = int(s)
    return "%dd%02dh" % (s // 86400, s // 3600 % 24) if s >= 86400 else "%dh%02dm" % (s // 3600, s // 60 % 60) if s >= 3600 else "%dm%02ds" % (s // 60, s % 60)


def age(path):  # seconds since the file was written, 0 if it is not there
    try:
        return max(0.0, time.time() - os.path.getmtime(path))
    except OSError:
        return 0.0


def parse_status(text):  # Hubba's report -> what the pages show of it (None: not in it)
    def line(word):
        m = re.search(r"^%s\s+(.*)$" % word, text, re.M)
        return m.group(1).strip() if m else None
    ms = num(r"frame to frame ([\d.]+) ms", text)
    return dict(ms=ms, fps=1000 / ms if ms else None, passes=num(r"([\d.]+) passes a second", text), mbit=num(r"^data\s+([\d.]+) Mbit/s", text),
                dry=num(r"ran dry (\d+) time", text), park=num(r"^park .*longest since the last report ([\d.]+) us", text),
                encode=num(r"encode ([\d.]+) ms", text), swap=num(r"load and swap ([\d.]+) ms", text), level=num(r"as bright as level (\d+)", text),
                share=num(r"\(([\d.]+) % of what is set\)", text),
                shown=num(r"(\d+) pictures in the last second", text), most=num(r"(\d+) a second at the most", text),
                trouble=line("TROUBLE"), fit=short_fit(line("fit")))


def short_fit(fit):  # the report's fit line (fit_report of ../fit.cpp) as lines short enough for the window
    if not fit:
        return ["fit -"]
    m = re.match(r"(\d+) of (\d+) TMAG sensors: ", fit)
    head, rest = ("fit %s/%s" % m.groups(), fit[m.end():]) if m else ("fit", fit)
    rounds = num(r"([\d.]+) rounds a second", rest)
    if rounds is not None:
        head += "  %.0f rounds/s" % rounds
    at = re.search(r"(magnet at|no fit; last try) x (\S+) y (\S+) z (\S+) mm \+-([\d.]+)", rest)
    if at:
        return [head, ("at" if at.group(1) == "magnet at" else "no fit;") + " %s %s %s mm" % at.group(2, 3, 4),
                "+-%s misfit %s%% str %s" % (at.group(5), fmt(num(r"misfit ([\d.]+)%", rest)), fmt(num(r"strength ([\d.]+)", rest)))]
    rest = re.sub(r" \(.*?\)|, [\d.]+ rounds a second", "", rest)
    return [head, rest] if head != "fit" else ["fit: " + rest]


def parse_tmag(text):  # the sensors' table -> |field| in mT of S1 to S16 (None: no answer)
    field = [None] * 16
    for m in re.finditer(r"^S(\d+)\s.*\sx\s+(\S+)\s+y\s+(\S+)\s+z\s+(\S+)", text or "", re.M):
        try:
            if 1 <= int(m[1]) <= 16:
                field[int(m[1]) - 1] = math.hypot(float(m[2]), float(m[3]), float(m[4]))
        except ValueError:
            pass
    return field


def level(mt, lo=0.05, hi=40.0):  # a field as 0 to 1, logarithmic from lo to hi mT (not a number: 0)
    return min(1.0, math.log(mt / lo) / math.log(hi / lo)) if mt > lo else 0.0


def parse_pointer(text):  # -> x, y, z in mm, the fit holds, the pixel's x and y, touching; None if it is not that
    try:
        v = [float(s) for s in text.split()]
        return v[0], v[1], v[2], bool(v[3]), int(v[4]), int(v[5]), bool(v[6])
    except (AttributeError, ValueError, IndexError, OverflowError):
        return None


def cpu_times(text):  # /proc/stat -> (busy, all) jiffies of each core
    rows = [[int(s) for s in m[1].split()][:8] for m in re.finditer(r"^cpu\d+((?: \d+){5,})", text or "", re.M)]
    return [(sum(v) - v[3] - v[4], sum(v)) for v in rows]  # user nice system idle iowait irq softirq steal: idle and iowait are not work


def busy(before, now):  # the share of the time each core worked between two cpu_times
    return [(b1 - b0) / (t1 - t0) if t1 > t0 else 0.0 for (b0, t0), (b1, t1) in zip(before, now)]


def addresses(text):  # `ip -br addr` -> "usb0 192.168.7.2", ...: not lo, not links that are down, a link-local IPv6 only where there is nothing else
    out = []
    for p in (l.split() for l in (text or "").splitlines()):
        if len(p) >= 3 and p[0] != "lo" and p[1] != "DOWN":
            a = [x.split("/")[0] for x in p[2:]]
            out += ["%s %s" % (p[0], x) for x in [x for x in a if not x.startswith("fe80:")] or a[:1]]
    return out


def run(*cmd):  # a command's output, kept. One command every 5 s at the most, whichever it is: until its turn, the last (None: not run yet)
    now = time.monotonic()
    if now - kept["ran"] >= 5:
        kept["ran"] = now
        try:
            kept["out"][cmd] = subprocess.run(cmd, capture_output=True, text=True, errors="replace", timeout=2, stdin=subprocess.DEVNULL).stdout
        except (OSError, subprocess.SubprocessError):
            kept["out"][cmd] = ""
    return kept["out"].get(cmd)


def status():  # (the report's text, parse_status of it), read twice a second at the most. An empty read (it is being rewritten) keeps the last
    now = time.monotonic()
    if now - kept["status_at"] >= 0.45:
        kept["status_at"], text = now, read(STATUS)
        if text is None or text.strip():
            kept["status"] = (text, parse_status(text or ""))
    return kept["status"]


def uptime():  # (the pages from here: rows of text, ("hot", text), ("bar", label, 0..1, text, colour) and ("grid", 16 levels))
    return "up " + span(num(r"([\d.]+)", read("/proc/uptime")))


def cells(raws, times=None):
    """The Sys page's row for the cells (Kevin, 2026-12-26: "we should show cell voltage in diagnostics"): the tap's
    readings (battery.py: P1.21, input 1; several, their mean: one alone wanders by a tenth of a volt) -> the volts
    and the marks the line shows, or that it is no cell's reading."""
    import battery
    try:
        v = battery.volts(sum(int(r) for r in raws) / len(raws), float(times or battery.TIMES))
    except (TypeError, ValueError, ZeroDivisionError):
        return "cells -"
    marks = battery.marks(v)
    return "cells %.2f V  %s" % (v, "no cell" if marks is None else "%d of 4" % marks)


def page_sys():
    now = cpu_times(read("/proc/stat"))
    share, kept["cpu"] = busy(kept["cpu"], now), now
    rows = [("bar", "cpu%d" % i, share[i] if i < len(share) else None, fmt(share[i] * 100 if i < len(share) else None, "%.0f%%"), RAINBOW[i % 7])
            for i in range(len(now) or 4)]
    rows.append("load " + " ".join((read("/proc/loadavg") or "- - -").split()[:3]))
    mem = read("/proc/meminfo")
    for label, total, free in (("mem", "MemTotal", "MemAvailable"), ("swap", "SwapTotal", "SwapFree")):
        total, free = num(r"^%s:\s+(\d+)" % total, mem), num(r"^%s:\s+(\d+)" % free, mem)
        used = total - free if total is not None and free is not None else None
        rows.append(("bar", label, used / total if used is not None and total else None, "%s/%sM" % (fmt(used and used / 1024), fmt(total and total / 1024)), None))
    temps = [num(r"(-?\d+)", read("/sys/class/thermal/thermal_zone%d/temp" % z)) for z in (0, 1)]
    rows.append("temp %s %s C" % tuple(fmt(t and t / 1000, "%.1f") for t in temps))
    import battery
    rows.append(cells([r for r in (read(battery.RAW) for _ in range(8)) if r], num(r"^battery_times=([\d.]+)", read(os.environ.get("DESK_SETTINGS") or os.path.expanduser("~/.guyghtos")))))
    try:
        v = os.statvfs("/")
        free = "%.1fG" % (v.f_bavail * v.f_frsize / 2**30)
    except OSError:
        free = "-"
    return rows + [uptime() + "  disk free " + free] + (addresses(run("ip", "-br", "addr")) or ["ip -"])


def page_panel():
    text, s = status()
    if text is None:
        return ["Hubba is not running", "(no %s)" % STATUS]
    rows = [("hot", "TROUBLE " + s["trouble"])] if s["trouble"] else []
    if age(STATUS) > 5:  # (the file stays when Hubba stops)
        rows.append(("hot", "Hubba stopped? Not written for " + span(age(STATUS))))
    # (the desktop's pictures counted, where Hubba says them: "frame to frame" is the last two alone, 13 ms and "77 /s" with one picture a second)
    return rows + ["frames    %d/s (most %d)" % (s["shown"], s["most"]) if s["shown"] is not None and s["most"] else "frames    %s/s  %s ms" % (fmt(s["fps"], "%.1f"), fmt(s["ms"])), "scan      %s passes/s" % fmt(s["passes"]),
                   "data      %s Mbit/s" % fmt(s["mbit"], "%.3f"), "ran dry   %s times" % fmt(s["dry"]), "park max  %s us" % fmt(s["park"], "%.1f"),
                   "encode    %s ms" % fmt(s["encode"], "%.2f"), "load+swap %s ms" % fmt(s["swap"], "%.2f"),
                   "level     %s (%s %%)" % (fmt(s["level"]), fmt(s["share"]))]


def probe_off():  # the Settings app's "Magnet probe" row: deskd.py then makes nothing of the fit (probe.py)
    try:
        return any(line.strip() == "probe=off" for line in open(os.environ.get("DESK_SETTINGS") or os.path.expanduser("~/.guyghtos")))
    except OSError:
        return False


def page_magnets():
    table = read(TMAG)
    field = [None if f is None else round(level(f), 2) for f in parse_tmag(table)]  # (rounded: the rows stay the same, and nothing is drawn, while the picture would)
    rows = [("grid", field), "%s of 16 answer" % (sum(f is not None for f in field) if table else "-")] + status()[1].get("fit", ["fit -"])
    text = read(POINTER)
    if text is None:
        return rows + ["no probe"]
    if text.strip():  # (an empty read: it is being rewritten, the last one stays)
        kept["pointer"] = parse_pointer(text)
    p = kept["pointer"]
    if probe_off():
        return rows + ["probe OFF in Settings"]
    rows += ["probe %.1f %.1f %.1f mm" % p[:3], "pixel %d,%d %s" % (p[4], p[5], "no fit" if not p[3] else "touching" if p[6] else "up")] if p else ["probe -"]
    return rows + ["written %s ago" % span(age(POINTER))] if age(POINTER) > 1 else rows


def say(line):  # a line for Hubba (../desk.h: said), added to its `say` file as deskd.py's are
    try:
        with open(RUN + "/say", "a") as f:
            f.write(line + "\n")
    except OSError:
        pass


def hold(flip=None, now=None):
    """The Ctrl page's row that holds a relay in (Kevin, 2026-12-29: "an option in diagnostics where we can turn on
    and hold either or both of the relays"; each relay's LED nood is lit for as long as its relay is in). flip: "main"
    or "soft", a tap on its name. What is held is said to Hubba ("click hold main", soft, both, off: ../click.h) at
    every look at a page while anything is (main()), and that is what keeps it: Hubba lets go by itself 3 s after the
    last, so a coil is held only while this app shows. On every page, not Ctrl alone: Magnets then shows what a held
    coil does at the sensors. Not said for HOLD_S (the window was hidden): it has been let go, and the row says so.
    -> the row."""
    now = time.monotonic() if now is None else now
    if kept["hold"] and now - kept["held_at"] > HOLD_S:
        kept["hold"] = 0
    if kept["hold"] and not flip and now - kept["tapped_at"] > HOLD_MOST_S:  # held long enough with nobody at the row: let go, and said so
        kept["hold"] = 0
        say("click hold off")
    if flip:
        kept["hold"] ^= {"main": 1, "soft": 2}[flip]
        kept["tapped_at"] = now
    if flip or (kept["hold"] and now - kept["held_at"] >= HOLD_SAY_S):
        kept["held_at"] = now
        say("click hold " + ("off", "main", "soft", "both")[kept["hold"]])
    return ("taps", "hold", [(name, bool(kept["hold"] & bit)) for name, bit in (("main", 1), ("soft", 2))])


def let_go():  # the app is left: nothing is held any more
    if kept["hold"]:
        kept["hold"] = 0
        say("click hold off")


def knob(raws, says):
    """The Ctrl page's two rows for the brightness knob (Kevin, 2026-12-28: "make sure to show the brightness knob in
    diagnostics"): the pin's readings (several, their mean, as the cells': one alone wanders) and Hubba's `level`
    file ("<level> knob" or "<level> setting": the screen's white as it is, and whose it is: the knob's wherever one
    is found, ../desk.h) -> a bar of the knob's travel with the reading at its end, and a line of what came of it.
    Turn the knob: the bar follows, and the line says "by the knob" once Hubba has taken the turn."""
    try:
        at = sum(int(r) for r in raws) / len(raws)
        bar = ("bar", "knob", min(max(at / 4095, 0.0), 1.0), "%.0f" % at, None)
    except (TypeError, ValueError, ZeroDivisionError):
        bar = "knob -  (no reading)"
    w = (says or "").split()
    return [bar, "level %s by %s" % (w[0], {"knob": "the knob", "setting": "Settings"}.get(w[1], w[1])) if len(w) == 2 else "level -"]


def parse_controls(text):  # Hubba's table -> {name: (pins, what it reads, how often it moved)}
    return {w[0]: (w[1], w[2], w[3].split(" ")[0]) for w in (line.split("\t") for line in (text or "").splitlines()) if len(w) == 4}


def page_controls():
    """The row that holds a relay in (hold()), then the controls in eleven rows, the brightness knob's two last (knob()): each as it reads now ("open" is nobody pressing, "DOWN" a press; the
    drum's two legs that are joined, AB, AC, BC or - on its way between two; the ball's lines H or L)
    and how often it has moved since Hubba started. A control that
    is not wired reads as one nobody touches: turn it, press it, roll it, and watch its number."""
    c = parse_controls(read(CONTROLS))
    if not c:
        return ["no controls table", "(Hubba is older, or", " is not running)"]
    state = lambda name: {"open": "open", "closed": "DOWN"}.get(c.get(name, ("", "-", ""))[1], "=ball" if c.get(name, ("", "-", ""))[1].startswith("copies") else "-")  # (=ball: its line copies one of the ball's, ../toy.h)
    count = lambda name: c.get(name, ("", "", "-"))[2] or "-"
    hl = lambda name: "".join(w[:1].upper() for w in c.get(name, ("", "- -", ""))[1].split())
    rows = [hold(), "drum %s  %s clicks" % (hl("drum"), count("drum")),
            "OK %s  Back %s" % (state("OK"), state("Back")),
            "Next %s  (%s presses)" % (state("Next"), count("(those three)")),
            "A %s %s  B %s %s" % (state("A"), count("A"), state("B"), count("B")),
            "ball ^%s v%s <%s >%s" % tuple(count("ball " + way) for way in ("up", "down", "left", "right")),
            "ball %s  push %s %s" % ("".join(hl("ball " + way) for way in ("up", "down", "left", "right")), state("ball push"), count("ball push"))]
    pins, tilt, shakes = c.get("tilt", ("", "-", ""))
    chip, _, down = tilt.partition(": down is ")
    down, _, wrong = down.partition(" (")  # (Hubba's word, in brackets after the numbers, that the chip reads nothing like a thing at rest)
    rows += ["tilt " + chip] + (["down " + down.replace(" g", ""), "shakes " + shakes] + (["READS WRONG: check", "its 3.3 V and ground"] if wrong else []) if down else ["on " + pins])
    return rows + knob([r for r in (read(KNOB) for _ in range(8)) if r], read(RUN + "/level"))  # (last: on the Mac skin's short window a tilt that reads wrong keeps its warning, and the knob's second line is what does not fit)


def page_about():
    u = os.uname()
    rows = [(read("/proc/device-tree/model") or "-").strip(), "Linux " + u.release, "host " + u.nodename, "Python " + sys.version.split()[0]]
    prus = [p for p in sorted(glob.glob("/sys/class/remoteproc/remoteproc*")) if "pru" in (read(p + "/name") or "")]  # (not the M4, not the R5)
    rows += ["pru%d %s %s" % (i, (read(p + "/state") or "-").strip(), (read(p + "/firmware") or "-").strip().removesuffix(".out")) for i, p in enumerate(prus)] or ["PRUs -"]
    active = run("systemctl", "is-active", "hubba", "guyghtos")
    active = ("... ..." if active is None else active).split() + ["-", "-"]  # (...: its turn has not come yet, see run)
    return rows + ["hubba      " + active[0], "guyghtos   " + active[1], uptime()]


def tabs(W):  # (x, width) of each page's name along the top: as wide as the names, the room left shared out
    widths = [FW * len(p) + max(1, (W - FW * sum(map(len, PAGES))) // len(PAGES)) for p in PAGES]
    return [(sum(widths[:i]), w) for i, w in enumerate(widths)]


def layout(rows, W, H, page, skin):  # rows -> bands down the window, (top, bottom, what is drawn in it): ("t", colour, x, baseline, text), ("r", colour, x, y, w, h)
    c, mac = SKINS[skin], skin == "mac"
    kept["taps"] = []
    ops = [("r", 0xBBBBBB, 0, 0, W, TAB_H), ("r", c["fg"], 0, TAB_H - 1, W, 1)] if mac else []
    for i, (x, w) in enumerate(tabs(W)):
        if i == page:  # mac: a box open to the page below. light: a line under the name
            ops += [("r", c["fg"], x, 0, w, TAB_H), ("r", c["bg"], x + 1, 1, w - 2, TAB_H - 1)] if mac else [("r", RAINBOW[i], x + 2, TAB_H - 1, w - 4, 1)]
        ops.append(("t", c["fg"] if mac or i == page else c["dim"], x + (w - FW * len(PAGES[i]) + 1) // 2, 8, PAGES[i]))
    bands, y, cols, items = [(0, TAB_H + 2, ops)], TAB_H + 2, max(1, (W - 1) // FW), []
    for r in rows:  # text to the lines it takes at this width
        r = ("text", r) if isinstance(r, str) else r
        items += [(r[0], s) for s in (textwrap.wrap(r[1], cols) if len(r[1]) > cols else [r[1]])] if r[0] in ("text", "hot") else [r]
    lh = max(8, min(10, (H - y) // max(1, sum(3 if it[0] == "grid" else 1 for it in items))))  # the lines further apart where there is room
    tail = FW * max([len(it[3]) for it in items if it[0] == "bar"], default=0)  # the bars of a page end together, before the longest number
    for it in items:
        if y + (3 * lh if it[0] == "grid" else 7) > H:
            break  # (the window is too short for the rest)
        if it[0] == "bar":
            x, w, colour = 1 + 5 * FW, W - 5 * FW - tail - 5, it[4] or c["bar"]
            fill = round(max(0.0, min(1.0, it[2] or 0.0)) * (w - 2))
            ops = [("t", c["fg"], 1, y + 6, it[1]), ("t", c["fg"], W - 1 - FW * len(it[3]), y + 6, it[3])]
            if mac:  # a white box with a black edge, filled so far
                ops += [("r", c["fg"], x, y, w, 7), ("r", c["trough"], x + 1, y + 1, w - 2, 5), ("r", colour, x + 1, y + 1, fill, 5)]
            else:  # a thin line, on a thinner dim one for where it could reach
                ops += [("r", c["dim"], x + 1, y + 3, w - 2, 1), ("r", colour, x + 1, y + 2, fill, 3)]
        elif it[0] == "grid":  # S1-S8 above S9-S16: a cell fills from its bottom, purple to red, with the field; no answer is an empty dim one
            cw, ch, edges, insides, fills = (W - 2) // 8, 3 * lh // 2, [], [], []
            for n, lv in enumerate(it[1]):  # (lv: level() of the field, None for no answer)
                x, top = (W - 8 * cw) // 2 + n % 8 * cw, y + n // 8 * ch
                edges.append(("r", c["dim"] if lv is None else c["fg"], x, top, cw - 1, ch - 1))
                insides.append(("r", c["bg"] if lv is None else c["trough"], x + 1, top + 1, cw - 3, ch - 3))
                if lv is not None:
                    tall = 1 + round(lv * (ch - 4))
                    fills.append(("r", RAINBOW[5 - min(5, int(lv * 6))], x + 1, top + ch - 2 - tall, cw - 3, tall))
            ops = sorted(edges) + sorted(insides) + sorted(fills)  # (those of a colour together: one request each when drawn)
        elif it[0] == "taps":  # ("taps", label, [(which, on), ...]): things a tap switches, side by side after their label, each hot while it is on
            at = [1 + FW * (len(it[1]) + 1 + 9 * n) for n in range(len(it[2]))]  # ("main:off" and a space: nine letters each)
            ops = [("t", c["fg"], 1, y + 6, it[1])] + [("t", RAINBOW[0] if on else c["fg"], x, y + 6, "%s:%s" % (which, "ON " if on else "off")) for x, (which, on) in zip(at, it[2])]
            kept["taps"] += [(y, y + lh, 0 if n == 0 else at[n] - 3, W if n == len(at) - 1 else at[n + 1] - 3, which) for n, (which, on) in enumerate(it[2])]  # (the whole row's width between them: the label is the first one's)
        else:
            ops = [("t", RAINBOW[0] if it[0] == "hot" else c["fg"], 1, y + 6, it[1])]
        bands.append((y, y + (3 * lh if it[0] == "grid" else lh), ops))
        y = bands[-1][1]
    return bands + [(y, max(y, H), [])]  # (and what is left of the window, empty)


def main():
    from Xlib import X, XK, Xutil, display
    skin = os.environ.get("DESK_SKIN") if os.environ.get("DESK_SKIN") in SKINS else "mac"
    W, H, x, y = 125, 124, 2, 22  # (mlvwm's frame is a few pixels each side: 125 fits the 135 screen. 124 high since 2026-12-30, 112 till then: the Ctrl page's hold row had filled 112 to the last line, and one wrapped row put the knob's line off its foot; 124 ends over the keyboard's tab)
    m = re.search(r"-geometry[ =](\d+)x(\d+)(?:\+(-?\d+)\+(-?\d+))?", " ".join(sys.argv[1:]))  # (offsets from the top left only)
    if m:
        W, H, x, y = (int(v) if v else was for v, was in zip(m.groups(), (W, H, x, y)))
    d = display.Display()
    screen = d.screen()
    gcs, bg = {}, SKINS[skin]["bg"]

    def gc(rgb):  # one for each colour, made when it is first drawn with
        if rgb not in gcs:
            gcs[rgb] = win.create_gc(foreground=rgb, font=font, graphics_exposures=False)
        return gcs[rgb]

    win = screen.root.create_window(x, y, W, H, 0, screen.root_depth, X.InputOutput, X.CopyFromParent, background_pixel=bg,
                                    event_mask=X.ExposureMask | X.StructureNotifyMask | X.VisibilityChangeMask | X.KeyPressMask | X.ButtonPressMask)
    win.set_wm_name("Diagnostics")
    win.set_wm_class("diagnostics", "Diagnostics")
    win.set_wm_normal_hints(flags=Xutil.USPosition | Xutil.USSize)  # (the window manager puts it where it was asked)
    delete = d.intern_atom("WM_DELETE_WINDOW")
    win.set_wm_protocols([delete])  # the close box asks, instead of cutting the connection
    font = d.open_font("5x7")
    pix = win.create_pixmap(W, H, screen.root_depth)
    win.map()
    make = (page_sys, page_panel, page_magnets, page_controls, page_about)
    page, rows, shown, drawn, due, mapped, seen, copy = 0, None, None, None, 0.0, False, True, False
    while True:  # (the X connection cut ends this by its exception: nothing here catches it)
        was = page
        while d.pending_events():
            e = d.next_event()
            if e.type == X.KeyPress:
                key = d.keycode_to_keysym(e.detail, 0)
                if key in (XK.XK_q, XK.XK_Escape):
                    return
                # (the buttons: OK, Next and B are the next page, A the one before, as the drum and the arrows)
                page = key - XK.XK_1 if XK.XK_1 <= key < XK.XK_1 + len(PAGES) else (page + (key in (XK.XK_Right, XK.XK_Down, XK.XK_Tab, XK.XK_F3, XK.XK_Return, XK.XK_space, XK.XK_F2)) - (key in (XK.XK_Left, XK.XK_Up, XK.XK_F1))) % len(PAGES)
            elif e.type == X.ButtonPress and e.detail in (4, 5):  # the wheel (the drum): the page before, the next
                page = (page + (1 if e.detail == 5 else -1)) % len(PAGES)
            elif e.type == X.ButtonPress and e.detail == 1 and e.event_y < TAB_H:
                page = next((i for i, (tx, tw) in enumerate(tabs(W)) if tx <= e.event_x < tx + tw), page)
            elif e.type == X.ButtonPress and e.detail == 1 and (which := next((k for top, bottom, left, right, k in kept["taps"] if top <= e.event_y < bottom and left <= e.event_x < right), None)):
                hold(which)  # a relay's name on the Ctrl page: held, or let go
                rows = None
            elif e.type == X.ConfigureNotify and (e.width, e.height) != (W, H):  # (a move tells too: only a new size is work)
                W, H, shown, drawn = max(1, e.width), max(1, e.height), None, None  # (the new pixmap has nothing in it yet)
                pix.free()
                pix = win.create_pixmap(W, H, screen.root_depth)
            elif e.type == X.Expose and e.count == 0:
                copy = True
            elif e.type == X.VisibilityNotify:
                seen = e.state != X.VisibilityFullyObscured
            elif e.type in (X.MapNotify, X.UnmapNotify):
                mapped = e.type == X.MapNotify
            elif e.type == X.DestroyNotify or (e.type == X.ClientMessage and e.data[1][0] == delete):
                return
        now = time.monotonic()
        if mapped and seen:
            if rows is None or page != was or now >= due:  # the page's numbers anew: Magnets ten times a second, the others twice
                rows, due = make[page](), now + (0.1 if page == 2 else 0.5)
                hold()  # (a relay held from the Ctrl page stays held on every page: said again here)
            if shown != (rows, W, H, page):  # laid out only when the rows or the window are not the ones shown
                shown, bands = (rows, W, H, page), layout(rows, W, H, page, skin)
                for i, (top, bottom, ops) in enumerate(bands):  # and of that, only the bands that came out different are drawn again, in the pixmap
                    if not drawn or drawn[i:i + 1] != [bands[i]]:  # (python-xlib takes 0.1 to 0.2 ms a request on this board)
                        for (kind, colour), same in itertools.groupby([("r", bg, 0, top, W, bottom - top)] + ops, key=lambda op: op[:2]):
                            if kind == "r":  # a run of one colour's rectangles is one request
                                pix.poly_fill_rectangle(gc(colour), [op[2:] for op in same if op[4] > 0 and op[5] > 0])
                            for op in same if kind == "t" else ():
                                pix.draw_text(gc(colour), op[2], op[3], op[4].encode("ascii", "replace"))
                        copy = True
                drawn = bands
            if copy:  # the pixmap to the window in one go: no flicker
                win.copy_area(gc(bg), pix, 0, 0, W, H, 0, 0)
                copy = False
        d.flush()
        if not d.pending_events():  # asleep until X says something or the page is due; hidden, until X says something
            select.select([d], [], [], max(0.0, due - time.monotonic()) if mapped and seen else None)


STATUS_SAMPLE = """data   19.231 Mbit/s (13 PRU cycles a symbol; asked 20000 kbit/s), both edges
ring   ran dry 0 times since the start; since the last report the sender was kept from it for 0.00 ms at the most (it lasts 0.85 ms)
scan   GCLK 25.000 MHz (10 cycles; asked 25000 kHz), 257 GCLKs a row, 3102 passes a second
park   the last 1.01 us, the longest since the last report 64.7 us
frame  encode 0.65 ms, load and swap 11.55 ms, frame to frame 1108 ms
timer  the controls' 1 kHz look at the pins was 0.38 ms late at the most since the last report
fit    none of the 16 TMAG sensors answers (/run/hubba/tmag lists them)
upright  the picture is 135 x 160, its top at the panel's left edge
desk   the X screen, as bright as level 4096 at low gain (17 % of what is set); 28 pictures in the last second, 30 a second at the most
on the board's PRUs
"""
FIT_SAMPLE = "12 of 16 TMAG sensors: magnet at x 20.0 y -10.1 z 30.0 mm +-0.4, strength 51234 (held 51000), misfit 3%, a fit 180 us (most 400), 100 rounds a second"
TMAG_SAMPLE = """2 of 16 TMAG5273 sensors answer (on the board's pins, clock 50 kHz). Field in mT, each in its own axes:
S1   pad  3  P1.04  answers at 0x35  x    0.012  y   -0.034  z    0.051  |B|   0.063    99 readings/s, 0 missed/s, found 1 time
S2   pad  5  P1.06  NO: silent at every address, all 127 tried (no supply, no clock, no data wire, or dead)
S3   pad  9  P1.10  answers at 0x22  x    1.250  y   -3.400  z   12.000  |B|  12.535    99 readings/s, 0 missed/s, found 2 times
S4   pad 11  P1.12  NO: its line is held low (on ground, or on a pin that pulls it down)
S16  pad 35  P1.36  answers at 0x35  x    0.000  y    0.000  z    0.000  |B|   0.000    99 readings/s, 0 missed/s, found 1 time

changes, the newest first:
    3 s ago  S3 ANSWERS   (before: silent at every address, all 127 tried (no supply, no clock, no data wire, or dead))
"""


CONTROLS_SAMPLE = ("drum\tP1.34 P1.35\tA B\t1234 clicks\nOK\tP2.10\topen\t\nBack\tP2.19\tclosed\t\nNext\tP1.08\topen\t\n(those three)\t\t\t7 presses\n"
                   "A\tP2.25\topen\t2 presses\nB\tP2.27\tclosed\t0 presses\nball up\tP2.29\thigh\t12 steps\nball down\tP2.31\thigh\t3 steps\nball left\tP2.01\tlow\t0 steps\n"
                   "ball right\tP2.03\thigh\t4444 steps\nball push\tP2.05\topen\t5 presses\ntilt\tP2.09 P2.11\tMPU-6050 at 0x68: down is +0.02 -0.01 -0.99 g\t3 shakes\n")


def check():
    global STATUS, TMAG, POINTER, CONTROLS, KNOB, RUN
    assert knob(["2048", "2046\n", "2050"], "16384 knob\n") == [("bar", "knob", 2048 / 4095, "2048", None), "level 16384 by the knob"] and knob(["4095"], "1024 setting")[1] == "level 1024 by Settings"
    assert knob(["0"], None) == [("bar", "knob", 0.0, "0", None), "level -"] and knob([], "") == ["knob -  (no reading)", "level -"] and knob(["x"], "7")[0] == "knob -  (no reading)" and knob(["9999"], "")[0][2] == 1.0
    assert cells(["2211", "2190\n", "2230"]) == "cells 3.56 V  1 of 4" and cells(["2606"] * 3, 2.0) == "cells 4.20 V  4 of 4" and cells(["900"]) == "cells 1.45 V  no cell" and cells([]) == "cells -" and cells(["x"]) == "cells -"
    s = parse_status(STATUS_SAMPLE)
    assert abs(s["fps"] - 0.9025) < 1e-4 and s["ms"] == 1108 and s["passes"] == 3102 and s["mbit"] == 19.231 and s["dry"] == 0
    assert s["park"] == 64.7 and s["encode"] == 0.65 and s["swap"] == 11.55 and s["level"] == 4096 and s["share"] == 17 and s["trouble"] is None
    assert s["shown"] == 28 and s["most"] == 30
    bad = parse_status(re.sub(r"desk .*", "TROUBLE  the PRUs do not answer", STATUS_SAMPLE.replace("1108 ms", "0 ms")))  # no frame yet, no desk
    assert bad["fps"] is None and bad["level"] is None and bad["shown"] is None and bad["trouble"] == "the PRUs do not answer" and parse_status("")["fit"] == ["fit -"]
    assert s["fit"] == ["fit: none of the 16 TMAG sensors answers"] and short_fit(None) == ["fit -"]
    assert short_fit(FIT_SAMPLE) == ["fit 12/16  100 rounds/s", "at 20.0 -10.1 30.0 mm", "+-0.4 misfit 3% str 51234"]
    assert short_fit(FIT_SAMPLE.replace("magnet at", "no fit; last try"))[1] == "no fit; 20.0 -10.1 30.0 mm"
    assert short_fit("12 of 16 TMAG sensors: taking the zero (keep the magnet away), 100 rounds a second") == ["fit 12/16  100 rounds/s", "taking the zero"]
    assert short_fit("no magnet, 100 rounds a second") == ["fit  100 rounds/s", "no magnet"]  # (the serial board: no count of sensors)
    f = parse_tmag(TMAG_SAMPLE)
    assert abs(f[0] - 0.0625) < 1e-3 and abs(f[2] - 12.535) < 1e-3 and f[15] == 0 and [n for n in range(16) if f[n] is None] == [1, 3] + list(range(4, 15))
    assert parse_tmag(None) == [None] * 16 and parse_tmag("S3 P1.10 0x22 x 1 y two z 3") == [None] * 16
    assert level(0) == 0 and level(float("nan")) == 0 and level(0.05) == 0 and level(40) == 1 and level(1e9) == 1 and 0.49 < level(math.sqrt(2)) < 0.51
    assert parse_pointer("20.0 -10.1 30.0 1 67 80 1\n") == (20.0, -10.1, 30.0, True, 67, 80, True) and parse_pointer("") is None and parse_pointer("1 2 3 1 nan 5 0") is None
    before = cpu_times("cpu0 100 0 100 700 100 0 0 0 0 0\ncpu1 0 0 0 900 0 0 0 0 0 0\n")
    now = cpu_times("cpu  9 9 9 9 9 9 9 9\ncpu0 150 0 150 800 100 0 0 0 0 0\ncpu1 0 0 0 900 0 0 0 0 0 0\n")
    assert busy(before, now) == [0.5, 0.0] and busy([], now) == [] and cpu_times(None) == []
    links = "lo UNKNOWN 127.0.0.1/8 ::1/128\nusb0 UP fe80::647:7ff:fe2d:c6af/64\ndocker0 DOWN 172.17.0.1/16\neth0 UP 192.168.7.2/24 fe80::1/64\n"
    assert addresses(links) == ["usb0 fe80::647:7ff:fe2d:c6af", "eth0 192.168.7.2"]
    assert (span(59), span(9040.27), span(90000), span(None)) == ("0m59s", "2h30m", "1d01h", "-")
    # every page with the samples to read, then with no files at all: nothing raises, and all of it is inside the window, both skins, three sizes
    with tempfile.TemporaryDirectory() as tmp:
        status_text = STATUS_SAMPLE.replace("fit    none", "TROUBLE  made up\nfit    " + FIT_SAMPLE + " none")  # (the longest of everything)
        for name, text in (("status", status_text), ("tmag", TMAG_SAMPLE), ("pointer", "20.0 -10.1 30.0 1 67 80 1\n"), ("controls", CONTROLS_SAMPLE), ("knob", "1000\n"), ("level", "4096 setting\n")):
            with open(os.path.join(tmp, name), "w") as f:
                f.write(text)
        for there in (tmp, os.path.join(tmp, "none")):
            STATUS, TMAG, POINTER, CONTROLS, KNOB, RUN = [os.path.join(there, n) for n in ("status", "tmag", "pointer", "controls", "knob")] + [there]
            kept.update(status_at=-1e9, pointer=None)
            pages = [make() for make in (page_sys, page_panel, page_magnets, page_controls, page_about)]
            pages_full = pages if there == tmp else pages_full
            assert (pages[3] == [("taps", "hold", [("main", False), ("soft", False)]), "drum AB  1234 clicks", "OK open  Back DOWN", "Next open  (7 presses)", "A open 2  B DOWN 0", "ball ^12 v3 <0 >4444", "ball HHLH  push open 5",
                                 "tilt MPU-6050 at 0x68", "down +0.02 -0.01 -0.99", "shakes 3", ("bar", "knob", 1000 / 4095, "1000", None), "level 4096 by Settings"]) == (there == tmp) and (pages[3][0] == "no controls table") == (there != tmp)
            assert (("hot", "TROUBLE made up") in pages[1]) == (there == tmp) and (pages[1][0] == "Hubba is not running") == (there != tmp)
            assert ("pixel 67,80 touching" in pages[2]) == (there == tmp) and ("no probe" in pages[2]) == (there != tmp)
            if there == tmp:  # the probe turned off in Settings: the page says so in place of the pointer
                with open(os.path.join(tmp, "settings"), "w") as f:
                    f.write("level=4096\nprobe=off\n")
                os.environ["DESK_SETTINGS"] = os.path.join(tmp, "settings")
                off = page_magnets()
                del os.environ["DESK_SETTINGS"]
                assert "probe OFF in Settings" in off and not any(isinstance(r, str) and r.startswith("pixel") for r in off)
            for page, skin, (W, H) in itertools.product(range(4), SKINS, ((131, 120), (135, 148), (131, 100), (3, 2))):
                for top, bottom, ops in layout(pages[page], W, H, page, skin):  # (3 x 2: only that it does not raise)
                    for op in ops:  # inside its band, which is what lets a band be drawn again alone, and inside the window
                        box = (op[2], op[3] - 6, op[2] + FW * len(op[4]), op[3] + 1) if op[0] == "t" else (op[2], op[3], op[2] + max(0, op[4]), op[3] + max(0, op[5]))
                        assert W < 100 or (box[0] >= 0 and box[1] >= top and box[2] <= W and box[3] <= min(bottom, H)), (PAGES[page], skin, W, H, top, bottom, op)
    # the row that holds a relay in: a tap flips its own, what is held is said again at a look (not more often than
    # HOLD_SAY_S), and not looked at for HOLD_S it has been let go; leaving says so once; the names lie where a tap finds them
    with tempfile.TemporaryDirectory() as tmp:
        RUN, said = tmp, lambda: (read(os.path.join(tmp, "say")) or "").split("\n")[:-1]
        kept.update(hold=0, held_at=-1e9)
        off = ("taps", "hold", [("main", False), ("soft", False)])
        assert hold(None, 5.0) == off and said() == []  # nothing held: nothing said
        assert hold("main", 10.0) == ("taps", "hold", [("main", True), ("soft", False)]) and said() == ["click hold main"]
        assert hold(None, 10.1)[2][0][1] and said() == ["click hold main"] and hold(None, 10.5)[2][0][1] and said()[1:] == ["click hold main"]  # a look a tenth of a second later (Magnets): not said again yet
        assert hold("soft", 11.0)[2] == [("main", True), ("soft", True)] and hold("main", 11.5)[2] == [("main", False), ("soft", True)] and said()[2:] == ["click hold both", "click hold soft"]
        assert hold(None, 11.5 + HOLD_S + 0.1) == off and len(said()) == 4  # hidden for longer than Hubba holds: let go there, and so here
        let_go()
        assert len(said()) == 4 and hold("soft", 20.0)[2][1][1] and (let_go(), said()[-2:], kept["hold"])[1:] == (["click hold soft", "click hold off"], 0)
        kept.update(hold=0, held_at=-1e9, tapped_at=-1e9)  # ten minutes from the last tap on the row, looked at all the while: held to the end of them, then let go and said so, once
        hold("main", 100.0), kept.update(held_at=100.0 + HOLD_MOST_S - 0.3)
        assert hold(None, 100.0 + HOLD_MOST_S - 0.1)[2][0][1] and hold("soft", 100.0 + HOLD_MOST_S)[2] == [("main", True), ("soft", True)]  # (a tap on the row begins the ten minutes again)
        kept.update(held_at=100.0 + 2 * HOLD_MOST_S - 0.3)
        assert hold(None, 100.0 + 2 * HOLD_MOST_S - 0.1)[2][0][1] and said()[-1] == "click hold both"
        kept.update(held_at=100.0 + 2 * HOLD_MOST_S + 0.2)
        count = len(said())
        assert hold(None, 100.0 + 2 * HOLD_MOST_S + 0.5) == off and said()[-1] == "click hold off" and hold(None, 100.0 + 2 * HOLD_MOST_S + 1) == off and len(said()) == count + 1
        for W, H, skin in ((135, 146, "light"), (125, 124, "mac")):  # the windows as the two skins make them: every row of the page is in them, the knob's last line too
            bands = layout(pages_full[3], W, H, 3, skin)
            assert len(bands) == len(pages_full[3]) + 2 and all(bottom <= H for _, bottom, _ in bands), (skin, len(bands), bands[-2][:2])
            assert [k for *_, k in kept["taps"]] == ["main", "soft"] and kept["taps"][0][:3] == (TAB_H + 2, bands[1][1], 0) and kept["taps"][0][3] == kept["taps"][1][2] and kept["taps"][1][3] == W
        assert (layout(["drum"], 135, 146, 3, "light"), kept["taps"])[1] == []
        kept.update(hold=0, held_at=-1e9)
    print("diag.py: the readers and the layout pass their checks")


if __name__ == "__main__":
    if "--check" in sys.argv:
        sys.exit(check())
    from Xlib.error import ConnectionClosedError
    try:
        main()
    except ConnectionClosedError:  # cut off: how the desk's Light skin closes an app (deskd.py), and the X server stopping. The end, not an error
        pass
    finally:
        let_go()  # (however it ends. Killed outright, Hubba lets go by itself: ../click.h)
