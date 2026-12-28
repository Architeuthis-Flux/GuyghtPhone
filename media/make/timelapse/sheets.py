#!/opt/homebrew/bin/python3
"""Claude's (2026-12-27): a day of the sparse proxies as one picture to look at: COLS x ROWS frames spread evenly
over the day's sampled frames, in time order, left to right and down. Prints which segment (HHMMSS) and which
source frame each cell is, and each segment's numbers (frames, mean brightness, mean change between samples).
    sheets.py DAY [DAY ...]      -> work/sheets/DAY.jpg and its list on standard output
"""
import os, subprocess, sys
import numpy as np

WORK = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "work")
COLS, ROWS, W, H = 8, 6, 240, 135


def frames_of(path, picks):  # the sparse proxy's frames with these numbers, as arrays
    raw = subprocess.run(["ffmpeg", "-v", "error", "-nostdin", "-i", path, "-vf", "select='%s',scale=%d:%d" % ("+".join("eq(n\\,%d)" % p for p in picks), W, H), "-fps_mode", "passthrough", "-pix_fmt", "rgb24", "-f", "rawvideo", "-"], capture_output=True).stdout
    return np.frombuffer(raw, np.uint8).reshape(-1, H, W, 3)


for day in sys.argv[1:]:
    folder = os.path.join(WORK, "sparse", day)
    segs = sorted(n[:-4] for n in os.listdir(folder) if n.endswith(".npz")) if os.path.isdir(folder) else []
    if not segs:
        print(day, "nothing")
        continue
    stats = {s: np.load(os.path.join(folder, s + ".npz")) for s in segs}
    every = [(s, i) for s in segs for i in range(len(stats[s]["index"]))]  # every sampled frame of the day, in order
    n = COLS * ROWS
    chosen = [every[int(k * (len(every) - 1) / max(1, n - 1))] for k in range(n)] if len(every) >= n else every
    sheet = np.zeros((ROWS * H, COLS * W, 3), np.uint8)
    cells = []
    by_seg = {}
    for k, (s, i) in enumerate(chosen):
        by_seg.setdefault(s, []).append((k, i))
    for s, items in by_seg.items():
        got = frames_of(os.path.join(folder, s + ".mp4"), [i for _, i in items])
        for (k, i), frame in zip(items, got):
            r, c = divmod(k, COLS)
            sheet[r * H:(r + 1) * H, c * W:(c + 1) * W] = frame
            cells.append((k, s, int(stats[s]["index"][i])))
    os.makedirs(os.path.join(WORK, "sheets"), exist_ok=True)
    out = os.path.join(WORK, "sheets", day + ".jpg")
    subprocess.run(["ffmpeg", "-v", "error", "-nostdin", "-f", "rawvideo", "-pix_fmt", "rgb24", "-s", "%dx%d" % (COLS * W, ROWS * H), "-i", "-", "-frames:v", "1", "-q:v", "4", "-y", out], input=sheet.tobytes())
    total = sum(int(stats[s]["frames"]) for s in segs)
    print("%s: %d segments, %d frames (%.1f min at 30 a second), %d sampled -> %s" % (day, len(segs), total, total / 1800, len(every), out))
    print("  cells (row.col segment@frame): " + " ".join("%d.%d %s@%d" % (k // COLS + 1, k % COLS + 1, s, f) for k, s, f in sorted(cells)))
    print("  segments (HHMMSS frames brightness change): " + " ".join("%s %d %.0f %.1f" % (s, int(stats[s]["frames"]), float(stats[s]["mean"].mean()), float(stats[s]["diff"][1:].mean()) if len(stats[s]["diff"]) > 1 else 0) for s in segs))
