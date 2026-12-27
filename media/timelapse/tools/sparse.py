#!/opt/homebrew/bin/python3
"""Claude's (2026-12-27): one frame in STEP of every DeskLapse segment, small, with numbers for each, for choosing
a timelapse. The Slab reads 36 MB a second (a USB 2 link), so reading every frame of the project is three and a
half hours; this seeks to the frames it wants and reads only those.

Reads the segments only (never writes beside them, never a *.recording.mov). For each one:
  work/sparse/DATE/HHMMSS.mp4   480x270 H.264 of frames 0, STEP, 2*STEP ... of the source (at least LEAST of them)
  work/sparse/DATE/HHMMSS.npz   frames: how many the source has; index: which source frame each one here is;
                                per sampled frame its brightness (mean, std), mean R G B, and how much it differs
                                from the sample before (diff), all on a 96x54 copy
Run again to go on where it stopped.
  sparse.py FIRST_DATE [WORKERS]
"""
import os, re, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
import numpy as np

SOURCES = ["/Volumes/Faster Data Slab/DeskLapse", os.path.expanduser("~/Pictures/desklapse")]
WORK = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "work")
W, H, STEP, LEAST, FPS = 96, 54, 20, 12, 30.0


def segments(first):
    seen = {}
    for root in SOURCES:  # (the Slab first: a day in both is the Slab's, then whatever Pictures has more)
        for day in sorted(os.listdir(root)):
            if len(day) == 10 and day >= first and os.path.isdir(os.path.join(root, day)):
                for name in sorted(os.listdir(os.path.join(root, day))):
                    if name.endswith(".mov") and not name.endswith(".recording.mov") and not name.startswith("."):
                        seen.setdefault((day, name[:-4]), os.path.join(root, day, name))
    return sorted(seen.items())


def one(item):
    (day, name), src = item
    proxy, stats = os.path.join(WORK, "sparse", day, name + ".mp4"), os.path.join(WORK, "sparse", day, name + ".npz")
    if os.path.exists(proxy) and os.path.exists(stats):
        return day, name, None
    os.makedirs(os.path.dirname(proxy), exist_ok=True)
    out = subprocess.run(["ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries", "stream=nb_frames", "-of", "default=nw=1", src], capture_output=True, text=True).stdout
    m = re.search(r"nb_frames=(\d+)", out)
    if not m or not int(m.group(1)):
        return day, name, "no frames: " + out.strip()[:100]
    n = int(m.group(1))
    step = max(1, min(STEP, n // LEAST))
    index = list(range(0, n, step))
    quoted = src.replace("'", "'\\''")
    lines = ["ffconcat version 1.0"]
    for i in index:
        lines += ["file '%s'" % quoted, "inpoint %.5f" % (i / FPS), "outpoint %.5f" % ((i + 0.5) / FPS)]
    listing = proxy + ".part.ffconcat"
    open(listing, "w").write("\n".join(lines) + "\n")
    r = subprocess.run(["ffmpeg", "-v", "error", "-nostdin", "-f", "concat", "-safe", "0", "-i", listing, "-vf", "scale=480:270", "-c:v", "libx264", "-preset", "veryfast", "-crf", "26", "-g", "10",
                        "-pix_fmt", "yuv420p", "-fps_mode", "passthrough", "-an", "-y", proxy + ".part.mp4"], capture_output=True, text=True)
    os.remove(listing)
    if r.returncode or not os.path.getsize(proxy + ".part.mp4"):
        return day, name, "proxy: " + r.stderr.strip()[-300:]
    raw = subprocess.run(["ffmpeg", "-v", "error", "-nostdin", "-i", proxy + ".part.mp4", "-vf", "scale=%d:%d" % (W, H), "-pix_fmt", "rgb24", "-f", "rawvideo", "-"], capture_output=True).stdout
    frames = np.frombuffer(raw, np.uint8).reshape(-1, H, W, 3).astype(np.float32)
    if len(frames) != len(index):
        index = index[:len(frames)]  # (a frame short at the end: say which were read)
    gray = frames.mean(axis=3)
    diff = np.zeros(len(gray), np.float32)
    if len(gray) > 1:
        diff[1:] = np.abs(gray[1:] - gray[:-1]).mean(axis=(1, 2))
    np.savez_compressed(stats + ".part.npz", frames=n, index=np.array(index), mean=gray.mean(axis=(1, 2)), std=gray.std(axis=(1, 2)), rgb=frames.mean(axis=(1, 2)), diff=diff, bytes=os.path.getsize(src))
    os.replace(stats + ".part.npz", stats), os.replace(proxy + ".part.mp4", proxy)
    return day, name, (n, len(index))


if __name__ == "__main__":
    todo = segments(sys.argv[1])
    print("%d segments from %s" % (len(todo), sys.argv[1]), flush=True)
    done = frames = sampled = 0
    with ThreadPoolExecutor(int(sys.argv[2]) if len(sys.argv) > 2 else 2) as pool:
        for day, name, got in pool.map(one, todo):
            done += 1
            if isinstance(got, str):
                print("FAILED %s/%s: %s" % (day, name, got), flush=True)
            elif got is not None:
                frames, sampled = frames + got[0], sampled + got[1]
            if done % 10 == 0:
                print("%d of %d segments, %d frames, %d sampled so far (at %s/%s)" % (done, len(todo), frames, sampled, day, name), flush=True)
    print("DONE: %d segments, %d frames, %d sampled now" % (done, frames, sampled), flush=True)
