#!/opt/homebrew/bin/python3
"""Claude's: the day marks for the timelapse, one small see-through picture a day (headless Chrome draws them:
this ffmpeg has no text filter).   labels.py DAY [DAY ...]   -> work/labels/DAY.png (420 x 64)"""
import datetime, os, subprocess, sys
WORK = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "work")
FONT = os.path.expanduser("~/Documents/GitHub/slopswap/styles/fonts")
CHROME = "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"
face = next((f for f in sorted(os.listdir(FONT)) if "press" in f.lower() and f.endswith((".woff2", ".ttf", ".woff"))), None)
first = datetime.date.fromisoformat(sys.argv[1])
for day in sys.argv[1:]:
    d = datetime.date.fromisoformat(day)
    page = os.path.join(WORK, "labels", day + ".html")
    open(page, "w").write("""<meta charset=utf-8><style>
@font-face{font-family:px;src:url("file://%s/%s")}
html,body{margin:0;background:transparent}
div{display:inline-block;margin:6px;padding:12px 16px 10px;background:rgba(39,39,43,.82);border-left:5px solid #f03060;font:16px px,monospace;color:#f3f3f5;white-space:nowrap}
b{color:#f03060;font-weight:400;margin-right:14px}
</style><div><b>DAY %d</b>%s</div>""" % (FONT, face, (d - first).days + 1, d.strftime("%b %-d").upper()))
    subprocess.run([CHROME, "--headless", "--disable-gpu", "--hide-scrollbars", "--default-background-color=00000000", "--window-size=420,64", "--screenshot=" + os.path.join(WORK, "labels", day + ".png"), "file://" + page], capture_output=True)
    os.remove(page)
print("labels:", len(sys.argv) - 1, "font:", face)
