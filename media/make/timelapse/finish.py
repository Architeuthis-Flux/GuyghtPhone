#!/opt/homebrew/bin/python3
"""Claude's (2026-12-27): the films to keep, out of the 3-minute master that render.py joined.

The master is decoded once into plain frames, and each frame is handed to the films it belongs to: the 3 minutes
again (smaller files than the master), the 1 minute and the 30 seconds (the frames cuts.json names: counted, so
that each is exactly as long as it says). ffmpeg's own select filter gave 3011 frames where 1799 were asked.

    finish.py             -> out/guyghtphone-timelapse-{3min,1min,30s}-1080p.mp4, and for the web out/web/{3min,1min,30s}.mp4
    finish.py 3min        -> that film alone (its two files); the others are not written
    finish.py 1min 30s    -> those two
"""
import json, os, subprocess, sys

HERE = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
WORK, OUT = os.path.join(HERE, "work"), os.path.join(HERE, "out")
W, H, FPS = 1920, 1080, 30
SIZE = W * H * 3 // 2

cuts = json.load(open(os.path.join(WORK, "cuts.json")))
# Days added at the films' end after he had watched them (Kevin, 2026-12-28: "add today's desklapse to the videos";
# add_day.py: work/cuts-add.json, and their frames in work/master-add.mp4). They follow the master's own frames, so
# nothing that was there moves: the master is read first, then the addition, and a frame's number goes on counting.
masters = [os.path.join(WORK, "master-3min-uncut.mp4")]
if os.path.exists(os.path.join(WORK, "cuts-add.json")):
    added = json.load(open(os.path.join(WORK, "cuts-add.json")))
    for key in ("180", "60", "30"):
        cuts[key] = cuts[key] + added[key]
    masters.append(os.path.join(WORK, "master-add.mp4"))
long = [tuple(p) for p in cuts["180"]]
place = {p: i for i, p in enumerate(long)}
# Left out after the master was looked through: stretches that boost.json now has at 0 but that were still in the
# master's choice (2026-12-16 22:45 to 2026-12-17 01:18: the bench was used for something else).
# The master file itself still has them; these films do not. cut.py leaves them out by itself at its next run.
OUT_AFTER = [("2026-12-16", "224504", "235959"), ("2026-12-17", "000000", "010014")]
skip = {i for i, (day, seg, frame) in enumerate(long) if any(day == d and a <= seg <= b for d, a, b in OUT_AFTER)}
# Kevin, 2026-12-27, having watched the 3 minutes: "let's shorten the part where I'm eating food (keep them in, just a
# few frames) in the 3 minute one, and take out the part where I'm filming the joystick closeups". Asked whether the
# two shorter films should have the same: "yes, same trims on the 1 minute and 30 second ones". So the trims are of
# all three; a shorter film has only some of KEPT (of the meal of 12-17 two frames each, of 12-22 five and three;
# the meal of 12-13 was in neither). Each line: the master's frames FIRST to LAST go, but for those in KEPT; then
# what FIRST and LAST are in the recordings. A master made anew has other frames at
# these places: the assert fails then, and nothing is cut.
TRIMS = [
    (1931, 1955, [1932, 1941, 1945, 1947, 1950], ("2026-12-13", "222526", 274), ("2026-12-13", "232113", 602)),  # a meal
    (3012, 3021, [3014, 3018, 3019], ("2026-12-17", "192737", 28), ("2026-12-17", "192737", 185)),  # a meal
    (4072, 4108, [4074, 4083, 4091, 4099, 4106], ("2026-12-22", "195821", 171), ("2026-12-22", "205824", 64)),  # a meal
    (4310, 4420, [], ("2026-12-23", "131827", 68), ("2026-12-23", "141005", 321)),  # the camera taken down for close-ups of the joystick
]
trim = set()
for a, b, kept, first, last in TRIMS:
    assert long[a] == first and long[b] == last and all(a <= k <= b for k in kept), "the master is not the one these trims were made for"
    trim |= set(range(a, b + 1)) - set(kept)
want = {"3min": set(range(len(long))) - skip - trim, "1min": {place[tuple(p)] for p in cuts["60"]} - skip - trim, "30s": {place[tuple(p)] for p in cuts["30"]} - skip - trim}
want = {name: frames for name, frames in want.items() if not sys.argv[1:] or name in sys.argv[1:]}
print("left out of the master's %d frames: %d (%s); trimmed by hand, %d more" % (len(long), len(skip), "%d to %d" % (min(skip), max(skip)) if skip else "none", len(trim)), flush=True)
print("making: %s" % ", ".join("%s %d frames" % (name, len(frames)) for name, frames in want.items()), flush=True)
os.makedirs(os.path.join(OUT, "web"), exist_ok=True)


def encoder(path, more):
    return subprocess.Popen(["ffmpeg", "-v", "error", "-nostdin", "-f", "rawvideo", "-pix_fmt", "yuv420p", "-s", "%dx%d" % (W, H), "-r", str(FPS), "-i", "-"] + more + ["-pix_fmt", "yuv420p", "-movflags", "+faststart", "-an", "-y", path], stdin=subprocess.PIPE)


outs = {}
for name in want:
    outs[name, "1080p"] = encoder(os.path.join(OUT, "guyghtphone-timelapse-%s-1080p.mp4" % name), ["-c:v", "libx264", "-preset", "medium", "-crf", "20"])
    outs[name, "web"] = encoder(os.path.join(OUT, "web", name + ".mp4"), ["-vf", "scale=960:540" if name == "3min" else "scale=1280:720", "-c:v", "libx264", "-preset", "slow", "-crf", "29" if name == "3min" else "27"])
n, sent = 0, {name: 0 for name in want}
for path in masters:
    master = subprocess.Popen(["ffmpeg", "-v", "error", "-nostdin", "-i", path, "-fps_mode", "passthrough", "-pix_fmt", "yuv420p", "-f", "rawvideo", "-"], stdout=subprocess.PIPE)
    while True:
        frame = master.stdout.read(SIZE)
        if len(frame) < SIZE:
            break
        for name in want:
            if n in want[name]:
                outs[name, "1080p"].stdin.write(frame), outs[name, "web"].stdin.write(frame)
                sent[name] += 1
        n += 1
    master.wait()
for p in outs.values():
    p.stdin.close()
bad = [k for k, p in outs.items() if p.wait()]
print("the master%s: %d frames; sent: %s; encoders that failed: %s" % (" and what was added" if len(masters) > 1 else "", n, sent, bad), flush=True)
for name in want:
    for path in (os.path.join(OUT, "guyghtphone-timelapse-%s-1080p.mp4" % name), os.path.join(OUT, "web", name + ".mp4")):
        got = int(subprocess.run(["ffprobe", "-v", "error", "-count_frames", "-select_streams", "v:0", "-show_entries", "stream=nb_read_frames", "-of", "csv=p=0", path], capture_output=True, text=True).stdout.strip().strip(",") or 0)
        print("%-52s %5d frames (%5.1f s) %7.1f MB %s" % (os.path.basename(os.path.dirname(path)) + "/" + os.path.basename(path), got, got / FPS, os.path.getsize(path) / 1e6, "" if got == len(want[name]) else "<-- WRONG, wanted %d" % len(want[name])), flush=True)
sys.exit(1 if bad or n != len(long) else 0)
