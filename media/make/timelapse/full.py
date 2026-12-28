#!/opt/homebrew/bin/python3
"""Claude's (2026-12-27): every frame the bench camera took over the build, in order, as one film (Kevin: "then just a
fully stitched every frame version"). Each DeskLapse segment is read whole, once (the drive reads 36 MB a second:
about three and a half hours for all of it), scaled to fill 1920x1080 with its day's mark, and written twice: full
size (HEVC, the Mac's own encoder) and 960x540 (H.264, small enough to send to the device over its slow USB). Then the pieces are joined without
encoding again. Nothing is left out: black frames, the dead camera's still picture and all.

    full.py FIRST_DAY     -> out/guyghtphone-timelapse-every-frame.mp4 and -540p.mp4 (run again to go on)
"""
import os, subprocess, sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WORK, OUT = os.path.join(HERE, "work"), os.path.join(HERE, "out")
SOURCES = ["/Volumes/Faster Data Slab/DeskLapse", os.path.expanduser("~/Pictures/desklapse")]


def segments(first):
    seen = {}
    for root in SOURCES:
        for day in sorted(os.listdir(root)):
            if len(day) == 10 and day >= first and os.path.isdir(os.path.join(root, day)):
                for name in sorted(os.listdir(os.path.join(root, day))):
                    if name.endswith(".mov") and not name.endswith(".recording.mov") and not name.startswith("."):
                        seen.setdefault((day, name[:-4]), os.path.join(root, day, name))
    return sorted(seen.items())


def frames(path):  # how many frames a film has, by its own index (no decoding)
    out = subprocess.run(["ffprobe", "-v", "error", "-select_streams", "v:0", "-show_entries", "stream=nb_frames", "-of", "csv=p=0", path], capture_output=True, text=True).stdout
    return int(out.strip().strip(",") or 0)


todo = segments(sys.argv[1])
os.makedirs(os.path.join(WORK, "full"), exist_ok=True)
big, small = [], []
for n, ((day, name), src) in enumerate(todo):
    a, b = os.path.join(WORK, "full", "%s-%s.mp4" % (day, name)), os.path.join(WORK, "full", "%s-%s-540p.mp4" % (day, name))
    if not (os.path.exists(a) and os.path.exists(b)):
        r = subprocess.run(["ffmpeg", "-v", "error", "-nostdin", "-i", src, "-i", os.path.join(WORK, "labels", day + ".png"), "-filter_complex",
                            "[0:v]scale=1920:1080:force_original_aspect_ratio=increase,crop=1920:1080,setsar=1,setpts=N/30/TB[v];[v][1:v]overlay=44:H-h-40:format=auto,format=yuv420p,split=2[x][y];[y]scale=960:540[z]",
                            "-map", "[x]", "-fps_mode", "passthrough", "-c:v", "hevc_videotoolbox", "-q:v", "58", "-tag:v", "hvc1", "-video_track_timescale", "30000", "-an", "-y", a + ".part.mp4",
                            "-map", "[z]", "-fps_mode", "passthrough", "-c:v", "libx264", "-preset", "veryfast", "-crf", "30", "-pix_fmt", "yuv420p", "-video_track_timescale", "30000", "-an", "-y", b + ".part.mp4"], capture_output=True, text=True)
        if r.returncode:
            print("FAILED %s/%s: %s" % (day, name, r.stderr.strip()[-300:]), flush=True)
            continue
        got = [frames(a + ".part.mp4"), frames(b + ".part.mp4")]
        if got != [frames(src)] * 2:  # every frame is this film's whole claim
            print("SHORT %s/%s: %s of %d frames" % (day, name, got, frames(src)), flush=True)
            continue
        os.replace(a + ".part.mp4", a), os.replace(b + ".part.mp4", b)
    big.append(a), small.append(b)
    if n % 10 == 9:
        print("%d of %d segments (at %s/%s)" % (n + 1, len(todo), day, name), flush=True)
for pieces, out in ((big, "guyghtphone-timelapse-every-frame.mp4"), (small, "guyghtphone-timelapse-every-frame-540p.mp4")):
    listing = os.path.join(WORK, "full", "all.ffconcat")
    open(listing, "w").write("ffconcat version 1.0\n" + "".join("file '%s'\n" % p.replace("'", "'\\''") for p in pieces))
    subprocess.run(["ffmpeg", "-v", "error", "-nostdin", "-f", "concat", "-safe", "0", "-i", listing, "-c", "copy", "-movflags", "+faststart", "-y", os.path.join(OUT, out)], check=True)
    print("%s: %.2f GB" % (out, os.path.getsize(os.path.join(OUT, out)) / 1e9), flush=True)
print("DONE: %d of %d segments" % (len(big), len(todo)), flush=True)
