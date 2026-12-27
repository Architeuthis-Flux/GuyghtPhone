#!/usr/bin/env python3
"""tmag-issues.html: the back of the panel with every sensor ringed by what Hubba's table says of it
(/run/hubba/tmag on the board: fit.cpp writes it), and the breakout's strip of pads coloured the same.

  ssh BOARD cat /run/hubba/tmag | python3 tmag_issues.py     the picture as of now (BOARD: user@address)
  python3 tmag_issues.py --watch BOARD                        keeps reading the table: the open page follows it

The page reads tmag-status.js beside it again and again, so it changes as joints are mended; if nobody
keeps that file fresh it says so. The photo is tmag-map.jpg; the page's "turn the photo" button turns it
to the way the panel lies on the bench, and "flip the strip" shows the pads from the other side."""
import base64, json, os, pathlib, re, subprocess, sys, time

HERE = pathlib.Path(__file__).resolve().parent
# Where each sensor is in tmag-map.jpg (1160 x 920: the panel's back, sensors 1 to 8 along the top), read off
# the rings drawn in it. AS THE GUIDE DREW THEM: as soldered the lines are on other parts, in one of two ways
# (tmag_pins.h, 2026-12-12), which the page says in words; the rings wait until it is known which.
W, H = 1160, 920
AT = [(217, 241), (305, 240), (415, 240), (530, 239), (648, 241), (733, 235), (838, 238), (950, 235),
      (207, 696), (326, 692), (435, 686), (524, 685), (645, 675), (759, 669), (866, 665), (950, 658)]
# Quarter turns anticlockwise from that photo to the way the panel lies on the bench, until the page's button
# says otherwise. 2026-12-12: 1 (the panel's data header and the PocketBeagle's P2 above the middle).
TURNS = 1
PRINTED = lambda pin: pin + 1 if pin % 2 else pin - 1  # a P1 pin's pad on the strip (tmag_wiring.py, tmag.h's pad_of)
pins = (HERE / "tmag_pins.h").read_text()
SCL_PAD = PRINTED(int(re.search(r'SCL = \{"P1\.(\d\d)"', pins).group(1)))
SUPPLY_PAD, GROUND_PAD = (PRINTED(int(n)) for n in re.search(r'SUPPLY\[\] = "P1\.(\d\d)", GROUND\[\] = "P1\.(\d\d)"', pins).groups())
FIVE_VOLT_PADS = [PRINTED(pin) for pin in (1, 7, 24)]


def parse(table):
    """The table's rows as the page wants them. kind: ok, fault (the line itself is wrong), silent, part (it
    acknowledges, then fails)."""
    out = {"head": table.splitlines()[0] if table.strip() else "", "sensors": []}
    for n, pad, pin, rest in re.findall(r"^S(\d+)\s+pad\s+(\d+)\s+(P1\.\d\d)\s+(.*)$", table, re.M):
        s = {"n": int(n), "pad": int(pad), "pin": pin, "full": rest}
        if rest.startswith("answers"):
            found = int(re.search(r"found (\d+) time", rest).group(1))
            s.update(kind="ok", short=f"ok, {re.search(r'(\d+) readings/s', rest).group(1)}/s" + (f", found {found}×" if found > 1 else ""))
        else:
            why = rest.removeprefix("NO: ")
            s["full"] = why
            for key, kind, short in (("goes low with the clock", "fault", "joined to SCL"), ("held low", "fault", "line held low"), ("stays high", "fault", "on 3V3 or 5 V"),
                                     ("is joined to", "fault", None), ("something acknowledges at", "part", "other part at " + why[-4:]), ("silent at every", "silent", "silent at all 127"),
                                     ("silent", "silent", "silent"), ("acknowledges", "part", "answers, then fails"), ("found at", "part", "refuses settings")):
                if key in why:
                    s.update(kind=kind, short=short or "joined to" + why.split("joined to", 1)[1])
                    break
            else: s.update(kind="silent", short=why[:22])
        out["sensors"].append(s)
    return out


sample = parse("8 of 16\nS1   pad  3  P1.04  NO: its line goes low with the clock: joined to SCL\nS5   pad 14  P1.13  answers at 0x35  x 0 y 0 z 0  |B| 0   99 readings/s, 0 missed/s, found 2 times\n"
               "S7   pad 24  P1.23  NO: its line is joined to S8 S9  (it has answered before)\nS2   pad  5  P1.06  NO: silent: no acknowledge at any address (no supply)\n")
