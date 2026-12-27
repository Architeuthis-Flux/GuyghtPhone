#!/opt/homebrew/bin/python3
"""Claude's: a cut of work/cuts.json as one picture: COLS x ROWS of its frames at equal steps, from the sparse proxies
(the sample nearest each chosen frame).   cutsheet.py CUT [COLS ROWS]   -> work/sheets/cut-CUT.jpg"""
import json, os, subprocess, sys
import numpy as np
WORK = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "work")
name = sys.argv[1]
COLS, ROWS = (int(sys.argv[2]), int(sys.argv[3])) if len(sys.argv) > 3 else (10, 9)
W, H = 192, 108
picks = json.load(open(os.path.join(WORK, "cuts.json")))[name]
chosen = [picks[int(k * (len(picks) - 1) / (COLS * ROWS - 1))] for k in range(COLS * ROWS)]
sheet = np.zeros((ROWS * H, COLS * W, 3), np.uint8)
cache = {}
for k, (day, seg, frame) in enumerate(chosen):
    if (day, seg) not in cache:
        cache[day, seg] = np.load(os.path.join(WORK, "sparse", day, seg + ".npz"))["index"]
    i = int(np.abs(cache[day, seg] - frame).argmin())
    raw = subprocess.run(["ffmpeg", "-v", "error", "-nostdin", "-i", os.path.join(WORK, "sparse", day, seg + ".mp4"), "-vf", "select=eq(n\\,%d),scale=%d:%d" % (i, W, H), "-frames:v", "1", "-pix_fmt", "rgb24", "-f", "rawvideo", "-"], capture_output=True).stdout
    if len(raw) == W * H * 3:
        r, c = divmod(k, COLS)
        sheet[r * H:(r + 1) * H, c * W:(c + 1) * W] = np.frombuffer(raw, np.uint8).reshape(H, W, 3)
out = os.path.join(WORK, "sheets", "cut-%s.jpg" % name)
subprocess.run(["ffmpeg", "-v", "error", "-nostdin", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", "%dx%d" % (COLS * W, ROWS * H), "-i", "-", "-frames:v", "1", "-q:v", "4", "-y", out], input=sheet.tobytes())
print(out, " ".join(sorted({c[0][5:] for c in chosen})))