assert [(s["n"], s["pad"], s["kind"], s["short"]) for s in sample["sensors"]] == [(1, 3, "fault", "joined to SCL"), (5, 14, "ok", "ok, 99/s, found 2×"), (7, 24, "fault", "joined to S8 S9  (it has answered before)"), (2, 5, "silent", "silent")], sample


def write_status(table):
    status = parse(table) if table else {"head": "", "sensors": [], "down": True}
    status["at"] = int(time.time() * 1000)
    tmp = HERE / "tmag-status.js.new"
    tmp.write_text("render(" + json.dumps(status) + ")\n")
    os.replace(tmp, HERE / "tmag-status.js")


def write_page():
    photo = base64.b64encode((HERE / "tmag-map.jpg").read_bytes()).decode()
    (HERE / "tmag-issues.html").write_text(f"""<!doctype html><html><meta charset="utf-8"><title>TMAG sensors: which have issues</title>
<style>
body {{ margin:0; background:#101214; color:#e8e8e8; font:15px -apple-system, system-ui, sans-serif; }} main {{ width:920px; margin:0 auto; padding:10px 14px 24px; }}
h1 {{ font-size:20px; margin:6px 0 2px; }} h2 {{ font-size:15px; margin:14px 0 4px; color:#bbb; font-weight:600; }} #head {{ color:#bbb; font-size:13px; }}
#age {{ font-size:13px; color:#8fd19e; margin:2px 0 8px; }} #age.stale {{ color:#ff6b60; font-weight:700; }} #note {{ color:#999; font-size:13px; margin:0 0 8px; }}
button {{ font:inherit; font-size:13px; color:#e8e8e8; background:#2a2e33; border:1px solid #555; border-radius:6px; padding:3px 10px; margin-left:8px; cursor:pointer; }}
svg {{ display:block; width:100%; }} svg text {{ font-family:-apple-system, system-ui, sans-serif; }}
#legend span {{ display:inline-block; margin:6px 16px 0 0; }} #legend i {{ display:inline-block; width:13px; height:13px; border-radius:7px; margin-right:5px; vertical-align:-1px; }}
ul {{ margin:6px 0; padding-left:20px; }} li {{ margin:3px 0; }} li b {{ font-weight:700; }}
</style>
<main>
<h1>Sixteen TMAG sensors: which have issues</h1>
<div id="head"></div><div id="age">reading tmag-status.js…</div>
<div id="note">The photo is yesterday's (the PocketBeagle now sits in the middle). It should lie the way the panel does on the bench: <span id="how"></span> <button id="turn">turn the photo ↻</button><br><b>As soldered, the lines are not on the parts this picture rings</b> (found 2026-12-12 from a picture of the back and a recording of the probe, not by tracing a wire). Either the two rows are the other way round (the sensors Hubba calls 1 to 8 are the parts ringed 9 to 16, and 9 to 16 those ringed 1 to 8), or each row is numbered from its other end (1 to 8 are the parts ringed 8 down to 1, and 9 to 16 those ringed 16 down to 9). Which of the two is not yet known; <code>tmag_pins.h</code> says how to tell. A ring here is drawn where the guide put that sensor, which is not where it is.</div>
<svg id="pic"><image id="photo" href="data:image/jpeg;base64,{photo}" width="{W}" height="{H}"/><g id="marks"></g></svg>
<div id="legend"></div>
<h2><span id="stripsays"></span> <button id="flip">flip the strip ⇄</button></h2>
<svg id="strip" viewBox="0 0 920 116"></svg>
<h2>The ones with issues</h2>
<ul id="list"></ul>
</main>
<script>
const AT = {json.dumps(AT)}, W = {W}, H = {H}, SCL = {SCL_PAD}, SUPPLY = {SUPPLY_PAD}, GROUND = {GROUND_PAD}, FIVE = {json.dumps(FIVE_VOLT_PADS)};
const COLOR = {{ok: "#2fd66b", fault: "#ff453a", silent: "#ffb020", part: "#c58bff", unknown: "#8a8a8a"}};
const WORD = {{ok: "answers", fault: "its data line is wrong (the label says how)", silent: "silent: line free, nothing acknowledges", part: "acknowledges, then fails"}};
const WHERE = ["sensor 1 at the upper left, 8 at the upper right", "sensor 1 at the lower left, 8 at the upper left", "sensor 1 at the lower right, 8 at the lower left", "sensor 1 at the upper right, 8 at the lower right"];
let at = 0, last = {{sensors: [], head: ""}};
let turns = +(localStorage.tmagTurns ?? {TURNS}) % 4, wired = localStorage.tmagStrip == "wired";
const esc = t => String(t).replace(/[&<>]/g, c => ({{"&": "&amp;", "<": "&lt;", ">": "&gt;"}}[c]));
function place(x, y) {{ // a point of the photo, after `turns` quarter turns anticlockwise
  let w = W, h = H;
  for (let i = 0; i < turns; i++) [x, y, w, h] = [y, w - x, h, w];
  return [x, y, w, h];
}}
function render(s) {{
  at = s.at ?? at, last = s;
  const by = {{}}, [, , w, h] = place(0, 0), upright = turns % 2 == 1;
  for (const r of s.sensors) by[r.n] = r;
  document.getElementById("head").textContent = s.down ? "The board does not answer (off, or the network link is down)." : s.head;
  document.getElementById("how").textContent = WHERE[turns] + ".";
  document.getElementById("pic").setAttribute("viewBox", `0 0 ${{w}} ${{h}}`);
  document.getElementById("photo").setAttribute("transform", ["", `translate(0,${{W}}) rotate(-90)`, `translate(${{W}},${{H}}) rotate(180)`, `translate(${{H}},0) rotate(90)`][turns]);
  let marks = "";
  AT.forEach(([mx, my], i) => {{
    const n = i + 1, [x, y] = place(mx, my), r = by[n] || {{kind: "unknown", short: "not known", pad: "?"}}, c = COLOR[r.kind], thick = r.kind == "ok" ? 2 : 4;
    marks += `<circle cx="${{x}}" cy="${{y}}" r="25" fill="none" stroke="#000" stroke-width="11" opacity=".55"/><circle cx="${{x}}" cy="${{y}}" r="25" fill="none" stroke="${{c}}" stroke-width="6"/>`;
    if (upright) {{ // the sensors in two columns: a wide label outside each
      const bx = x < w / 2 ? x - 26 - 178 : x + 26;
      marks += `<rect x="${{bx}}" y="${{y - 28}}" width="178" height="56" rx="8" fill="#000" opacity=".95"/><rect x="${{bx}}" y="${{y - 28}}" width="178" height="56" rx="8" fill="none" stroke="${{c}}" stroke-width="${{thick}}"/>`
        + `<text x="${{bx + 10}}" y="${{y - 5}}" font-size="19" font-weight="700" fill="#fff">S${{n}} · pad ${{r.pad}}</text><text x="${{bx + 10}}" y="${{y + 18}}" font-size="15.5" font-weight="600" fill="${{c}}">${{esc(r.short).slice(0, 21)}}</text>`;
    }} else {{ // in two rows: a narrow label above or below (the list under the picture has the reasons)
      const by_ = y < h / 2 ? y - 26 - 50 : y + 26;
      marks += `<rect x="${{x - 40}}" y="${{by_}}" width="80" height="50" rx="8" fill="#000" opacity=".95"/><rect x="${{x - 40}}" y="${{by_}}" width="80" height="50" rx="8" fill="none" stroke="${{c}}" stroke-width="${{thick}}"/>`
        + `<text x="${{x}}" y="${{by_ + 21}}" font-size="19" font-weight="700" fill="#fff" text-anchor="middle">S${{n}}</text><text x="${{x}}" y="${{by_ + 41}}" font-size="14.5" font-weight="600" fill="${{c}}" text-anchor="middle">pad ${{r.pad}}</text>`;
    }}
  }});
  document.getElementById("marks").innerHTML = marks;
  const pad = {{}};
  for (const r of s.sensors) pad[r.pad] = r;
  document.getElementById("stripsays").textContent = wired ? "The strip of pads, seen from the wired (1.0MM) side with its print upright: pad 1 at the right."
    : "The strip of pads the way the board lies under the PocketBeagle, seen from above: pad 1 at the left, at the USB end.";
  let strip = "";
  for (let k = 1; k <= 40; k++) {{
    const x = 22 + (wired ? 40 - k : k - 1) * 21.9, r = pad[k], five = FIVE.includes(k), bad = r && r.kind != "ok";
    const what = r ? "S" + r.n : k == SCL ? "SCL" : k == SUPPLY ? "3V3" : k == GROUND ? "GND" : five ? "5V" : "";
    const fill = r ? COLOR[r.kind] : k == SCL || k == SUPPLY || k == GROUND ? "#5b7fa6" : "#3a3d42";
    strip += `<rect x="${{x}}" y="40" width="16" height="44" rx="2" fill="${{fill}}" ${{five ? 'stroke="#ff453a" stroke-width="2" stroke-dasharray="4 3"' : ""}} ${{bad ? 'stroke="#fff" stroke-width="2"' : ""}}/>`
      + `<text x="${{x + 8}}" y="${{k % 2 ? 32 : 17}}" font-size="${{bad ? 12.5 : 10.5}}" font-weight="${{bad ? 700 : 400}}" text-anchor="middle" fill="${{r ? COLOR[r.kind] : five ? "#ff8a80" : "#9db4cc"}}">${{what}}</text>`
      + `<text x="${{x + 8}}" y="100" font-size="11" text-anchor="middle" fill="${{bad ? "#fff" : "#999"}}">${{k}}</text>`;
  }}
  document.getElementById("strip").innerHTML = strip;
  const counts = {{}};
  for (const r of s.sensors) counts[r.kind] = (counts[r.kind] || 0) + 1;
  document.getElementById("legend").innerHTML = Object.keys(WORD).filter(k => counts[k]).map(k => `<span><i style="background:${{COLOR[k]}}"></i>${{counts[k]}}: ${{WORD[k]}}</span>`).join("");
  document.getElementById("list").innerHTML = s.sensors.filter(r => r.kind != "ok").map(r => `<li><b style="color:${{COLOR[r.kind]}}">S${{r.n}}</b> · pad ${{r.pad}} · ${{r.pin}}: ${{esc(r.full)}}</li>`).join("") || (s.down || !s.sensors.length ? "" : "<li>None: all sixteen answer.</li>");
}}
document.getElementById("turn").onclick = () => {{ turns = (turns + 1) % 4, localStorage.tmagTurns = turns, render(last); }};
document.getElementById("flip").onclick = () => {{ wired = !wired, localStorage.tmagStrip = wired ? "wired" : "bench", render(last); }};
function load() {{ const e = document.createElement("script"); e.src = "tmag-status.js?" + Date.now(); e.onload = e.onerror = () => e.remove(); document.head.appendChild(e); }}
render(last), setInterval(load, 700), load();
setInterval(() => {{
  const age = Math.round((Date.now() - at) / 1000), el = document.getElementById("age");
  if (!at) return;
  const dead = age > (last.down ? 15 : 4); // (with the board off the watcher tries again every few seconds)
  el.className = dead || last.down ? "stale" : "";
  el.textContent = dead ? `NOT LIVE: the table was last read ${{age}} s ago. Keep it fresh with: python3 tmag_issues.py --watch BOARD`
    : last.down ? "The board does not answer (off?). Still watching: the picture comes back when it does." : "live: the table was read " + (age < 1 ? "just now" : age + " s ago");
}}, 500);
</script></html>
""")


if __name__ == "__main__":
    write_page()
    if sys.argv[1:2] == ["--page"]: sys.exit()  # only the page again: a watcher that is already running keeps the status fresh
    if sys.argv[1:2] == ["--watch"]:
        while True:  # one ssh that prints the table again and again; when it ends (the board off), say so and try again
            ssh = subprocess.Popen(["ssh", "-o", "BatchMode=yes", "-o", "ConnectTimeout=3", "-o", "ServerAliveInterval=2", "-o", "ServerAliveCountMax=2", "-o", "LogLevel=ERROR", sys.argv[2],
                                    "while cat /run/hubba/tmag; do echo ===; sleep 0.5; done"], stdout=subprocess.PIPE, text=True)
            rows = []
            for line in ssh.stdout:
                if line.startswith("==="): write_status("".join(rows)); rows = []
                else: rows.append(line)
            ssh.wait(), write_status(None), time.sleep(2)
    write_status(sys.stdin.read())
